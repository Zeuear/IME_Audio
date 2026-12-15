"""中文「这句话说完没有」文字分类器：训练 + 在听写日志上评测。

训练数据：中文维基 + 听写日志里较早的识别文字，按句号切句；整句为「说完」，句中随机截断为「没说完」。
文字去掉标点，模拟流式模型的实时字幕。评测集是 eval_labels 里人工标注的切点。
用法：python eou_text_zh.py <st.tsv> <log> --eval-since "2026-12-13 15:00" --out <dir>
"""
import argparse
import random
import re
import time
import unicodedata

import numpy as np
import pyarrow.parquet as pq
import torch
from huggingface_hub import hf_hub_download
from transformers import AutoModelForSequenceClassification, AutoTokenizer

SENT_END = "。！？!?"
RAW = re.compile(r'^(\S+ \S+) \| DEBUG \| Utterance #\d+ raw="(.*)" final=')

# 12-13 那次录音里（id 1~138）人工标注：切在句中的段；无法判断的段不计
INCOMPLETE = {1, 2, 3, 5, 6, 9, 10, 11, 24, 25, 36, 47, 53, 55, 62, 65, 66, 70, 71, 78, 81, 88,
              97, 99, 108, 109, 111, 116, 119, 125, 127, 134}
SKIP = {15, 16, 17, 21, 49, 72, 84, 92, 102, 103, 106, 118, 131, 135}

# 对照：句尾悬空词规则
DANGLING = ("的", "是", "在", "被", "把", "和", "跟", "给", "对", "从", "这", "那", "这个", "那个", "就是",
            "然后", "所以", "但是", "因为", "可能", "会", "要", "还", "就", "我", "你", "他", "说")


def strip_punct(text):
    text = unicodedata.normalize("NFKC", text)
    text = "".join(c for c in text if not unicodedata.category(c).startswith("P"))
    return re.sub(r"\s+", " ", text).strip()


def split_sentences(text):
    out, cur = [], ""
    for c in text:
        cur += c
        if c in SENT_END:
            out.append(cur)
            cur = ""
    return out  # 丢掉最后没有句末标点的残句


def make_examples(paragraphs, rng):
    xs = []
    for p in paragraphs:
        sents = [s for s in split_sentences(p) if len(strip_punct(s)) >= 2]
        for i, s in enumerate(sents):
            # 一段音频里可能有前面几句
            k = rng.choice([0, 0, 1, 2])
            prefix = "".join(sents[max(0, i - k):i])
            full = strip_punct(prefix + s)
            if 2 <= len(full) <= 200:
                xs.append((full, 1))
            body = s.rstrip(SENT_END)
            if len(body) >= 3:
                cut = rng.randint(1, len(body) - 1)
                part = strip_punct(prefix + body[:cut])
                if len(part) >= 1:
                    xs.append((part, 0))
    return xs


def load_log_texts(log, before):
    texts = []
    with open(log, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = RAW.match(line)
            if m and m[1] < before and "unk" not in m[2]:
                texts.append(m[2])
    return texts


def load_eval(tsv, since):
    rows = []
    with open(tsv, encoding="utf-8") as f:
        next(f)
        for line in f:
            t, uid, _, prob, text = line.rstrip("\n").split("\t")
            if t >= since and int(uid) not in SKIP and text:
                rows.append((int(uid), strip_punct(text), 0 if int(uid) in INCOMPLETE else 1, float(prob), text))
    return rows


def report(name, scores, labels, ths):
    scores, labels = np.array(scores), np.array(labels)
    inc, com = labels == 0, labels == 1
    print(f"\n{name}  (没说完 {inc.sum()} 段 / 说完 {com.sum()} 段)")
    for th in ths:
        pred_inc = scores < th
        print(f"  阈值 {th:<5}: 句中断句认出 {pred_inc[inc].sum():>2}/{inc.sum()}  "
              f"完整句误判 {pred_inc[com].sum():>2}/{com.sum()}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("tsv")
    ap.add_argument("log")
    ap.add_argument("--eval-since", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--wiki", type=int, default=40000)
    ap.add_argument("--base", default="hfl/rbt3")
    ap.add_argument("--epochs", type=int, default=2)
    args = ap.parse_args()
    rng = random.Random(0)
    torch.manual_seed(0)

    wiki = hf_hub_download("wikimedia/wikipedia", "20231101.zh/train-00000-of-00006.parquet", repo_type="dataset")
    paras = []
    for batch in pq.ParquetFile(wiki).iter_batches(batch_size=512, columns=["text"]):
        for doc in batch.column(0).to_pylist():
            paras += [p for p in doc.split("\n") if len(p) > 20]
        if len(paras) >= args.wiki:
            break
    paras = paras[:args.wiki]
    logs = load_log_texts(args.log, args.eval_since[:10])
    train = make_examples(paras, rng) + make_examples(logs, rng) * 3
    rng.shuffle(train)
    print(f"wiki {len(paras)} 段, 日志 {len(logs)} 句, 训练样本 {len(train)}")

    tok = AutoTokenizer.from_pretrained(args.base, truncation_side="left")
    model = AutoModelForSequenceClassification.from_pretrained(args.base, num_labels=2).cuda()
    opt = torch.optim.AdamW(model.parameters(), lr=5e-5)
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
        print(f"epoch {ep + 1} loss {loss.item():.3f}")
    model.save_pretrained(args.out)
    tok.save_pretrained(args.out)

    rows = load_eval(args.tsv, args.eval_since)
    model.eval().cpu()
    scores, cost = [], []
    with torch.no_grad():
        for _, text, _, _, _ in rows:
            t0 = time.perf_counter()
            enc = tok(text, truncation=True, max_length=64, return_tensors="pt")
            scores.append(torch.softmax(model(**enc).logits, -1)[0, 1].item())
            cost.append(time.perf_counter() - t0)
    labels = [r[2] for r in rows]
    print(f"\nCPU 推理平均 {1000 * np.mean(cost):.1f} ms")
    report("文字模型", scores, labels, [0.3, 0.5, 0.7])
    report("Smart Turn（声音）", [r[3] for r in rows], labels, [0.5])
    report("悬空词规则", [0.0 if r[1].endswith(DANGLING) else 1.0 for r in rows], labels, [0.5])
    print("\n逐段：")
    for (uid, _, y, st, raw), s in zip(rows, scores):
        flag = "没说完" if y == 0 else "说完  "
        print(f"  #{uid:<4}{flag} 文字 {s:.2f}  声音 {st:.2f}  {raw[-24:]}")


if __name__ == "__main__":
    main()
