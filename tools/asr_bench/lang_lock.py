"""SenseVoice 自动语言 vs 锁定语言：排除含数字句子后的整句对比 + 短片段（最容易判错语种）对比。
用法：python lang_lock.py <fleurs目录> <软件语言名> <sense_voice语言码>"""
import re, sys, unicodedata
from pathlib import Path
import numpy as np, soundfile as sf

BENCH = Path(__file__).resolve().parent
sys.path.insert(0, str(BENCH))
import bench, langs  # noqa: E402
import sherpa_onnx as so

CODE, LANG, SV = sys.argv[1:4]
FL = BENCH / "data/fleurs" / CODE
noise, _ = sf.read(BENCH / "data/noise/user_floor_20261201.wav", dtype="float32")
refs = dict(l.rstrip("\n").split("\t", 1) for l in open(FL / "refs.tsv", encoding="utf-8") if "\t" in l)
names = sorted(refs)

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
def chars(t):
    t = unicodedata.normalize("NFKC", t).lower()
    return [c for c in t if unicodedata.category(c)[0] not in "PSZ"]
def ed(a, b):
    prev = list(range(len(b) + 1))
    for i, r in enumerate(a, 1):
        cur = [i] + [0] * len(b)
        for j, h in enumerate(b, 1): cur[j] = min(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (r != h))
        prev = cur
    return prev[-1]
def wrong_lang(t):
    letters = [c for c in t if c.isalpha()]
    if not letters: return False
    nm = [unicodedata.name(c, "") for c in letters]
    if LANG == "Korean": return sum("HANGUL" not in n for n in nm) / len(nm) > 0.3
    if LANG == "Japanese":
        kana = any(("HIRAGANA" in n or "KATAKANA" in n) for n in nm)
        other = sum(not any(k in n for k in ("HIRAGANA", "KATAKANA", "CJK")) for n in nm) / len(nm) > 0.3
        return other or (len(letters) >= 4 and not kana)  # 只有汉字没有假名：多半被识别成中文
    if LANG in ("Chinese", "Cantonese"):
        # 出现假名/谚文，或拉丁字母占多数（被识别成英语）；普通话与粤语靠字形分不出，不计
        return any(("HIRAGANA" in n or "KATAKANA" in n or "HANGUL" in n) for n in nm) or \
            sum("LATIN" in n for n in nm) / len(nm) > 0.5
    return sum("LATIN" not in n for n in nm) / len(nm) > 0.3

m = langs.MODELS["sense-voice-2024"]
root, _ = bench.locate_model("sense-voice-2024")
d = Path(root) / m.dir
recs = {lang: so.OfflineRecognizer.from_sense_voice(model=str(d / m.files["model"]), tokens=str(d / m.files["tokens"]),
                                                     language=lang, use_itn=True, num_threads=4) for lang in ("auto", SV)}
def run(rec, x):
    s = rec.create_stream(); s.accept_waveform(16000, x); rec.decode_stream(s); return s.result.text.strip()

# 1) 整句，排除参考文本含数字的句子（数字读法/写法差异与语种判断无关，会淹没结果）
plain = [n for n in names if not re.search(r"\d", refs[n])]
print(f"== 整句（排除含数字句）{len(plain)} 句")
for cname, snr in (("clean", None), ("SNR20", 20), ("SNR10", 10)):
    rng = np.random.default_rng(0)
    xs = [degrade(sf.read(FL / n, dtype="float32")[0], snr, rng) if snr else sf.read(FL / n, dtype="float32")[0] for n in plain]
    line = []
    for lang, rec in recs.items():
        E = W = bad = 0
        for n, x in zip(plain, xs):
            h = run(rec, x); r = chars(refs[n]); E += ed(r, chars(h)); W += len(r); bad += wrong_lang(h)
        line.append(f"{lang}: CER {E / W * 100:5.1f}% 跳语言 {bad}")
    print(f"  {cname:6s} " + " | ".join(line), flush=True)

# 2) 短片段：每句从语音开始处截 1.0 / 1.5 / 2.5 秒，模拟一两个词的短句；没有参考文本，只统计语种判错和空输出
print(f"== 短片段（{len(names)} 句各截一段）")
for sec in (1.0, 1.5, 2.5):
    for cname, snr in (("clean", None), ("SNR10", 10)):
        rng = np.random.default_rng(1)
        line = []
        clips = []
        for n in names:
            x, _ = sf.read(FL / n, dtype="float32")
            f = x[: len(x) // 480 * 480].reshape(-1, 480); e = np.sqrt((f ** 2).mean(1))
            st = int(np.argmax(e > e.max() * 0.1)) * 480
            clips.append(x[st: st + int(sec * 16000)])
        clips = [degrade(c, snr, rng) if snr else c for c in clips]
        for lang, rec in recs.items():
            hs = [run(rec, c) for c in clips]
            line.append(f"{lang}: 跳语言 {sum(map(wrong_lang, hs)):3d} 空 {sum(not h for h in hs):3d}")
        print(f"  {sec:.1f}s {cname:6s} " + " | ".join(line), flush=True)
