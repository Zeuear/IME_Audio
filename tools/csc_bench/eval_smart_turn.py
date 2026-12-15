"""用 Smart Turn v3 给听写切出来的每段音频打「说完了」概率。

日志里的 dumped / raw 行按 id 配对，输出 TSV：时间、id、时长、概率、识别文字。
用法：python eval_smart_turn.py <voice_ime.log> <out.tsv> [--since 2026-12-12]
"""
import argparse
import re
import time

import numpy as np
import onnxruntime as ort
import soundfile as sf
from huggingface_hub import hf_hub_download
from transformers import WhisperFeatureExtractor

DUMP = re.compile(r"^(\S+ \S+) \| DEBUG \| Utterance #(\d+) dumped: (\S+\.wav)")
RAW = re.compile(r'^(\S+ \S+) \| DEBUG \| Utterance #(\d+) raw="(.*)" final=')


def load_pairs(log, since):
    pending, rows = {}, []
    with open(log, encoding="utf-8", errors="replace") as f:
        for line in f:
            if m := DUMP.match(line):
                pending[m[2]] = (m[1], m[3])
            elif (m := RAW.match(line)) and m[2] in pending:
                ts, wav = pending.pop(m[2])
                if ts >= since:
                    rows.append((ts, m[2], wav, m[3]))
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("out")
    ap.add_argument("--since", default="")
    ap.add_argument("--model", default="smart-turn-v3.2-cpu.onnx")
    args = ap.parse_args()

    so = ort.SessionOptions()
    so.inter_op_num_threads = 1
    sess = ort.InferenceSession(hf_hub_download("pipecat-ai/smart-turn-v3", args.model), sess_options=so)
    fe = WhisperFeatureExtractor(chunk_length=8)

    rows = load_pairs(args.log, args.since)
    cost = []
    with open(args.out, "w", encoding="utf-8") as out:
        out.write("time\tid\tsec\tprob\ttext\n")
        for ts, uid, wav, text in rows:
            try:
                audio, sr = sf.read(wav, dtype="float32")
            except Exception:
                continue
            sec = len(audio) / sr
            audio = audio[-8 * sr:]
            t0 = time.perf_counter()
            feats = fe(audio, sampling_rate=16000, return_tensors="np", padding="max_length",
                       max_length=8 * 16000, truncation=True, do_normalize=True).input_features.astype(np.float32)
            prob = float(sess.run(None, {"input_features": feats})[0].ravel()[0])
            cost.append(time.perf_counter() - t0)
            out.write(f"{ts}\t{uid}\t{sec:.2f}\t{prob:.3f}\t{text}\n")
    print(f"{len(cost)} utterances, avg {1000 * np.mean(cost):.1f} ms")


if __name__ == "__main__":
    main()
