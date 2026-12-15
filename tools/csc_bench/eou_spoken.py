"""第二版「说完没有」分类器：在维基之外加入口语语料和口语化增强。

口语语料（均可商用）：Tatoeba（CC-BY 2.0 FR）zh/en/hi，Taskmaster-1（CC BY 4.0）en，听写日志里较早的中文识别文字。
增强：插语气词、重复字词、说完的句尾带语气词；没说完的截断处也可能跟着语气词。
评测：中文真实切点（12-13）、FLEURS、Tatoeba 留出集。
用法：python eou_spoken.py <st.tsv> <log> <语料目录> --eval-since "2026-12-13 10:16" --out <dir>
     [--langs zh,en,hi,ne] [--base nreimers/mMiniLMv2-L6-H384-distilled-from-XLMR-Large]
"""
import argparse
import bz2
import json
import random
import sys
from pathlib import Path

import torch
from transformers import AutoModelForSequenceClassification, AutoTokenizer

sys.path.insert(0, str(Path(__file__).parent))
from eou_text_multi import (LANGS, fleurs_sentences, join, make_examples, norm, score,  # noqa: E402
                            split_sentences, truncate, units, wiki_paragraphs)
from eou_text_zh import load_eval, load_log_texts, report  # noqa: E402

TATOEBA = {"zh": "cmn", "en": "eng", "hi": "hin"}
FILLERS = {
    "zh": ["嗯", "呃", "啊", "那个", "就是", "然后", "这个"],
    "en": ["um", "uh", "like", "you know", "so", "well", "i mean"],
    "hi": ["तो", "मतलब", "अच्छा", "हाँ", "वो", "यानी"],
    "ne": ["अनि", "त्यसो भए", "हजुर", "अँ", "भनेको", "चाहिँ"],
}
TAIL_FILLERS = {"zh": ["嗯", "啊", "哦", "吧"], "en": ["um", "okay", "yeah"], "hi": ["हाँ", "ना"], "ne": ["है", "हजुर"]}
HOLDOUT = 2000


def augment(text, lang, rng, complete):
    by_char = LANGS[lang][3]
    us = units(text, by_char)
    if not us:
        return text
    if rng.random() < 0.3:
        us.insert(rng.randint(0, len(us) - 1), rng.choice(FILLERS[lang]))
    if rng.random() < 0.15:
        i = rng.randrange(len(us))
        us.insert(i, us[i])
    if complete and rng.random() < 0.1:
        us.append(rng.choice(TAIL_FILLERS[lang]))
    if not complete and rng.random() < 0.15:
        us.append(rng.choice(FILLERS[lang]))
    return join(us, by_char)


def spoken_examples(utts, lang, rng, context=True):
    """utts 是一句或一轮话；整轮为说完，句中截断为没说完。context 时带上前一两句"""
    ends = LANGS[lang][2]
    xs = []
    for i, u in enumerate(utts):
        u = u.strip()
        if not u:
            continue
        if u[-1] not in ends + "。！？":
            u += "。" if lang == "zh" else "."
        prev = ""
        if context and i > 0 and rng.random() < 0.3:
            prev = norm(utts[i - 1], lang)
        sep = "" if LANGS[lang][3] else " "
        full = norm(u, lang)
        if not full:
            continue
        xs.append(((prev + sep + augment(full, lang, rng, True)).strip(), 1))
        cut = truncate(u, lang, rng)
        if cut:
            xs.append(((prev + sep + augment(cut, lang, rng, False)).strip(), 0))
    return xs


IV_NAME = {"hi": "hindi", "ne": "nepali"}
IV_FINAL = {
    "ne": ("छ", "छन्", "छु", "छौँ", "छौं", "हो", "होइन", "थियो", "थिए", "थिएँ", "भयो", "पर्छ", "नुहोस्", "ँ", "हजुर", "है", "नि", "ल"),
    "hi": ("है", "हैं", "था", "थी", "थे", "हूँ", "हूं", "हो", "गा", "गी", "गे", "िए", "जी", "ठीक", "नहीं", "ना",
           "ता", "ती", "ते", "या", "यी", "ये", "गए", "गई", "रहे", "रहा", "रही", "किया", "दिया", "लिया", "भेजा",
           "करें", "दें", "लें", "देना", "िएगा", "बाय", "ओके"),
}
IV_DANGLING = {
    "ne": {"र", "अनि", "तर", "भने", "कि", "को", "का", "की", "मा", "ले", "लाई", "बाट", "चाहिँ", "पनि", "जस्तो",
           "भन्दाखेरि", "गर्दाखेरि", "भनेर", "गरेर", "किनभने"},
    "hi": {"और", "कि", "के", "की", "का", "में", "से", "को", "पर", "लेकिन", "या", "जो", "अगर", "क्योंकि", "भी",
           "जैसे", "वह", "ये", "यह", "मतलब"},
}


def verb_near_end(ws, lang):
    return any(w.endswith(IV_FINAL[lang]) for w in ws[-3:])


def indicvoices_examples(corpus, lang, rng, exclude):
    """自然口语切片：句末动词/简短应答结尾为说完，连词/后置词结尾为没说完，片段中间截断也为没说完。
    标签是启发式的（白银标签），评测用的说话人排除在外"""
    xs = []
    with open(Path(corpus) / f"iv_{IV_NAME[lang]}.tsv", encoding="utf-8") as f:
        for line in f:
            text, _, spk, scen, _ = line.rstrip("\n").split("\t")
            if spk in exclude or scen == "Read" or "<" in text:
                continue
            ws = text.split()
            if not ws:
                continue
            # 口语常把宾语、称呼放在动词后面（…दे देंगे आपको बाद में），所以动词在最后三个词里就算说完
            if ws[-1] in IV_DANGLING[lang]:
                xs.append((" ".join(ws), 0))
            elif len(ws) <= 3 or verb_near_end(ws, lang):
                xs.append((augment(" ".join(ws), lang, rng, True), 1))
            if len(ws) >= 6:
                pre = ws[:rng.randint(2, len(ws) - 2)]
                if pre[-1] in IV_DANGLING[lang] or not verb_near_end(pre, lang):
                    xs.append((" ".join(pre), 0))
    return xs


ADIMYTH = "adimyth/indic-smart-turn-data"


def adimyth_examples():
    """adimyth 印地对话切段标签（CC BY 4.0）：Gemini 听音频的结论优先，没有时用文本 LLM 高置信标签。
    只取其 train 划分；返回 (样本, dev/test 说话人)，后者要从其它训练数据里排除"""
    import pyarrow.parquet as pq
    from huggingface_hub import hf_hub_download

    def get(f):
        return hf_hub_download(ADIMYTH, f, repo_type="dataset")

    idx = pq.read_table(get("index/hin.parquet"), columns=["session", "chunk", "speaker_id"]).to_pylist()
    spk = {r["session"]: r["speaker_id"] for r in idx}
    audio = [json.loads(l) for l in open(get("labels/hin.audio.jsonl"), encoding="utf-8")]
    audio = [r for r in audio if r["dataset"] == "indicvoices_hin"]
    held = {r["session"] for r in audio if r["split"] != "train"}
    labels = {(r["session"], r["chunk"]): (r["spoken_text"], r["verdict"] == "complete") for r in audio if r["split"] == "train"}
    for line in open(get("labels/hin.jsonl"), encoding="utf-8"):
        r = json.loads(line)
        key = (r["session"], r["chunk"])
        if key not in labels and r["session"] not in held and r["llm_conf"] >= 0.8:
            labels[key] = (r["text"], r["endpoint_bool"])
    xs = [(norm(t, "hi"), int(y)) for t, y in labels.values() if t and "<" not in t]
    return [x for x in xs if x[0]], {spk[s] for s in held if s in spk}


def teacher_heldout(speaker):
    """约 1/7 说话人留作教师标签评测，按 id 的稳定哈希划分"""
    import zlib
    return zlib.crc32(speaker.encode()) % 7 == 0


def teacher_examples(manifest, labels, lang, rng, min_conf=0.9):
    """gemini_label.py 的教师标签：高置信的切段原样用；说完的切段再随机截一刀当没说完"""
    text = {}
    for line in open(manifest, encoding="utf-8"):
        r = json.loads(line)
        if not teacher_heldout(r["speaker"]):
            text[r["id"]] = r["text"]
    xs = []
    for line in open(labels, encoding="utf-8"):
        r = json.loads(line)
        if (r.get("confidence") or 0) < min_conf or r["id"] not in text:
            continue
        ws = norm(text[r["id"]], lang).split()
        if not ws:
            continue
        complete = r["verdict"] == "complete"
        xs.append((augment(" ".join(ws), lang, rng, complete), int(complete)))
        if complete and len(ws) >= 6:
            xs.append((" ".join(ws[:rng.randint(2, len(ws) - 2)]), 0))
    return xs


def tatoeba(path):
    with bz2.open(path, "rt", encoding="utf-8") as f:
        return [line.rstrip("\n").split("\t")[2] for line in f]


def taskmaster(corpus):
    utts = []
    for name in ("tm_self-dialogs.json", "tm_woz-dialogs.json"):
        for conv in json.load(open(Path(corpus) / name, encoding="utf-8")):
            utts += [u["text"] for u in conv["utterances"]]
    return utts


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("tsv")
    ap.add_argument("log")
    ap.add_argument("corpus")
    ap.add_argument("--eval-since", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--langs", default="zh,en,hi,ne")
    ap.add_argument("--base", default="nreimers/mMiniLMv2-L6-H384-distilled-from-XLMR-Large")
    ap.add_argument("--epochs", type=int, default=2)
    ap.add_argument("--iv", action="store_true", help="加入 IndicVoices 印地/尼泊尔自然口语")
    ap.add_argument("--adimyth", type=int, default=0, help="adimyth 印地标签的重复倍数，0 为不用")
    ap.add_argument("--teacher", action="append", default=[], help="语言,清单,教师标签,倍数；可重复")
    ap.add_argument("--en-cap", type=int, default=10 ** 9, help="英语口语样本上限")
    args = ap.parse_args()
    langs = args.langs.split(",")
    rng = random.Random(1)
    torch.manual_seed(0)

    train, heldout = [], {}
    wiki_n = {"zh": 40000, "en": 30000, "hi": 50000, "ne": 80000}
    for lang in langs:
        xs = make_examples(wiki_paragraphs(LANGS[lang][0], 60000), lang, rng, wiki_n[lang] * 2)
        xs = [(augment(t, lang, rng, y == 1), y) for t, y in xs]
        sp = []
        if lang in TATOEBA:
            sents = tatoeba(Path(args.corpus) / f"{TATOEBA[lang]}.tsv.bz2")
            rng.shuffle(sents)
            heldout[lang] = sents[:HOLDOUT]
            sents = sents[HOLDOUT:HOLDOUT + 150000]
            sp += spoken_examples(sents, lang, rng, context=False) * (3 if lang == "hi" else 1)
        if lang == "en":
            tm = taskmaster(args.corpus)
            sp += spoken_examples(tm[:150000], lang, rng)
            rng.shuffle(sp)
            sp = sp[:args.en_cap]
        if lang == "zh":
            sp += spoken_examples(load_log_texts(args.log, args.eval_since[:10]), lang, rng) * 3
        held = set()
        if args.adimyth and lang == "hi":
            ad, held = adimyth_examples()
            print(f"hi: adimyth {len(ad)}（说完 {sum(y for _, y in ad)}）×{args.adimyth}", flush=True)
            sp += ad * args.adimyth
        for spec in args.teacher:
            tl, manifest, labels, weight = spec.split(",")
            if tl == lang:
                tx = teacher_examples(manifest, labels, lang, rng)
                print(f"{lang}: 教师标签 {len(tx)}（说完 {sum(y for _, y in tx)}）×{weight}", flush=True)
                sp += tx * int(weight)
        if args.iv and lang in IV_NAME:
            items = json.load(open(Path(args.corpus) / "iv_eval_items.json", encoding="utf-8"))
            iv = indicvoices_examples(args.corpus, lang, rng, set(items[IV_NAME[lang]]["eval_speakers"]) | held)
            print(f"{lang}: IndicVoices {len(iv)}（说完 {sum(y for _, y in iv)}）", flush=True)
            sp += iv
        print(f"{lang}: 维基 {len(xs)}，口语 {len(sp)}", flush=True)
        train += xs + sp
    rng.shuffle(train)
    print(f"训练样本 {len(train)}", flush=True)

    tok = AutoTokenizer.from_pretrained(args.base, truncation_side="left")
    model = AutoModelForSequenceClassification.from_pretrained(args.base, num_labels=2).cuda()
    opt = torch.optim.AdamW(model.parameters(), lr=8e-5 if "MiniLM" in args.base else 5e-5)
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

    erng = random.Random(7)
    for title, source in [("FLEURS", lambda l: fleurs_sentences(LANGS[l][1])), ("Tatoeba 留出", heldout.get)]:
        print(f"\n== {title}（整句 = 说完，随机截断 = 没说完）==")
        for lang in langs:
            sents = source(lang)
            if not sents:
                continue
            texts = [norm(s, lang) for s in sents]
            labels = [1] * len(texts)
            for s in sents:
                cut = truncate(s, lang, erng)
                if cut:
                    texts.append(cut)
                    labels.append(0)
            report(f"[{lang}]", score(model, tok, texts), labels, [0.3, 0.5])

    if "zh" in langs:
        rows = load_eval(args.tsv, args.eval_since)
        zs = score(model, tok, [norm(r[4], "zh") for r in rows])
        report("== 中文真实切点（12-13）==", zs, [r[2] for r in rows], [0.2, 0.3, 0.5])


if __name__ == "__main__":
    main()
