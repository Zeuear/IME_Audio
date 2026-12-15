"""统一评测「说完没有」分类器：真实切点（中文听写 12-13、IndicVoices 印地/尼泊尔）+ FLEURS 合成。

用法：python eval_eou.py <模型目录> <st.tsv> <语料目录> --eval-since "2026-12-13 10:16" [--langs zh,en,hi,ne]
语料目录里要有 iv_eval_items.json（切点样本）和 iv_labels.json（人工标注，1 说完 / 0 没说完 / x 不计）。
"""
import argparse
import json
import random
import sys
from pathlib import Path

from transformers import AutoModelForSequenceClassification, AutoTokenizer

sys.path.insert(0, str(Path(__file__).parent))
from eou_text_multi import LANGS, fleurs_sentences, norm, score, truncate  # noqa: E402
from eou_text_zh import load_eval, report  # noqa: E402

IV = {"hi": "hindi", "ne": "nepali"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("model")
    ap.add_argument("tsv")
    ap.add_argument("corpus")
    ap.add_argument("--eval-since", required=True)
    ap.add_argument("--langs", default="zh,en,hi,ne")
    ap.add_argument("--fleurs", action="store_true")
    args = ap.parse_args()
    langs = args.langs.split(",")
    tok = AutoTokenizer.from_pretrained(args.model, truncation_side="left")
    model = AutoModelForSequenceClassification.from_pretrained(args.model).eval()
    ths = [0.2, 0.3, 0.5]

    if "zh" in langs:
        rows = load_eval(args.tsv, args.eval_since)
        report("[zh] 真实听写切点", score(model, tok, [norm(r[4], "zh") for r in rows]), [r[2] for r in rows], ths)

    items = json.load(open(Path(args.corpus) / "iv_eval_items.json", encoding="utf-8"))
    labels = json.load(open(Path(args.corpus) / "iv_labels.json", encoding="utf-8"))
    for lang, name in IV.items():
        if lang not in langs:
            continue
        lab = "".join(labels[name])
        pairs = [(norm(text, lang), int(y)) for (_, text, _), y in zip(items[name]["items"], lab) if y != "x"]
        report(f"[{lang}] IndicVoices 真实切点", score(model, tok, [t for t, _ in pairs]), [y for _, y in pairs], ths)

    if "en" in langs:
        ami = json.load(open(Path(args.corpus) / "ami_eval_items.json", encoding="utf-8"))
        lab = "".join(labels["english"])
        pairs = [(norm(a, "en"), int(y)) for (a, _, _), y in zip(ami, lab) if y != "x"]
        report("[en] AMI 会议真实切点", score(model, tok, [t for t, _ in pairs]), [y for _, y in pairs], ths)

    if args.fleurs:
        rng = random.Random(7)
        for lang in langs:
            sents = fleurs_sentences(LANGS[lang][1])
            texts, ys = [norm(s, lang) for s in sents], [1] * len(sents)
            for s in sents:
                cut = truncate(s, lang, rng)
                if cut:
                    texts.append(cut)
                    ys.append(0)
            report(f"[{lang}] FLEURS 合成", score(model, tok, texts), ys, [0.3, 0.5])


if __name__ == "__main__":
    main()
