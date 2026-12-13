# @brief 流水线评测（真实音频版）：FLEURS 真人朗读 → 软件同款 VAD 分段 + 合并 → 真实 ASR → 各翻译策略。
#
# eval_pipeline.py 的输入是模拟的（去标点 + 随机切段）；这里换成真实链路，得到真实的 ASR 错字、真实停顿间隔、
# 真实"无标点"情况（中文 zipformer-ctc 无标点；英文 parakeet 自带标点），并据此标定"句末停顿阈值"。
#
# 构造：FLEURS 每条是一句朗读。每 K 条拼成一个"文件"（句间插入随机静音，模拟说话人停顿），参考译文是这 K 句在 FLORES
# 中对应的目标语言原文拼接。ASR 与 VAD 参数与 FileTranscriptionPipeline::segmentByVad 一致
# （silero 阈值 0.5、min_silence 0.5s、min_speech 0.25s、max 30s、间隔 <1s 且 ≤10s 合并、两侧补 0.3s）。
#
# 用法（在 tools/mt_bench 下）：
#   ../asr_bench/.venv/Scripts/python.exe eval_real.py --lang Chinese --asr zipformer-ctc-zh --model <ollama> --tag idx9B --tgt en
#   --lang English --asr parakeet-tdt-v3 --tgt zh-Hans --builtin-punct   （parakeet 自带标点，软件不再补标点）
import argparse
import difflib
import json
import random
import statistics
import sys
import unicodedata
from pathlib import Path

import numpy as np
import soundfile as sf

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent / "asr_bench"))
import eval_pipeline as ep                       # noqa: E402
from bench import locate_model                   # noqa: E402
from langs import LANGS, create_recognizer       # noqa: E402

FLEURS = HERE.parent / "asr_bench" / "data" / "fleurs"
VAD_MODEL = HERE.parent.parent / "app" / "Release" / "sherpa" / "vad" / "silero_vad.onnx"
SR = 16000
FLORES_OF = {"Chinese": "zh-Hans", "English": "en"}


def norm_key(t: str) -> str:
    t = unicodedata.normalize("NFKC", t).lower()
    return "".join(ch for ch in t if ch.isalnum())


def match_flores(refs: list[str], flores: list[str]) -> list[int | None]:
    keys = [norm_key(x) for x in flores]
    out = []
    for r in refs:
        k = norm_key(r)
        best, bi = 0.0, None
        for i, fk in enumerate(keys):
            if abs(len(fk) - len(k)) > 0.3 * len(k):
                continue
            ratio = difflib.SequenceMatcher(None, k, fk, autojunk=False).quick_ratio()
            if ratio > best:
                best, bi = ratio, i
        if bi is not None and difflib.SequenceMatcher(None, k, keys[bi], autojunk=False).ratio() > 0.85:
            out.append(bi)
        else:
            out.append(None)
    return out


def app_normalize(x: np.ndarray) -> np.ndarray:
    """与 AudioNormalizer::normalizePcm16 一致：按整段峰值放大到 0.7，最大 20 倍，只放大不衰减，底噪段不动。
    软件对每个送识别的段做这一步（TranscriptionService.cpp），不做的话偏小的 FLEURS 录音会被识别成空。"""
    pcm = np.clip(np.round(x * 32768.0), -32768, 32767).astype(np.int32)
    if pcm.size == 0:
        return x
    peak = int(np.abs(pcm).max())
    rms = float(np.sqrt(np.mean(pcm.astype(np.float64) ** 2)))
    if peak == 0 or rms < 50.0:
        return x
    gain = min(0.7 * 32768.0 / peak, 20.0)
    if gain < 1.05:
        return x
    return (np.clip(np.round(pcm * gain), -32768, 32767) / 32768.0).astype(np.float32)


def trim_silence(x: np.ndarray) -> np.ndarray:
    """去掉朗读录音首尾的静音（相对峰值 3% 以下），用于模拟连续说话。"""
    e = np.abs(x) > 0.03 * np.abs(x).max()
    if not e.any():
        return x
    return x[np.argmax(e): len(x) - np.argmax(e[::-1])]


def vad_segments(audio: np.ndarray) -> list[tuple[float, float]]:
    """与 FileTranscriptionPipeline::segmentByVad 同参数，返回 (start_s, end_s)（含合并与补边）。"""
    import sherpa_onnx as so
    cfg = so.VadModelConfig()
    cfg.silero_vad.model = str(VAD_MODEL)
    cfg.silero_vad.threshold = 0.5
    cfg.silero_vad.min_silence_duration = 0.5
    cfg.silero_vad.min_speech_duration = 0.25
    cfg.silero_vad.max_speech_duration = 30.0
    cfg.sample_rate = SR
    vad = so.VoiceActivityDetector(cfg, 60.0)
    spans = []

    def drain():
        while not vad.empty():
            s = vad.front
            spans.append((s.start, s.start + len(s.samples)))
            vad.pop()

    step = 512 * 8
    for p in range(0, len(audio), step):
        vad.accept_waveform(audio[p:p + step])
        drain()
    vad.flush()
    drain()
    merged = []
    for s in spans:
        if merged and s[0] - merged[-1][1] < SR and s[1] - merged[-1][0] <= 10 * SR:
            merged[-1] = (merged[-1][0], s[1])
        else:
            merged.append(s)
    pad = int(0.3 * SR)
    out = []
    for i, (a, b) in enumerate(merged):
        lo = merged[i - 1][1] if i else 0
        hi = merged[i + 1][0] if i + 1 < len(merged) else len(audio)
        out.append((max(lo, a - pad), min(hi, b + pad), a, b))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lang", required=True, choices=list(FLORES_OF))
    ap.add_argument("--asr", required=True)
    ap.add_argument("--model", required=True)
    ap.add_argument("--tag", required=True)
    ap.add_argument("--tgt", required=True)
    ap.add_argument("--k", type=int, default=3)
    ap.add_argument("--asr-sec", type=float, default=1.0)
    ap.add_argument("--builtin-punct", action="store_true", help="ASR 自带标点：软件不再补标点")
    ap.add_argument("--pause-th", type=float, nargs="+", default=[1.0], help="间隔 ≥ 阈值（秒）才算句末停顿，可多个以标定")
    ap.add_argument("--seed", type=int, default=7)
    ap.add_argument("--gap-lo", type=float, default=0.4, help="拼接句间静音下限（秒）；调小（如 0.05~0.4）模拟连续说话")
    ap.add_argument("--gap-hi", type=float, default=1.8)
    ap.add_argument("--trim", action="store_true", help="拼接前去掉每条朗读的首尾静音（连续说话场景）")
    ap.add_argument("--norm-before-vad", action="store_true", help="整文件先按 app 同款规则归一化再送 VAD（现状是 VAD 看原始音量）")
    ap.add_argument("--suffix", default="")
    ap.add_argument("--max-files", type=int, default=40)
    a = ap.parse_args()

    src = FLORES_OF[a.lang]
    cjk = src in ep.CJK
    S, T = ep.load(src), ep.load(a.tgt)
    code = LANGS[a.lang].fleurs
    rows = [l.rstrip("\r\n").split("\t", 1) for l in (FLEURS / code / "refs.tsv").open(encoding="utf-8")]
    idx = match_flores([r[1] for r in rows], S)
    clips = sorted([(i, r[0]) for r, i in zip(rows, idx) if i is not None])
    print(f"matched {len(clips)}/{len(rows)} clips to FLORES", flush=True)
    rng = random.Random(a.seed)
    nfiles = min(a.max_files, len(clips) // a.k)

    root, _ = locate_model(a.asr)
    rec, _ = create_recognizer(a.asr, root, a.lang)
    tr = ep.Translator(a.model, a.tgt, HERE / "results" / f"pipeline_cache_{a.tag}.json")
    punct = ep.Punctuator()
    ident = (lambda t: t) if a.builtin_punct else punct

    files, refs = [], []
    for f in range(nfiles):
        group = clips[f * a.k:(f + 1) * a.k]
        parts, bounds, t = [], [], 0
        for gi, (_, name) in enumerate(group):
            x, sr = sf.read(FLEURS / code / name, dtype="float32")
            assert sr == SR
            x = x.mean(axis=1) if x.ndim > 1 else x
            if a.trim:
                x = trim_silence(x)
            if gi:
                parts.append(np.zeros(int(rng.uniform(a.gap_lo, a.gap_hi) * SR), dtype=np.float32))
                t += len(parts[-1])
            parts.append(x)
            bounds.append((t, t + len(x)))
            t += len(x)
        audio = np.concatenate(parts)
        if a.norm_before_vad:
            audio = app_normalize(audio)
        segs = vad_segments(audio)
        cues = []
        for j, (lo, hi, a0, b0) in enumerate(segs):
            s = rec.create_stream()
            s.accept_waveform(SR, app_normalize(audio[lo:hi]))
            rec.decode_stream(s)
            text = s.result.text.strip()
            if not text:
                continue
            nxt = segs[j + 1][2] if j + 1 < len(segs) else None
            cues.append({"text": text, "gap": (nxt - b0) / SR if nxt else 99.0, "start": a0, "end": b0})
        # 句界真值：下一个 cue 开始在另一个 clip 里（或没有下一个 cue）= 该 cue 结束于句末
        def clip_of(t):
            for ci, (lo_, hi_) in enumerate(bounds):
                if t < hi_:
                    return ci
            return len(bounds) - 1
        for ci, c in enumerate(cues):
            c["true_end"] = ci + 1 == len(cues) or clip_of(cues[ci + 1]["start"]) != clip_of(c["end"] - 1)
        files.append({"cues": cues, "sents": [S[i] for i, _ in group], "clip_names": [n for _, n in group]})
        refs.append(("" if a.tgt in ep.CJK else " ").join(T[i] for i, _ in group))
    # 参考句界检测效果：真句末 cue 的间隔分布，用来说明阈值
    gaps_true = [c["gap"] for f in files for c in f["cues"] if c["true_end"] and c["gap"] < 90]
    gaps_false = [c["gap"] for f in files for c in f["cues"] if not c["true_end"] and c["gap"] < 90]
    print(f"cues/file {statistics.mean(len(f['cues']) for f in files):.1f}; gap true-end median "
          f"{statistics.median(gaps_true):.2f}s (n={len(gaps_true)}), mid-sentence median "
          f"{statistics.median(gaps_false) if gaps_false else float('nan'):.2f}s (n={len(gaps_false)})", flush=True)

    joiner = "" if a.tgt in ep.CJK else " "
    cap = 80 if cjk else 40
    report = {"lang": a.lang, "asr": a.asr, "tgt": a.tgt, "model": a.model, "files": nfiles,
              "cues_per_file": round(statistics.mean(len(f["cues"]) for f in files), 1),
              "gap_true_end_median": round(statistics.median(gaps_true), 2),
              "gap_mid_median": round(statistics.median(gaps_false), 2) if gaps_false else None, "rows": {}}

    def evaluate(name, runner):
        runs = [runner(f) for f in files]
        final = [joiner.join(r["final_text"]) for r in runs]
        first = [joiner.join(x for x in r["first_text"] if x) for r in runs]
        bleu, chrf = ep.score(final, refs, a.tgt)
        _, fchrf = ep.score(first, refs, a.tgt)
        fl = [x for r in runs for x in r["first_lat"]]
        dl = [x for r in runs for x in r["final_lat"]]
        row = {"bleu": bleu, "chrf": chrf, "first_chrf": fchrf,
               "calls": round(statistics.mean(r["calls"] for r in runs), 1),
               "busy": round(statistics.mean(r["busy"] for r in runs), 1),
               "first_p50": ep.pct(fl, .5), "first_p95": ep.pct(fl, .95),
               "final_p50": ep.pct(dl, .5), "final_p95": ep.pct(dl, .95)}
        report["rows"][name] = row
        print(name, row, flush=True)

    # 句末停顿标志：间隔 ≥ 阈值 才算（流水线里真实可得的信号）
    def with_pause(th):
        def prep(f):
            cues = [dict(c, pause=(c["gap"] >= th)) for c in f["cues"]]
            return cues
        return prep

    evaluate("B0 现状(段独立)", lambda f: ep.run_baseline(f["cues"], tr, a.asr_sec))
    for th in a.pause_th:
        prep = with_pause(th)
        evaluate(f"S1 整句 pause≥{th}s", lambda f: ep.run_sentence(prep(f), tr, ident, cjk, a.asr_sec, cap, None))
        evaluate(f"S2 草稿+定稿 pause≥{th}s", lambda f: ep.run_sentence(prep(f), tr, ident, cjk, a.asr_sec, cap, "idle"))
    # 真句界（把"真句末"当停顿）：标出句界检测的上限
    evaluate("S1' 真句界", lambda f: ep.run_sentence([dict(c, pause=c["true_end"]) for c in f["cues"]],
                                                     tr, ident, cjk, a.asr_sec, cap, None))
    evaluate("O 上限(FLORES 原文)", lambda f: ep.run_oracle(f["sents"], tr))
    tr.save()
    out = HERE / "results" / f"real_{a.tag}_{a.lang}_{a.tgt}_asr{a.asr_sec}{a.suffix}.json"
    out.write_text(json.dumps(report, ensure_ascii=False, indent=1), encoding="utf-8")


if __name__ == "__main__":
    main()
