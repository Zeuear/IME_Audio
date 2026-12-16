"""把 EOU 分类器导出成程序用的 ONNX：按语料裁剪嵌入词表，分词仍用完整词表。

输出目录：
  model.onnx  输入 input_ids / attention_mask（int64，[1, T]），输出 logits [1, 2]
  vocab.tsv   每行 "piece\\tscore\\tid"，按原 id 顺序；id 为裁剪后的嵌入行号，没保留的 token 记为 <unk>
  tok_cases.tsv  分词对照用例："原文\\t归一化文本\\tid 列表"，C++ 单测逐条比对
  prob_cases.tsv 概率对照用例："原文\\t说完概率"（导出的 ONNX，Python 分词）
用法: eou_export.py <model_dir> <out_dir> <语料文件...>   语料: .jsonl(text) / .tsv(末列) / .parquet(text 列)
"""
import json
import random
import sys
import unicodedata
from pathlib import Path

import numpy as np
import pyarrow.parquet as pq
import torch
from transformers import AutoModelForSequenceClassification, AutoTokenizer

sys.path.insert(0, str(Path(__file__).parent))
from eou_text_zh import strip_punct  # noqa: E402


def norm(text):
    # 与 C++ EouClassifier 一致：不含汉字、天城文时按英文小写
    t = strip_punct(text)
    if not any("一" <= c <= "鿿" or "ऀ" <= c <= "ॿ" for c in t):
        t = t.lower()
    return t


def corpus(paths, cap=200000):
    for p in paths:
        p = Path(p)
        n = 0
        if p.suffix == ".parquet":
            for batch in pq.ParquetFile(p).iter_batches(columns=["text"], batch_size=1000):
                for t in batch.column(0).to_pylist():
                    for line in t.split("\n"):
                        if line.strip():
                            yield line
                            n += 1
                if n >= cap:
                    break
            continue
        with open(p, encoding="utf-8") as f:
            for line in f:
                if n >= cap:
                    break
                line = line.rstrip("\n")
                yield json.loads(line)["text"] if p.suffix == ".jsonl" else line.split("\t")[-1]
                n += 1


def single_char_ok(piece):
    body = piece.replace("▁", "")
    if len(body) != 1:
        return False
    o = ord(body)
    return o < 0x250 or 0x0900 <= o <= 0x097F or 0x4E00 <= o <= 0x9FFF or 0x3400 <= o <= 0x4DBF


def main():
    src, out, paths = sys.argv[1], Path(sys.argv[2]), sys.argv[3:]
    out.mkdir(parents=True, exist_ok=True)
    tok = AutoTokenizer.from_pretrained(src, truncation_side="left")
    model = AutoModelForSequenceClassification.from_pretrained(src).eval()
    pieces = json.loads(Path(src, "tokenizer.json").read_text(encoding="utf-8"))["model"]["vocab"]

    keep = set(range(4))
    keep |= {i for i, (p, _) in enumerate(pieces) if single_char_ok(p)}
    samples = []
    rng = random.Random(0)
    for text in corpus(paths):
        ids = tok(norm(text), add_special_tokens=False)["input_ids"]
        keep.update(ids)
        if rng.random() < 0.01:
            samples.append(text)
            # 再加一条截断的前缀，模拟句中切段
            cut = rng.randint(1, max(1, len(text) - 1))
            samples.append(text[:cut])
    kept = sorted(keep)
    remap = {old: new for new, old in enumerate(kept)}
    print(f"vocab {len(pieces)} -> {len(kept)}")

    # 裁剪嵌入：新词表第 k 行 = 原第 kept[k] 行
    emb = model.roberta.embeddings.word_embeddings
    new_emb = torch.nn.Embedding(len(kept), emb.embedding_dim, padding_idx=remap[1])
    new_emb.weight.data = emb.weight.data[kept].clone()
    model.roberta.embeddings.word_embeddings = new_emb
    model.config.vocab_size = len(kept)

    unk = remap[3]
    with open(out / "vocab.tsv", "w", encoding="utf-8", newline="\n") as f:
        for i, (p, s) in enumerate(pieces):
            assert "\t" not in p and "\n" not in p, p
            f.write(f"{p}\t{s:.6f}\t{remap.get(i, unk)}\n")

    dummy = (torch.tensor([[0, 5, 2]]), torch.tensor([[1, 1, 1]]))
    torch.onnx.export(model, dummy, str(out / "model.onnx"), input_names=["input_ids", "attention_mask"],
                      output_names=["logits"], opset_version=17, dynamo=False,
                      dynamic_axes={"input_ids": {0: "b", 1: "t"}, "attention_mask": {0: "b", 1: "t"}, "logits": {0: "b"}})

    # 分词用例：原文、归一化后文本、完整词表 id 经 remap（含 <s></s>、左截断 64）
    with open(out / "tok_cases.tsv", "w", encoding="utf-8", newline="\n") as f:
        for text in samples:
            if "\t" in text:
                continue
            n = norm(text)
            ids = tok(n, truncation=True, max_length=64)["input_ids"]
            f.write(f"{text}\t{n}\t{' '.join(str(remap.get(i, unk)) for i in ids)}\n")
    print(f"tok cases {len(samples)}")

    # 裁剪前后对比：原模型（完整词表）vs 导出的 ONNX（裁剪词表）
    import onnxruntime as ort
    ref_model = AutoModelForSequenceClassification.from_pretrained(src).eval()
    sess = ort.InferenceSession(str(out / "model.onnx"), providers=["CPUExecutionProvider"])
    diffs, flips = [], 0
    probs = open(out / "prob_cases.tsv", "w", encoding="utf-8", newline="\n")
    for text in samples[:3000]:
        ids = tok(norm(text), truncation=True, max_length=64)["input_ids"]
        with torch.no_grad():
            p0 = torch.softmax(ref_model(torch.tensor([ids])).logits, -1)[0, 1].item()
        new = np.array([[remap.get(i, unk) for i in ids]], dtype=np.int64)
        lg = sess.run(None, {"input_ids": new, "attention_mask": np.ones_like(new)})[0][0]
        p1 = float(np.exp(lg[1]) / np.exp(lg).sum())
        diffs.append(abs(p1 - p0))
        flips += (p0 < 0.3) != (p1 < 0.3)
        if "\t" not in text and len(diffs) <= 300:
            probs.write(f"{text}\t{p1:.6f}\n")
    probs.close()
    print(f"parity n={len(diffs)} maxdiff {max(diffs):.5f} flips@0.3 {flips}")


if __name__ == "__main__":
    main()
