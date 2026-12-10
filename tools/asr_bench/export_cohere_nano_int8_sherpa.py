# 把「encoder + decoder 两图、decoder 一次吃整个 prompt」的 Cohere Transcribe 2.0 ONNX 包成 sherpa-onnx 的 cohere_transcribe 双图布局。
#   layout=stacked  : cross_keys/past_keys 等为 [L,1,H,T,D] 堆叠张量（LucaR84 完整版 int8 的接口；只验证过能导出，该量化版识别不稳定，未采用）
#   layout=perlayer : investguy Nano int8  (cross.{i}.key / past.{i}.key 等每层一个 [1,H,T,D] 张量)，实测可用
# 用法: python export_cohere_nano_int8_sherpa.py --enc encoder.int8.onnx --dec decoder.int8.onnx --out <目录> --layout perlayer --layers 4
# 输出 encoder.onnx(.data) / decoder.onnx(.data)，另需 tokens.txt（2.0 词表，id 221/222 为 <|verbatim|>/<|clean|>）
# sherpa 侧接口:
#   encoder.onnx : mel[1,128,T] -> cross_k, cross_v [L,1,S,H*D]
#   decoder.onnx : tokens[1,T], self_k, self_v [L,1,8,MAX,D], cross_k, cross_v, offset[] -> logits[1,1,V], out_self_k, out_self_v
# sherpa 发的是旧版 9 token prompt，而 2.0 的 prompt 是 6 token: [▁, startofcontext, sot, pnc, verbatim|clean, lang]。
# 预填充(T>1)时图内丢掉传入 token，只取 lang(tokens[3]) 与 itn(tokens[6]) 重建 2.0 prompt；
# 之后每步 sherpa 的 offset 比真实缓存长 3，图内用 offset-3 当真实长度。
import sys, os, copy, argparse
import numpy as np, onnx
from onnx import helper as H, TensorProto as TP, numpy_helper as NH

ap = argparse.ArgumentParser()
ap.add_argument("--enc"); ap.add_argument("--dec"); ap.add_argument("--out")
ap.add_argument("--layout", choices=["stacked", "perlayer"], required=True)
ap.add_argument("--layers", type=int, required=True)
ap.add_argument("--cross-heads", type=int, default=8)   # cross 注意力头数
ap.add_argument("--kv-heads", type=int, default=4)      # self 注意力 KV 头数
ap.add_argument("--head-dim", type=int, default=128)
ap.add_argument("--maxlen", type=int, default=384)      # 静态 self 缓存长度（约 60 秒音频）
a = ap.parse_args()
L, CH, KH, D, MAXLEN = a.layers, a.cross_heads, a.kv_heads, a.head_dim, a.maxlen
HD = CH * D   # sherpa 的 cross 最后一维


def inline(model, pfx, io_map, init_pfx):
    g = model.graph
    inits = {i.name for i in g.initializer}
    def mp(n):
        if n == "": return ""
        if n in io_map: return io_map[n]
        if n in inits: return init_pfx + n
        return pfx + n
    nodes = []
    for nd in g.node:
        assert not any(t.type in (onnx.AttributeProto.GRAPH, onnx.AttributeProto.GRAPHS) for t in nd.attribute)
        n2 = copy.deepcopy(nd); n2.name = pfx + nd.name
        n2.input[:] = [mp(x) for x in nd.input]; n2.output[:] = [mp(x) for x in nd.output]
        nodes.append(n2)
    new_inits = []
    for t in g.initializer:
        t2 = copy.deepcopy(t); t2.name = init_pfx + t.name; new_inits.append(t2)
    return nodes, new_inits


def i64(name, vals): return NH.from_array(np.array(vals, dtype=np.int64), name)
def vi(name, et, shape): return H.make_tensor_value_info(name, et, shape)
def save(model, path, loc):
    for f in (path, os.path.join(os.path.dirname(path), loc)):   # onnx 对已存在的外部数据是追加，先删
        if os.path.exists(f): os.remove(f)
    onnx.save_model(model, path, save_as_external_data=True, all_tensors_to_one_file=True, location=loc, size_threshold=1024)


# core 格式 = 堆叠 [L,1,H,T,D]；encoder/decoder 的接口在这个格式和模型实际接口之间转换

enc = onnx.load(a.enc, load_external_data=True)
dec = onnx.load(a.dec, load_external_data=True)
enc_in = [i.name for i in enc.graph.input]; enc_out = [o.name for o in enc.graph.output]
dec_in = [i.name for i in dec.graph.input]; dec_out = [o.name for o in dec.graph.output]
OPSET = next(o.version for o in dec.opset_import if o.domain in ("", "ai.onnx"))
print("enc", enc_in, enc_out[:2], "| dec", dec_in[:3], dec_out[:2], "opset", OPSET, flush=True)

# ============ encoder ============
nodes = [H.make_node("Transpose", ["mel"], ["feats"], perm=[0, 2, 1])]
inits = [i64("c_rs_h", [0, 0, 0, HD]), i64("c_rs_f", [0, 0, 0, CH, D]), i64("c_ax0", [0]), i64("c_ax1", [1])]
if a.layout == "stacked":
    n1, i1 = inline(enc, "e_", {"input_features": "feats", "cross_keys": "ck_core", "cross_values": "cv_core"}, "e_")
    nodes += n1; inits += i1
else:
    io = {"input_features": "feats"}
    for l in range(L):
        io[f"cross.{l}.key"] = f"ck{l}"; io[f"cross.{l}.value"] = f"cv{l}"
    n1, i1 = inline(enc, "e_", io, "e_"); nodes += n1; inits += i1
    for kind, tag in (("ck", "ck_core"), ("cv", "cv_core")):
        us = []
        for l in range(L):
            nodes.append(H.make_node("Unsqueeze", [f"{kind}{l}", "c_ax0"], [f"{kind}{l}_u"])); us.append(f"{kind}{l}_u")
        nodes.append(H.make_node("Concat", us, [tag], axis=0))
for core, outn in (("ck_core", "cross_k"), ("cv_core", "cross_v")):
    nodes += [H.make_node("Transpose", [core], [core + "_t"], perm=[0, 1, 3, 2, 4]),
              H.make_node("Reshape", [core + "_t", "c_rs_h"], [outn])]
g = H.make_graph(nodes, "cohere_enc", [vi("mel", TP.FLOAT, [1, 128, "T"])],
                 [vi("cross_k", TP.FLOAT, [L, 1, "S", HD]), vi("cross_v", TP.FLOAT, [L, 1, "S", HD])], inits)
m = H.make_model(g, opset_imports=list(enc.opset_import)); m.ir_version = enc.ir_version
# sherpa 的 InitEncoder 要求元数据 model_type 含 "cohere-transcribe"，缺了直接退出进程
meta = m.metadata_props.add(); meta.key = "model_type"; meta.value = "cohere-transcribe-2.0"
save(m, os.path.join(a.out, "encoder.onnx"), "encoder.onnx.data"); print("encoder ok", flush=True)
del enc, nodes, inits, g, m

# ============ decoder ============
def dec_call(pfx, ids, pk, pv, ck, cv):
    """内联一次 decoder 调用；输入输出都用 core 堆叠格式。返回 (nodes, logits, present_k, present_v)"""
    nds = []; io = {dec_in[0]: ids}
    if a.layout == "stacked":
        io.update({"past_keys": pk, "past_values": pv, "cross_keys": ck, "cross_values": cv})
        io.update({"logits": pfx + "logits", "present_keys": pfx + "prk", "present_values": pfx + "prv"})
        n, _ = inline(dec, pfx, io, "d_"); nds += n
        return nds, pfx + "logits", pfx + "prk", pfx + "prv"
    # perlayer：core -> 每层
    for nm, src in (("past.{}.key", pk), ("past.{}.value", pv), ("cross.{}.key", ck), ("cross.{}.value", cv)):
        outs = [f"{pfx}{nm.format(l).replace('.', '_')}_s" for l in range(L)]
        # opset>=18 的 Split 在没有 split 输入时必须给 num_outputs；<18 则不允许有这个属性
        if OPSET >= 18: nds.append(H.make_node("Split", [src], outs, axis=0, num_outputs=L))
        else: nds.append(H.make_node("Split", [src], outs, axis=0))
        for l in range(L):
            nds.append(H.make_node("Squeeze", [outs[l], "c_ax0"], [f"{pfx}{nm.format(l).replace('.', '_')}"]))
            io[nm.format(l)] = f"{pfx}{nm.format(l).replace('.', '_')}"
    pres = {"key": [], "value": []}
    for l in range(L):
        for kv in ("key", "value"):
            io[f"present.{l}.{kv}"] = f"{pfx}pr{l}{kv}"; pres[kv].append(f"{pfx}pr{l}{kv}")
    io["logits"] = pfx + "logits"
    n, _ = inline(dec, pfx, io, "d_"); nds += n
    for kv, tag in (("key", "prk"), ("value", "prv")):
        us = []
        for l in range(L):
            nds.append(H.make_node("Unsqueeze", [pres[kv][l], "c_ax0"], [f"{pres[kv][l]}_u"])); us.append(f"{pres[kv][l]}_u")
        nds.append(H.make_node("Concat", us, [pfx + tag], axis=0))
    return nds, pfx + "logits", pfx + "prk", pfx + "prv"


_, shared_inits = inline(dec, "x_", {}, "d_")
minit = list(shared_inits) + [
    i64("c_ax0", [0]), i64("c_one", [1]), i64("c_max", [MAXLEN]), i64("c_rs_f", [0, 0, 0, CH, D]),
    NH.from_array(np.array(1, dtype=np.int64), "s_one"), NH.from_array(np.array(3, dtype=np.int64), "s_three"),
    NH.from_array(np.array(0, dtype=np.int64), "s_zero"), i64("c_3", [3]), i64("c_4", [4]), i64("c_6", [6]), i64("c_7", [7]),
    i64("c_8", [8]), i64("c_221", [221]), i64("c_222", [222]), i64("c_ax1", [1]), i64("c_pp", [1, 1]),
    i64("c_logit_shape", [1, 1, -1]), i64("c_zpast", [L, 1, KH, 0, D]), i64("sl_ax", [2, 3]), i64("sl_s", [0, 0]), i64("c_kh", [KH]),
    i64("pad_pre", [0, 0, 0, 0, 0]), i64("pad_e0", [0, 0, KH]), i64("pad_e1", [0]),
    NH.from_array(np.array([[13764]], np.int64), "p0"), NH.from_array(np.array([[7]], np.int64), "p1"),
    NH.from_array(np.array([[4]], np.int64), "p2"), NH.from_array(np.array([[5]], np.int64), "p3")]

main = [H.make_node("Sub", ["offset", "s_three"], ["off_m3"]), H.make_node("Max", ["off_m3", "s_zero"], ["tl0"]),
        H.make_node("Reshape", ["tl0", "c_one"], ["tl"]),
        H.make_node("Shape", ["tokens"], ["tk_shape"]), H.make_node("Gather", ["tk_shape", "c_one"], ["T1"], axis=0),
        H.make_node("Greater", ["T1", "c_one"], ["is_prefill"])]
# sherpa cross [L,1,S,HD] -> core [L,1,CH,S,D]
for src, dst in (("cross_k", "ck_core"), ("cross_v", "cv_core")):
    main += [H.make_node("Reshape", [src, "c_rs_f"], [dst + "_r"]), H.make_node("Transpose", [dst + "_r"], [dst], perm=[0, 1, 3, 2, 4])]

# then：预填充，重建 2.0 prompt
t = [H.make_node("Slice", ["tokens", "c_3", "c_4", "c_ax1"], ["lang"]), H.make_node("Slice", ["tokens", "c_6", "c_7", "c_ax1"], ["itn"]),
     H.make_node("Equal", ["itn", "c_8"], ["is_itn"]), H.make_node("Where", ["is_itn", "c_222", "c_221"], ["mode_f"]),
     H.make_node("Reshape", ["mode_f", "c_pp"], ["mode"]), H.make_node("Concat", ["p0", "p1", "p2", "p3", "mode", "lang"], ["ids"], axis=1),
     H.make_node("ConstantOfShape", ["c_zpast"], ["z0"], value=H.make_tensor("v", TP.FLOAT, [1], [0.0]))]
nn, lg, pk, pv = dec_call("t_", "ids", "z0", "z0", "ck_core", "cv_core")
t += nn + [H.make_node("Reshape", [lg, "c_logit_shape"], ["tb_logits"]), H.make_node("Identity", [pk], ["tb_pk"]), H.make_node("Identity", [pv], ["tb_pv"])]
then_g = H.make_graph(t, "prefill", [], [vi("tb_logits", TP.FLOAT, [1, 1, "V"]), vi("tb_pk", TP.FLOAT, [L, 1, KH, "n", D]), vi("tb_pv", TP.FLOAT, [L, 1, KH, "n", D])])

# else：单步，从静态缓存里切出真实长度
e = [H.make_node("Concat", ["c_kh", "tl"], ["sl_e"], axis=0)]
for src, dst in (("self_k", "e_pk"), ("self_v", "e_pv")):
    e.append(H.make_node("Slice", [src, "sl_s", "sl_e", "sl_ax"], [dst]))
nn, lg, pk, pv = dec_call("s_", "tokens", "e_pk", "e_pv", "ck_core", "cv_core")
e += nn + [H.make_node("Reshape", [lg, "c_logit_shape"], ["f_logits"]), H.make_node("Identity", [pk], ["f_pk"]), H.make_node("Identity", [pv], ["f_pv"])]
else_g = H.make_graph(e, "step", [], [vi("f_logits", TP.FLOAT, [1, 1, "V"]), vi("f_pk", TP.FLOAT, [L, 1, KH, "n", D]), vi("f_pv", TP.FLOAT, [L, 1, KH, "n", D])])
main.append(H.make_node("If", ["is_prefill"], ["logits", "nk", "nv"], then_branch=then_g, else_branch=else_g))
# 补成静态 [L,1,8,MAX,D]：KV 头补零到 8，时间补到 MAXLEN
for src, dst in (("nk", "out_self_k"), ("nv", "out_self_v")):
    main += [H.make_node("Shape", [src], [src + "_sh"]), H.make_node("Gather", [src + "_sh", "s_three"], [src + "_n"], axis=0),
             H.make_node("Reshape", [src + "_n", "c_one"], [src + "_n1"]),
             H.make_node("Sub", ["c_max", src + "_n1"], [src + "_rem"]),
             H.make_node("Concat", ["pad_pre", "pad_e0", src + "_rem", "pad_e1"], [src + "_pads"], axis=0),
             H.make_node("Pad", [src, src + "_pads"], [dst])]
ins = [vi("tokens", TP.INT64, [1, "T"]), vi("self_k", TP.FLOAT, [L, 1, 8, MAXLEN, D]), vi("self_v", TP.FLOAT, [L, 1, 8, MAXLEN, D]),
       vi("cross_k", TP.FLOAT, [L, 1, "S", HD]), vi("cross_v", TP.FLOAT, [L, 1, "S", HD]), vi("offset", TP.INT64, [])]
outs = [vi("logits", TP.FLOAT, [1, 1, "V"]), vi("out_self_k", TP.FLOAT, [L, 1, 8, MAXLEN, D]), vi("out_self_v", TP.FLOAT, [L, 1, 8, MAXLEN, D])]
g = H.make_graph(main, "cohere_dec", ins, outs, minit)
m = H.make_model(g, opset_imports=list(dec.opset_import)); m.ir_version = dec.ir_version
save(m, os.path.join(a.out, "decoder.onnx"), "decoder.onnx.data"); print("decoder ok", flush=True)
