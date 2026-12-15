"""第二关在 FLEURS 上的模拟：每句在句中最长的停顿处切成两段，连续送入。

比较三种输出的错误率（en/hi/ne 按词，zh 按字）：逐段识别 / 第二关合并后识别 / 整句识别（上限）。
另统计判断模型对「切在句中的前半段」的识别率和对完整段的误判率。
用法：python stage2_sim_fleurs.py <zh|en|hi|ne> <eou模型目录> [--n 120] [--th 0.3]
"""
import argparse
import sys
from pathlib import Path

import numpy as np
import soundfile as sf
import torch
from huggingface_hub import hf_hub_download
from transformers import AutoModelForSequenceClassification, AutoTokenizer

sys.path.insert(0, str(Path(__file__).parent))
sys.path.insert(0, str(Path(__file__).parents[1] / "asr_bench"))
from eou_text_multi import norm  # noqa: E402
from langs import create_recognizer  # noqa: E402

ROOT = Path(__file__).parents[2]
MODELS = ROOT / "app" / "Release" / "sherpa" / "models"
FLEURS = ROOT / "tools" / "asr_bench" / "data" / "fleurs"
CODES = {"zh": "cmn_hans_cn", "en": "en_us", "hi": "hi_in", "ne": "ne_np"}
MAX_SEC = 30.0
PAD = np.zeros(int(0.3 * 16000), dtype=np.float32)


def recognizer(lang):
    import sherpa_onnx as so
    if lang in ("zh", "en"):
        return create_recognizer("qwen3-asr", MODELS)[0]
    if lang == "ne":
        return create_recognizer("indic-multi-ne", MODELS)[0]
    repo = "parismitaglobalsolutions/indicconformer-sherpa-onnx"
    return so.OfflineRecognizer.from_nemo_ctc(model=hf_hub_download(repo, "hi/model.int8.onnx"),
                                              tokens=hf_hub_download(repo, "tokens.txt"), num_threads=4)


def split_point(audio):
    """句中 20%~80% 范围内最长的低能量段中点；没有 ≥160ms 的停顿返回 None"""
    hop = 320
    rms = np.sqrt(np.mean(audio[:len(audio) // hop * hop].reshape(-1, hop) ** 2, axis=1))
    low = rms < 0.12 * np.percentile(rms, 90)
    n = len(low)
    best, run, start = (0, 0), 0, 0
    for i in range(int(n * 0.2), int(n * 0.8)):
        if low[i]:
            if run == 0:
                start = i
            run += 1
            if run > best[0]:
                best = (run, start)
        else:
            run = 0
    if best[0] < 8:
        return None
    return (best[1] + best[0] // 2) * hop


def errors(hyp, ref, by_char):
    h, r = (list(hyp.replace(" ", "")), list(ref.replace(" ", ""))) if by_char else (hyp.split(), ref.split())
    d = list(range(len(h) + 1))
    for i, rc in enumerate(r, 1):
        prev, d[0] = d[0], i
        for j, hc in enumerate(h, 1):
            prev, d[j] = d[j], min(d[j] + 1, d[j - 1] + 1, prev + (rc != hc))
    return d[-1], len(r)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("lang", choices=CODES)
    ap.add_argument("eou")
    ap.add_argument("--n", type=int, default=120)
    ap.add_argument("--th", type=float, default=0.3)
    args = ap.parse_args()
    lang, by_char = args.lang, args.lang == "zh"

    rec = recognizer(lang)
    tok = AutoTokenizer.from_pretrained(args.eou, truncation_side="left")
    eou = AutoModelForSequenceClassification.from_pretrained(args.eou).eval()

    def asr(audio):
        s = rec.create_stream()
        s.accept_waveform(16000, audio)
        rec.decode_stream(s)
        return s.result.text.strip()

    def prob(text):
        with torch.no_grad():
            enc = tok(norm(text, lang), truncation=True, max_length=64, return_tensors="pt")
            return torch.softmax(eou(**enc).logits, -1)[0, 1].item()

    d = FLEURS / CODES[lang]
    refs = [l.rstrip("\n").split("\t", 1) for l in open(d / "refs.tsv", encoding="utf-8")][:args.n]
    segs, whole, ref_text = [], [], []   # segs: (audio, 是否切在句中)
    for wav, ref in refs:
        audio, sr = sf.read(d / wav, dtype="float32")
        assert sr == 16000
        ref_text.append(norm(ref, lang))
        whole.append(asr(audio))
        cut = split_point(audio)
        if cut:
            segs += [(audio[:cut], True), (audio[cut:], False)]
        else:
            segs.append((audio, False))

    alone = [asr(a) for a, _ in segs]
    merged, held, held_text = [], None, ""
    hit = miss = false_hold = n_inc = n_com = 0
    for i, ((audio, inc), text) in enumerate(zip(segs, alone)):
        if held is not None:
            audio = np.concatenate([held, PAD, audio])
            text = asr(audio)
        p = prob(alone[i]) if held is None else prob(text)
        if held is None:
            n_inc += inc
            n_com += not inc
        nxt_ok = i + 1 < len(segs) and (len(audio) + len(segs[i + 1][0])) / 16000 <= MAX_SEC
        if p < args.th and nxt_ok:
            if held is None:
                hit += inc
                false_hold += not inc
            held = audio
            continue
        if held is None:
            miss += inc
        merged.append(text)
        held = None

    ref = " ".join(ref_text)
    for name, out in [("逐段识别（现状）", alone), ("第二关合并后", merged), ("整句识别（上限）", whole)]:
        e, n = errors(norm(" ".join(out), lang), ref, by_char)
        print(f"[{lang}] {name:<10} {'CER' if by_char else 'WER'} {100 * e / n:.1f}%")
    print(f"[{lang}] {len(refs)} 句切出 {n_inc} 处句中断点；认出 {hit}/{n_inc}，完整段误扣 {false_hold}/{n_com}")


if __name__ == "__main__":
    main()
