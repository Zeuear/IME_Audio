"""第二关离线模拟：Qwen3 转完一段后，文字模型判断没说完就扣住音频，与下一段拼起来重新识别。

用法：python stage2_merge.py <voice_ime.log> <eou模型目录> --since "2026-12-13 10:16" [--th 0.3]
对比逐段输出（现状）与合并后的输出。
"""
import argparse
import sys
from datetime import datetime
from pathlib import Path

import numpy as np
import soundfile as sf
import torch
from transformers import AutoModelForSequenceClassification, AutoTokenizer

sys.path.insert(0, str(Path(__file__).parent))
sys.path.insert(0, str(Path(__file__).parents[1] / "asr_bench"))
from eou_text_zh import strip_punct  # noqa: E402
from eval_smart_turn import load_pairs  # noqa: E402
from langs import create_recognizer  # noqa: E402

MODELS = Path(__file__).parents[2] / "app" / "Release" / "sherpa" / "models"
SILENCE_MS = 800       # VAD 判停所需静音，切点时间已包含
MAX_GAP_MS = 3000      # 停顿太久不合并
MAX_SEC = 30.0
JOIN_PAD = np.zeros(int(0.3 * 16000), dtype=np.float32)


def ts(s):
    return datetime.strptime(s, "%Y-%m-%d %H:%M:%S.%f").timestamp()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("eou")
    ap.add_argument("--since", required=True)
    ap.add_argument("--th", type=float, default=0.3)
    args = ap.parse_args()

    rec, _ = create_recognizer("qwen3-asr", MODELS)
    tok = AutoTokenizer.from_pretrained(args.eou, truncation_side="left")
    eou = AutoModelForSequenceClassification.from_pretrained(args.eou).eval()

    def asr(audio):
        s = rec.create_stream()
        s.accept_waveform(16000, audio)
        rec.decode_stream(s)
        return s.result.text.strip()

    def complete(text):
        with torch.no_grad():
            enc = tok(strip_punct(text), truncation=True, max_length=64, return_tensors="pt")
            return torch.softmax(eou(**enc).logits, -1)[0, 1].item()

    segs = []
    for t, uid, wav, _ in load_pairs(args.log, args.since):
        audio, _ = sf.read(wav, dtype="float32")
        segs.append((int(uid), ts(t), audio))

    held, held_ids = None, []
    out_merged, n_merge, base = [], 0, {}
    for i, (uid, t, audio) in enumerate(segs):
        alone = asr(audio)
        base[uid] = alone
        if held is not None:
            audio = np.concatenate([held, JOIN_PAD, audio])
        text = asr(audio) if held is not None else alone
        ids = held_ids + [uid]
        p = complete(text)

        nxt = segs[i + 1] if i + 1 < len(segs) else None
        gap_ms = (nxt[1] - len(nxt[2]) / 16000 - t) * 1000 + SILENCE_MS if nxt else 1e9
        can_hold = nxt and gap_ms <= MAX_GAP_MS and (len(audio) + len(nxt[2])) / 16000 <= MAX_SEC
        if p < args.th and can_hold:
            held, held_ids = audio, ids
            print(f"#{uid:<4} 扣住 p={p:.2f}  {text[-30:]}")
            continue
        if p < args.th:
            total = (len(audio) + len(nxt[2])) / 16000 if nxt else 0
            print(f"#{uid:<4} 没说完但不合并 p={p:.2f} 停顿 {gap_ms / 1000:.1f}s 合计 {total:.1f}s  {text[-20:]}")
        if len(ids) > 1:
            n_merge += 1
            for k in ids:
                print(f"  原 #{k:<4}{base[k]}")
            print(f"  ==> 合并 {text}\n")
        out_merged.append((ids, text))
        held, held_ids = None, []

    print(f"\n共 {len(segs)} 段，合并 {n_merge} 次，输出 {len(out_merged)} 段")


if __name__ == "__main__":
    main()
