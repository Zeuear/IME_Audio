# 把 melser 的 cohere-transcribe-2.0-nano ONNX（encoder/cache_init/decoder 三图）图手术成 sherpa-onnx 的 Cohere 通道格式：
#   encoder.onnx : mel[1,128,T] -> cross_k/cross_v [4,1,S,1024]
#   decoder.onnx : tokens[1,T], self_k, self_v [4,1,8,MAX,128], cross_k, cross_v, offset[] -> logits[1,1,V], self_k', self_v'
# sherpa 的 prompt 是旧版 9 token，2.0 是 6 token [▁, startofcontext, sot, pnc, verbatim|clean, lang]，
# 所以 prefill 时（T>1）图内忽略传入 token，只取 lang(tokens[3]) 和 itn(tokens[6]) 重建 2.0 的 prompt；
# sherpa 之后每步 offset 比真实长度多 3，图内用 offset-3 当真实缓存长度。
import sys, copy
import numpy as np, onnx
from onnx import helper as H, TensorProto as TP, numpy_helper as NH

SRC = sys.argv[1]; DST = sys.argv[2]
MAXLEN = 384
L = 4

def load(name):
    return onnx.load(f"{SRC}/{name}/model.onnx", load_external_data=True)

def inline(model, pfx, io_map, init_pfx=None):
    """把 model 的节点内联：io_map 里的名字映射到外部张量，初始化器用 init_pfx，其余中间张量加 pfx。"""
    g = model.graph
    inits = {i.name for i in g.initializer}
    def mp(n):
        if n == "": return ""
        if n in io_map: return io_map[n]
        if n in inits: return (init_pfx or pfx) + n
        return pfx + n
    nodes = []
    for nd in g.node:
        assert not any(a.type in (onnx.AttributeProto.GRAPH, onnx.AttributeProto.GRAPHS) for a in nd.attribute)
        n2 = copy.deepcopy(nd)
        n2.name = pfx + nd.name
        n2.input[:] = [mp(x) for x in nd.input]
        n2.output[:] = [mp(x) for x in nd.output]
        nodes.append(n2)
    new_inits = []
    for t in g.initializer:
        t2 = copy.deepcopy(t); t2.name = (init_pfx or pfx) + t.name; new_inits.append(t2)
    return nodes, new_inits

def const_i64(name, vals):
    return NH.from_array(np.array(vals, dtype=np.int64), name)

def vi(name, et, shape):
    return H.make_tensor_value_info(name, et, shape)

def save(model, path, loc):
    # onnx 遇到已存在的外部数据文件会"追加"而不是覆盖：重跑脚本会让 .data 翻倍（旧块变成冗余），先删掉
    import os
    for f in (path, os.path.join(os.path.dirname(path), loc)):
        if os.path.exists(f): os.remove(f)
    onnx.save_model(model, path, save_as_external_data=True, all_tensors_to_one_file=True,
                    location=loc, size_threshold=1024)

# ---------------- encoder ----------------
enc, ci = load("encoder"), load("cache_init")
nodes = []; inits = []
nodes.append(H.make_node("Transpose", ["mel"], ["feats"], perm=[0, 2, 1]))
nodes.append(H.make_node("Shape", ["feats"], ["f_shape"], start=0, end=2))
nodes.append(H.make_node("ConstantOfShape", ["f_shape"], ["f_mask"], value=H.make_tensor("v", TP.BOOL, [1], [1])))
n1, i1 = inline(enc, "e_", {"input_features": "feats", "input.attention_mask": "f_mask",
                            "last_hidden_state": "hid", "output.attention_mask": "omask"})
cmap = {"encoder_outputs.last_hidden_state": "hid", "encoder_outputs.attention_mask": "omask"}
for l in range(L):
    cmap[f"cache.cross_attention_cache.layers.{l}.keys"] = f"ck{l}"
    cmap[f"cache.cross_attention_cache.layers.{l}.values"] = f"cv{l}"
n2, i2 = inline(ci, "c_", cmap)
nodes += n1 + n2; inits += i1 + i2
inits.append(const_i64("rs_3d", [0, 0, 1024])); inits.append(const_i64("ax0", [0]))
for kind in ("ck", "cv"):
    outs = []
    for l in range(L):
        nodes.append(H.make_node("Transpose", [f"{kind}{l}"], [f"{kind}{l}_t"], perm=[0, 2, 1, 3]))
        nodes.append(H.make_node("Reshape", [f"{kind}{l}_t", "rs_3d"], [f"{kind}{l}_r"]))
        nodes.append(H.make_node("Unsqueeze", [f"{kind}{l}_r", "ax0"], [f"{kind}{l}_u"]))
        outs.append(f"{kind}{l}_u")
    nodes.append(H.make_node("Concat", outs, ["cross_k" if kind == "ck" else "cross_v"], axis=0))
g = H.make_graph(nodes, "cohere_enc", [vi("mel", TP.FLOAT, [1, 128, "T"])],
                 [vi("cross_k", TP.FLOAT, [L, 1, "S", 1024]), vi("cross_v", TP.FLOAT, [L, 1, "S", 1024])], inits)
m = H.make_model(g, opset_imports=list(enc.opset_import)); m.ir_version = enc.ir_version
meta = m.metadata_props.add(); meta.key = "model_type"; meta.value = "cohere-transcribe-2.0-nano"
save(m, f"{DST}/encoder.onnx", "encoder.onnx.data")
print("encoder ok")

# ---------------- decoder ----------------
dec = load("decoder")
din = [i.name for i in dec.graph.input]
dout = [o.name for o in dec.graph.output]
print("dec inputs", din[:4], "...", len(din)); print("dec outputs", dout[:3], len(dout))
dinits = {i.name for i in dec.graph.initializer}

def dec_io(pfx, ids, selfc, crossc, mask):
    mp = {"decoder_input_ids": ids, "encoder_outputs.attention_mask": mask}
    for l in range(L):
        mp[f"input.cache.self_attention_cache.layers.{l}.keys"] = selfc[2 * l]
        mp[f"input.cache.self_attention_cache.layers.{l}.values"] = selfc[2 * l + 1]
        mp[f"input.cache.cross_attention_cache.layers.{l}.keys"] = crossc[2 * l]
        mp[f"input.cache.cross_attention_cache.layers.{l}.values"] = crossc[2 * l + 1]
    outc = []
    for l in range(L):
        for kv in ("keys", "values"):
            nm = f"{pfx}out_{l}_{kv}"; mp[f"output.cache.self_attention_cache.layers.{l}.{kv}"] = nm; outc.append(nm)
    mp["logits"] = f"{pfx}logits"
    return mp, outc

main = []; minit = []
# 初始化器只加一份（内联时共用 "d_" 前缀）
_, shared_inits = inline(dec, "x_", {}, init_pfx="d_")
minit += shared_inits
minit += [const_i64("c_one", [1]), const_i64("c_zero", [0]), const_i64("c_ax0", [0]), const_i64("c_ax1", [1]),
          const_i64("c_ax2", [2]), const_i64("c_3", [3]), const_i64("c_i1", [1]),
          const_i64("c_rs4", [0, 0, 8, 128]), const_i64("c_two", [2]), const_i64("c_three", [3]),
          const_i64("c_four", [4]), const_i64("c_six", [6]), const_i64("c_seven", [7]), const_i64("c_five", [5]),
          const_i64("c_eight", [8]), const_i64("c_221", [221]), const_i64("c_222", [222]),
          NH.from_array(np.array(MAXLEN, dtype=np.int64).reshape(1), "c_max"),
          const_i64("c_pad_pre", [0, 0, 0, 0]), const_i64("c_pad_a", [0, 4]), const_i64("c_pad_c", [0]),
          const_i64("c_zshape", [1, 4, 0, 128]),
          NH.from_array(np.array(1, dtype=np.int64), "s_one"), NH.from_array(np.array(3, dtype=np.int64), "s_three"),
          NH.from_array(np.array(0, dtype=np.int64), "s_zero")]
# 真实缓存长度 = max(offset-3, 0)
main += [H.make_node("Sub", ["offset", "s_three"], ["off_m3"]), H.make_node("Max", ["off_m3", "s_zero"], ["tl0"]),
         H.make_node("Reshape", ["tl0", "c_one"], ["tl"])]
# T = tokens.shape[1]
main += [H.make_node("Shape", ["tokens"], ["tk_shape"]), H.make_node("Gather", ["tk_shape", "c_one"], ["T1"], axis=0),
         H.make_node("Greater", ["T1", "c_one"], ["is_prefill"])]
# 编码器掩码 [1,S] int32 全 1
main += [H.make_node("Shape", ["cross_k"], ["ck_shape"]), H.make_node("Gather", ["ck_shape", "c_two"], ["S1"], axis=0),
         H.make_node("Concat", ["c_one", "S1"], ["m_shape"], axis=0),
         H.make_node("ConstantOfShape", ["m_shape"], ["enc_mask"], value=H.make_tensor("v", TP.INT32, [1], [1]))]
# cross cache：[L,1,S,1024] -> 每层 [1,8,S,128]
crossc = []
for l in range(L):
    for kind, src in (("k", "cross_k"), ("v", "cross_v")):
        main += [H.make_node("Gather", [src, f"c_l{l}"], [f"cr_{kind}{l}_g"], axis=0) if False else None]
main = [n for n in main if n is not None]
for l in range(L):
    minit.append(NH.from_array(np.array(l, dtype=np.int64), f"c_l{l}"))
    for kind, src in (("k", "cross_k"), ("v", "cross_v")):
        main += [H.make_node("Gather", [src, f"c_l{l}"], [f"cr_{kind}{l}_g"], axis=0),
                 H.make_node("Reshape", [f"cr_{kind}{l}_g", "c_rs4"], [f"cr_{kind}{l}_r"]),
                 H.make_node("Transpose", [f"cr_{kind}{l}_r"], [f"cr_{kind}{l}"], perm=[0, 2, 1, 3])]
        crossc.append(f"cr_{kind}{l}")
# else 分支用：直接从静态缓存里切出 [1,4,n,128]（一次 Slice，不整层 Gather 拷贝）
selfc_sl = []
minit += [const_i64("sl_ax", [0, 2, 3])]
for l in range(L):
    minit += [const_i64(f"sl_s{l}", [l, 0, 0]), const_i64(f"sl_e{l}", [l + 1, 4])]
    for kind, src in (("k", "self_k"), ("v", "self_v")):
        main += [H.make_node("Concat", [f"sl_e{l}", "tl"], [f"sf_{kind}{l}_e"], axis=0),
                 H.make_node("Slice", [src, f"sl_s{l}", f"sf_{kind}{l}_e", "sl_ax"], [f"sf_{kind}{l}_5"]),
                 H.make_node("Squeeze", [f"sf_{kind}{l}_5", "c_ax0"], [f"sf_{kind}{l}"])]
        selfc_sl.append(f"sf_{kind}{l}")
# 注意 selfc 排列: [k0,v0,k1,v1,...]，上面循环是 for l: k,v，正好一致

# ---- then 分支：prefill，展开 6 步 ----
t_nodes = [H.make_node("Slice", ["tokens", "c_3", "c_four", "c_ax1"], ["lang"]),
           H.make_node("Slice", ["tokens", "c_six", "c_seven", "c_ax1"], ["itn"]),
           H.make_node("Equal", ["itn", "c_eight"], ["is_itn"]),
           H.make_node("Where", ["is_itn", "c_222", "c_221"], ["mode_f"]),
           H.make_node("Reshape", ["mode_f", "c_pp_shape"], ["mode"])]
minit += [const_i64("c_pp_shape", [1, 1]),
          NH.from_array(np.array([[13764]], dtype=np.int64), "p0"), NH.from_array(np.array([[7]], dtype=np.int64), "p1"),
          NH.from_array(np.array([[4]], dtype=np.int64), "p2"), NH.from_array(np.array([[5]], dtype=np.int64), "p3")]
prompt = ["p0", "p1", "p2", "p3", "mode", "lang"]
t_nodes.append(H.make_node("ConstantOfShape", ["c_zshape"], ["z0"], value=H.make_tensor("v", TP.FLOAT, [1], [0.0])))
cur = ["z0"] * (2 * L)
for s, tok in enumerate(prompt):
    pfx = f"s{s}_"
    mp, outc = dec_io(pfx, tok, cur, crossc, "enc_mask")
    nn, _ = inline(dec, pfx, mp, init_pfx="d_")
    t_nodes += nn; cur = outc
t_nodes += [H.make_node("Identity", [f"s5_logits"], ["t_logits"])] + [H.make_node("Identity", [c], [f"t_o{i}"]) for i, c in enumerate(cur)]
t_out = [vi("t_logits", TP.FLOAT, [1, 1, 16384])] + [vi(f"t_o{i}", TP.FLOAT, [1, 4, "n", 128]) for i in range(2 * L)]
then_g = H.make_graph(t_nodes, "prefill", [], t_out)

# ---- else 分支：单步 ----
mp, outc = dec_io("e0_", "tokens", selfc_sl, crossc, "enc_mask")
en, _ = inline(dec, "e0_", mp, init_pfx="d_")
en += [H.make_node("Identity", ["e0_logits"], ["f_logits"])] + [H.make_node("Identity", [c], [f"f_o{i}"]) for i, c in enumerate(outc)]
f_out = [vi("f_logits", TP.FLOAT, [1, 1, 16384])] + [vi(f"f_o{i}", TP.FLOAT, [1, 4, "n", 128]) for i in range(2 * L)]
else_g = H.make_graph(en, "step", [], f_out)

if_outs = ["logits"] + [f"nc{i}" for i in range(2 * L)]
main.append(H.make_node("If", ["is_prefill"], if_outs, then_branch=then_g, else_branch=else_g))
# 尾部：4 层先堆叠再一次 Pad 成 [L,1,8,MAX,128]
minit += [const_i64("c_e0", [0, 0, 4]), const_i64("c_e1", [0]), const_i64("c_pre5", [0, 0, 0, 0, 0]), const_i64("c_ax1u", [1])]
for kind_i, kind in ((0, "k"), (1, "v")):
    cs = [f"nc{2 * l + kind_i}" for l in range(L)]
    o = f"st_{kind}"
    main += [H.make_node("Concat", cs, [f"{o}_c"], axis=0),
             H.make_node("Unsqueeze", [f"{o}_c", "c_ax1u"], [f"{o}_u"]),
             H.make_node("Shape", [f"{o}_u"], [f"{o}_sh"]), H.make_node("Gather", [f"{o}_sh", "c_three"], [f"{o}_n"], axis=0),
             H.make_node("Sub", ["c_max", f"{o}_n"], [f"{o}_rem"]),
             H.make_node("Concat", ["c_pre5", "c_e0", f"{o}_rem", "c_e1"], [f"{o}_pads"], axis=0),
             H.make_node("Pad", [f"{o}_u", f"{o}_pads"], ["out_self_k" if kind == "k" else "out_self_v"])]

ins = [vi("tokens", TP.INT64, [1, "T"]),
       vi("self_k", TP.FLOAT, [L, 1, 8, MAXLEN, 128]), vi("self_v", TP.FLOAT, [L, 1, 8, MAXLEN, 128]),
       vi("cross_k", TP.FLOAT, [L, 1, "S", 1024]), vi("cross_v", TP.FLOAT, [L, 1, "S", 1024]),
       vi("offset", TP.INT64, [])]
outs = [vi("logits", TP.FLOAT, [1, 1, 16384]),
        vi("out_self_k", TP.FLOAT, [L, 1, 8, MAXLEN, 128]), vi("out_self_v", TP.FLOAT, [L, 1, 8, MAXLEN, 128])]
g = H.make_graph(main, "cohere_dec", ins, outs, minit)
m = H.make_model(g, opset_imports=list(dec.opset_import)); m.ir_version = dec.ir_version
save(m, f"{DST}/decoder.onnx", "decoder.onnx.data")
print("decoder ok")
