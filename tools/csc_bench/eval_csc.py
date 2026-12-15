# @brief 中文拼写纠错（MacBERT4CSC）效果试验：读识别结果，逐字给出候选，可选对照标准文本打分。
#
# 用法（在 tools/csc_bench 下）：
#   ../asr_bench/.venv/Scripts/python.exe eval_csc.py hyp.txt [--ref ref.txt] [--terms terms.txt] [--th 0.5]
#   hyp.txt   识别结果，一行一段
#   ref.txt   念的原文，与 hyp.txt 逐行对应；字数不同的行只显示候选、不计分
#   terms.txt 词典术语，一行一个；这些位置不提候选
import argparse
import re
import sys
import time
from pathlib import Path

import torch
from transformers import BertForMaskedLM, BertTokenizerFast

MODEL = "shibing624/macbert4csc-base-chinese"
CJK = re.compile(r"[一-鿿]")


def load_lines(path):
    return [l.rstrip("\n") for l in Path(path).open(encoding="utf-8-sig")] if path else []


def protected_spans(text, terms):
    spans = set()
    for t in terms:
        for m in re.finditer(re.escape(t), text):
            spans.update(range(m.start(), m.end()))
    return spans


def suggest(model, tok, text, terms, th, topk=3):
    """返回 (改后文本, [(位置, 原字, [(候选, 概率)...])])；只改单个汉字、概率过阈值的位置"""
    enc = tok(text, return_offsets_mapping=True, return_tensors="pt", truncation=True, max_length=512)
    offsets = enc.pop("offset_mapping")[0].tolist()
    with torch.no_grad():
        probs = model(**enc).logits[0].softmax(-1)
    keep = protected_spans(text, terms)
    out = list(text)
    hits = []
    for i, (s, e) in enumerate(offsets):
        if e - s != 1 or not CJK.match(text[s]) or s in keep:
            continue
        p, ids = probs[i].topk(topk + 1)
        cands = [(tok.convert_ids_to_tokens(int(x)), float(q)) for q, x in zip(p, ids)]
        cands = [(c, q) for c, q in cands if c != text[s] and len(c) == 1 and CJK.match(c)][:topk]
        if cands and cands[0][1] >= th:
            out[s] = cands[0][0]
            hits.append((s, text[s], cands))
    return "".join(out), hits


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("hyp")
    ap.add_argument("--ref")
    ap.add_argument("--terms")
    ap.add_argument("--th", type=float, default=0.5)
    args = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")

    tok = BertTokenizerFast.from_pretrained(MODEL)
    model = BertForMaskedLM.from_pretrained(MODEL, use_safetensors=True).eval()
    torch.set_num_threads(4)

    hyps, refs = load_lines(args.hyp), load_lines(args.ref)
    terms = [t.strip() for t in load_lines(args.terms) if t.strip()]
    tot = {"err": 0, "fixed": 0, "broken": 0, "chars": 0, "scored": 0}
    times = []
    for n, hyp in enumerate(hyps):
        if not hyp.strip():
            continue
        t0 = time.perf_counter()
        corr, hits = suggest(model, tok, hyp, terms, args.th)
        times.append(time.perf_counter() - t0)
        print(f"\n[{n + 1}] 识别: {hyp}")
        if hits:
            print(f"    纠正: {corr}")
            for s, o, cands in hits:
                print(f"    @{s} {o} -> " + "  ".join(f"{c}({q:.2f})" for c, q in cands))
        ref = refs[n] if n < len(refs) else ""
        if ref:
            print(f"    原文: {ref}")
            if len(ref) != len(hyp):
                print("    （字数与原文不同，不计分）")
                continue
            tot["scored"] += 1
            tot["chars"] += len(ref)
            for h, c, r in zip(hyp, corr, ref):
                if h != r:
                    tot["err"] += 1
                    tot["fixed"] += c == r
                elif c != r:
                    tot["broken"] += 1

    if times:
        print(f"\n每段平均 {sum(times) / len(times) * 1000:.0f} ms（CPU 4 线程，首段含预热）")
    if tot["scored"]:
        print(f"计分 {tot['scored']} 行 / {tot['chars']} 字：识别错字 {tot['err']}，"
              f"改对 {tot['fixed']}，改错原本正确的字 {tot['broken']}")


if __name__ == "__main__":
    main()
