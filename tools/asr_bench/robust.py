"""候选模型稳定性：clean / 用户真实底噪 SNR20 / SNR10（语音压到 -38 dBFS，走软件同款峰值归一化）。
统计错误率、空输出、跳语言（输出文字不属于目标语言的书写系统）。
用法：python robust.py <fleurs目录> <软件语言名> <N> <model[@sense_voice语言]> ...
例：python robust.py ko_kr Korean 60 sense-voice-2024@auto sense-voice-2024@ko cohere-transcribe"""
import json, re, sys, time, unicodedata
from pathlib import Path
import numpy as np, soundfile as sf

BENCH = Path(__file__).resolve().parent
sys.path.insert(0, str(BENCH))
import bench, langs  # noqa: E402

# 与 bench.py 分开缓存：它跑完一个模型会删缓存，两者同时跑时共用目录会在读的时候被删
bench.CACHE = BENCH / "model_cache_robust"

CODE, LANG, N, MODELS = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4:]
FL = BENCH / "data/fleurs" / CODE
CER = langs.LANGS[LANG].metric == "cer"

# 用户 2026-12-01 外放录音里最安静的 30 ms 帧拼成的真实底噪（一次性提取，data/ 不入库）
noise, _ = sf.read(BENCH / "data/noise/user_floor_20261201.wav", dtype="float32")

refs = dict(l.rstrip("\n").split("\t", 1) for l in open(FL / "refs.tsv", encoding="utf-8") if "\t" in l)
names = sorted(refs)[:N]

def p90(x):
    f = x[: len(x) // 480 * 480].reshape(-1, 480); return np.percentile(np.sqrt((f ** 2).mean(1)), 90) + 1e-9
def degrade(x, snr, rng):
    x = x / p90(x) * 10 ** (-38 / 20)
    if snr is not None:
        st = rng.integers(0, len(noise) - len(x)); n = noise[st: st + len(x)]
        x = x + n / (np.sqrt((n ** 2).mean()) + 1e-12) * p90(x) / 10 ** (snr / 20)
    x = np.round(np.clip(x, -1, 1) * 32767) / 32768
    p = np.abs(x).max(); g = min(0.7 / p, 20.0) if p > 0 else 1.0
    return (x * g if g >= 1.05 else x).astype(np.float32)
def nrm(t):
    t = unicodedata.normalize("NFKC", t).lower()
    t = "".join(" " if unicodedata.category(c)[0] in "PS" else c for c in t)
    t = re.sub(r"\s+", " ", t).strip()
    return list(t.replace(" ", "")) if CER else t.split()
def ed(a, b):
    prev = list(range(len(b) + 1))
    for i, r in enumerate(a, 1):
        cur = [i] + [0] * len(b)
        for j, h in enumerate(b, 1): cur[j] = min(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (r != h))
        prev = cur
    return prev[-1]

def script_ok(c):
    n = unicodedata.name(c, "")
    if LANG == "Korean": return "HANGUL" in n
    if LANG == "Japanese": return any(k in n for k in ("HIRAGANA", "KATAKANA", "CJK"))
    return "LATIN" in n
def jumped(t):
    letters = [c for c in t if c.isalpha()]
    if not letters: return False
    if sum(not script_ok(c) for c in letters) / len(letters) > 0.3: return True
    # 日语：整句只有汉字、没有假名，多半是被识别成了中文
    if LANG == "Japanese" and len(letters) >= 6:
        return not any(("HIRAGANA" in unicodedata.name(c, "") or "KATAKANA" in unicodedata.name(c, "")) for c in letters)
    return False

def make(spec):
    key, _, sv_lang = spec.partition("@")
    root, _ = bench.locate_model(key)
    if sv_lang:
        import sherpa_onnx as so
        m = langs.MODELS[key]; d = Path(root) / m.dir
        rec = so.OfflineRecognizer.from_sense_voice(model=str(d / m.files["model"]), tokens=str(d / m.files["tokens"]),
                                                     language=sv_lang, use_itn=True, num_threads=m.threads)
        return rec, False
    return langs.create_recognizer(key, root, LANG)

conds = [("clean", None, False), ("SNR20", 20, True), ("SNR10", 10, True)]
audio = {}
for cname, snr, deg in conds:
    rng = np.random.default_rng(0); audio[cname] = []
    for nm in names:
        x, sr = sf.read(FL / nm, dtype="float32")
        if x.ndim > 1: x = x.mean(1)
        audio[cname].append(degrade(x, snr, rng) if deg else x)

out_path = BENCH / "results/raw" / f"robust_{LANG}.jsonl"
for spec in MODELS:
    rec, online = make(spec)
    for cname, _, _ in conds:
        E = W = empty = jump = 0; dur = 0; t0 = time.time(); rows = []
        for nm, x in zip(names, audio[cname]):
            h = bench._decode(rec, online, 16000, x).strip()
            r = nrm(refs[nm]); E += ed(r, nrm(h)); W += len(r); empty += not h; jump += jumped(h); dur += len(x) / 16000
            rows.append({"model": spec, "cond": cname, "name": nm, "hyp": h})
        print(f"{spec:24s} {cname:6s} {'CER' if CER else 'WER'} {E / W * 100:5.1f}%  空 {empty}/{len(names)}  "
              f"跳语言 {jump}  RTF {(time.time() - t0) / dur:.3f}", flush=True)
        with open(out_path, "a", encoding="utf-8") as f:
            for row in rows: f.write(json.dumps(row, ensure_ascii=False) + "\n")
    del rec
