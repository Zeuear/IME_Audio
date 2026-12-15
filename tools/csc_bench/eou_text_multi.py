"""多语种「这句话说完没有」文字分类器：zh / en / hi / ne。

训练：各语种维基 + 听写日志里较早的中文识别文字；整句为「说完」，句中截断（中文按字、其它按词）为「没说完」。
评测：FLEURS test 转写（整句 / 随机按词截断各一半）+ 12-13 人工标注的中文真实切点。
用法：python eou_text_multi.py <st.tsv> <log> --eval-since "2026-12-13 10:16" --out <dir>
"""
import argparse
import csv
import random
import sys
import time
from pathlib import Path

import numpy as np
import pyarrow.parquet as pq
import torch
from huggingface_hub import HfFileSystem, hf_hub_download
from transformers import AutoModelForSequenceClassification, AutoTokenizer

sys.path.insert(0, str(Path(__file__).parent))
from eou_text_zh import load_eval, load_log_texts, report, strip_punct  # noqa: E402

LANGS = {  # 维基子集, FLEURS 目录, 句末标点, 是否按字切
    "zh": ("zh", "cmn_hans_cn", "。！？!?", True),
    "en": ("en", "en_us", ".?!", False),
    "hi": ("hi", "hi_in", "।?!.", False),
    "ne": ("ne", "ne_np", "।?!.", False),
}


def norm(text, lang):
    text = strip_punct(text)
    return text.lower() if lang == "en" else text


def split_sentences(text, ends):
    out, cur = [], ""
    for i, c in enumerate(text):
        cur += c
        if c in ends and (i + 1 == len(text) or text[i + 1] in " \n\"'”’)」"):
            out.append(cur.strip())
            cur = ""
    return out


def units(text, by_char):
    return list(text) if by_char else text.split()


def join(us, by_char):
    return "".join(us) if by_char else " ".join(us)


def truncate(sent, lang, rng):
    """句中随机截断；截不出来返回 None"""
    by_char = LANGS[lang][3]
    us = units(norm(sent, lang), by_char)
    if len(us) < 2:
        return None
    return join(us[:rng.randint(1, len(us) - 1)], by_char)


def make_examples(paras, lang, rng, cap):
    ends, by_char = LANGS[lang][2], LANGS[lang][3]
    xs = []
    for p in paras:
        sents = [s for s in split_sentences(p, ends) if len(units(norm(s, lang), by_char)) >= 2]
        for i, s in enumerate(sents):
            k = rng.choice([0, 0, 1, 2])
            prefix = " ".join(sents[max(0, i - k):i])
            pre = norm(prefix, lang)
            full = norm(prefix + " " + s, lang)
            if len(full) <= 300:
                xs.append((full, 1))
            cut = truncate(s, lang, rng)
            if cut:
                xs.append(((pre + ("" if by_char else " ") + cut).strip(), 0))
        if len(xs) >= cap:
            break
    return xs[:cap]


def wiki_paragraphs(sub, n):
    fs = HfFileSystem()
    files = sorted(fs.glob(f"datasets/wikimedia/wikipedia/20231101.{sub}/*.parquet"))
    paras = []
    with fs.open(files[0]) as f:
        for batch in pq.ParquetFile(f).iter_batches(batch_size=256, columns=["text"]):
            for doc in batch.column(0).to_pylist():
                paras += [p for p in doc.split("\n") if len(p) > 40]
            if len(paras) >= n:
                break
    return paras[:n]


def fleurs_sentences(code):
    path = hf_hub_download("google/fleurs", f"data/{code}/test.tsv", repo_type="dataset")
    with open(path, encoding="utf-8") as f:
        return list(dict.fromkeys(r[2] for r in csv.reader(f, delimiter="\t", quoting=csv.QUOTE_NONE)))


def score(model, tok, texts):
    out = []
    with torch.no_grad():
        for i in range(0, len(texts), 64):
            enc = tok(texts[i:i + 64], padding=True, truncation=True, max_length=64, return_tensors="pt").to(model.device)
            out += torch.softmax(model(**enc).logits, -1)[:, 1].tolist()
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("tsv")
    ap.add_argument("log")
    ap.add_argument("--eval-since", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--base", default="nreimers/mMiniLMv2-L6-H384-distilled-from-XLMR-Large")
    ap.add_argument("--per-lang", type=int, default=120000)
    ap.add_argument("--epochs", type=int, default=2)
    args = ap.parse_args()
    rng = random.Random(0)
    torch.manual_seed(0)

    train = []
    for lang, (sub, _, _, _) in LANGS.items():
        xs = make_examples(wiki_paragraphs(sub, 60000), lang, rng, args.per_lang)
        print(f"{lang}: 维基样本 {len(xs)}", flush=True)
        train += xs
    logs = load_log_texts(args.log, args.eval_since[:10])
    train += make_examples(logs, "zh", rng, 10 ** 9) * 3
    rng.shuffle(train)
    print(f"训练样本 {len(train)}", flush=True)

    tok = AutoTokenizer.from_pretrained(args.base, truncation_side="left")
    model = AutoModelForSequenceClassification.from_pretrained(args.base, num_labels=2).cuda()
    opt = torch.optim.AdamW(model.parameters(), lr=8e-5)
    bs = 64
    steps = args.epochs * len(train) // bs
    sched = torch.optim.lr_scheduler.LambdaLR(opt, lambda s: max(0.0, 1 - s / steps))
    model.train()
    for ep in range(args.epochs):
        for i in range(0, len(train), bs):
            batch = train[i:i + bs]
            enc = tok([x for x, _ in batch], padding=True, truncation=True, max_length=64, return_tensors="pt").to("cuda")
            loss = model(**enc, labels=torch.tensor([y for _, y in batch]).cuda()).loss
            loss.backward()
            opt.step()
            sched.step()
            opt.zero_grad()
        print(f"epoch {ep + 1} loss {loss.item():.3f}", flush=True)
    model.save_pretrained(args.out)
    tok.save_pretrained(args.out)
    model.eval()

    print("\n== FLEURS（整句 = 说完，随机截断 = 没说完）==")
    for lang, (_, code, _, _) in LANGS.items():
        sents = fleurs_sentences(code)
        texts = [norm(s, lang) for s in sents]
        labels = [1] * len(texts)
        for s in sents:
            cut = truncate(s, lang, rng)
            if cut:
                texts.append(cut)
                labels.append(0)
        report(f"[{lang}]", score(model, tok, texts), labels, [0.3, 0.5])

    rows = load_eval(args.tsv, args.eval_since)
    model.cpu()
    t0 = time.perf_counter()
    zs = [score(model, tok, [norm(r[4], "zh")])[0] for r in rows]
    print(f"\nCPU 单条推理 {1000 * (time.perf_counter() - t0) / len(rows):.1f} ms")
    report("== 中文真实切点（12-13）==", zs, [r[2] for r in rows], [0.3, 0.5])


if __name__ == "__main__":
    main()
