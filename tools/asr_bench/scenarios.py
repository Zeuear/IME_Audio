# @brief 场景基准的公共工具：语料加载、加噪/截短、语种书写系统判定、分层自助法置信区间。
#
# 只依赖 numpy / soundfile / scipy，不加载任何模型；scenario_bench.py 在此之上编排。
import csv
import re
import unicodedata
import zlib
from dataclasses import dataclass
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy.signal import resample_poly

HERE = Path(__file__).parent
DATA = HERE / "data" / "fleurs"      # 所有语料同一布局：<目录>/{*.wav, refs.tsv}，16 kHz 单声道
NOISE_DIR = HERE / "data" / "noise"  # user_floor_*.wav 为用户真实底噪；其余为 ESC-50 片段
SR = 16000

# 听写多为短句，所以按时长把"自然短句"单独成场景；FLEURS 平均 10 秒，本身几乎没有短句，
# 短句主要来自 Common Voice
SHORT_MAX_S = 3.5
SHORT_MIN_S = 0.8


def has_digit(text: str) -> bool:
    # 参考文本写阿拉伯数字而模型输出读法，无法可靠互转；与 bench.score 一致整句排除
    return any(unicodedata.category(c) == "Nd" for c in text)


@dataclass
class Utt:
    id: str
    path: Path
    ref: str
    dur: float


def load_corpus(dirname: str) -> list[Utt]:
    d = DATA / dirname
    refs = d / "refs.tsv"
    if not refs.exists():
        return []
    out = []
    for line in refs.open(encoding="utf-8"):
        name, _, ref = line.rstrip("\n").partition("\t")
        p = d / name
        if ref.strip() and p.exists():
            out.append(Utt(name, p, ref, sf.info(p).duration))
    return out


def read_audio(path: Path) -> np.ndarray:
    x, sr = sf.read(path, dtype="float32")
    if x.ndim > 1:
        x = x.mean(axis=1)
    if sr != SR:
        g = np.gcd(sr, SR)
        x = resample_poly(x, SR // g, sr // g).astype(np.float32)
    return np.ascontiguousarray(x)


# ---------------------------------------------------------------- 加噪 / 截短

_beds: tuple[np.ndarray | None, list[np.ndarray]] | None = None


def _noise_beds():
    """(用户底噪, [ESC-50 片段...])。用户底噪是软件真实环境，权重最高。"""
    global _beds
    if _beds is None:
        user, esc = None, []
        for p in sorted(NOISE_DIR.glob("*.wav")):
            x = read_audio(p)
            if p.name.startswith("user_floor"):
                user = x
            else:
                esc.append(x)
        _beds = (user, esc)
    return _beds


def _p90(x: np.ndarray) -> float:
    if len(x) < 480:
        x = np.pad(x, (0, 480 - len(x)))
    f = x[: len(x) // 480 * 480].reshape(-1, 480)
    return float(np.percentile(np.sqrt((f ** 2).mean(1)), 90) + 1e-9)


def degrade(x: np.ndarray, snr: int | None, key: str) -> np.ndarray:
    """模拟软件收到的音频：语音压到 -38 dBFS（外放远场）→ 按 SNR 叠加噪声 → 16 bit 量化 →
    软件同款峰值归一化。噪声片段由 key 决定，保证与处理顺序、是否断点续跑无关。"""
    rng = np.random.default_rng(zlib.crc32(key.encode()))
    x = x / _p90(x) * 10 ** (-38 / 20)
    if snr is not None:
        user, esc = _noise_beds()
        pool = [user] if user is not None and (rng.random() < 0.5 or not esc) else esc
        bed = pool[int(rng.integers(0, len(pool)))]
        if len(bed) < len(x):
            bed = np.tile(bed, -(-len(x) // len(bed)))
        st = int(rng.integers(0, len(bed) - len(x) + 1))
        n = bed[st: st + len(x)]
        x = x + n / (np.sqrt((n ** 2).mean()) + 1e-12) * _p90(x) / 10 ** (snr / 20)
    x = np.round(np.clip(x, -1, 1) * 32767) / 32768
    p = np.abs(x).max()
    g = min(0.7 / p, 20.0) if p > 0 else 1.0
    return (x * g if g >= 1.05 else x).astype(np.float32)


def crop_from_onset(x: np.ndarray, sec: float) -> np.ndarray:
    """从语音起点截 sec 秒，模拟一两个词的短听写。没有对应参考文本，只用于稳定性统计。"""
    if len(x) < 480:
        return x
    f = x[: len(x) // 480 * 480].reshape(-1, 480)
    e = np.sqrt((f ** 2).mean(1))
    st = int(np.argmax(e > e.max() * 0.1)) * 480
    return np.ascontiguousarray(x[st: st + int(sec * SR)])


# ---------------------------------------------------------------- 书写系统判定

_LATIN_LANGS = {"English", "French", "German", "Spanish", "Portuguese", "Italian", "Dutch", "Polish", "Turkish",
                "Indonesian", "Vietnamese", "Filipino", "Swedish", "Danish", "Czech", "Romanian"}


def has_script_check(lang: str) -> bool:
    return lang in _LATIN_LANGS or lang in ("Chinese", "Cantonese", "Japanese", "Korean", "Russian", "Arabic")


def wrong_script(lang: str, text: str) -> bool:
    """输出文字是否不属于目标语言的书写系统（自动语种识别模型在短句/噪声下的典型故障）。"""
    nm = [unicodedata.name(c, "") for c in text if c.isalpha()]
    if not nm:
        return False
    frac = lambda pred: sum(pred(n) for n in nm) / len(nm)
    if lang == "Korean":
        return frac(lambda n: "HANGUL" not in n) > 0.3
    if lang == "Japanese":
        kana = any("HIRAGANA" in n or "KATAKANA" in n for n in nm)
        other = frac(lambda n: not any(k in n for k in ("HIRAGANA", "KATAKANA", "CJK"))) > 0.3
        return other or (len(nm) >= 4 and not kana)  # 只有汉字没有假名：多半被判成中文
    if lang in ("Chinese", "Cantonese"):
        # 出现假名/谚文，或拉丁字母占多数；普通话与粤语靠字形分不出，不计
        return any("HIRAGANA" in n or "KATAKANA" in n or "HANGUL" in n for n in nm) or frac(lambda n: "LATIN" in n) > 0.5
    if lang == "Russian":
        return frac(lambda n: "CYRILLIC" not in n) > 0.3
    if lang == "Arabic":
        return frac(lambda n: "ARABIC" not in n) > 0.3
    if lang in _LATIN_LANGS:
        return frac(lambda n: "LATIN" not in n) > 0.3
    return False


def english_retention(ref: str, hyp: str) -> tuple[int, int]:
    """中/日/韩/粤混说句：参考里的英文单词在输出里保留了几个。"""
    words = [w.lower() for w in re.findall(r"[A-Za-z]{2,}", ref)]
    h = hyp.lower()
    return sum(w in h for w in words), len(words)


# ---------------------------------------------------------------- 统计

def score_of(groups: dict[str, np.ndarray]) -> float:
    """groups：语料 → (n,2) 数组 [错误数, 参考长度]。各语料等权取平均，避免大语料淹没小语料。"""
    return float(np.mean([max(0.0, 100 * (1 - g[:, 0].sum() / g[:, 1].sum())) for g in groups.values()]))


def boot_scores(groups: dict[str, np.ndarray], reps: int = 1000, seed: int = 0) -> np.ndarray:
    """分层自助法：每个语料内部按句重采样，再等权平均。返回 reps 个分数，用于置信区间。
    n≈60 句时区间常有 ±3 分，区间重叠的模型不该硬排名。"""
    rng = np.random.default_rng(seed)
    per = []
    for g in groups.values():
        idx = rng.integers(0, len(g), (reps, len(g)))
        e, n = g[idx, 0].sum(1), g[idx, 1].sum(1)
        per.append(np.clip(100 * (1 - e / n), 0, 100))
    return np.mean(per, axis=0)


# 与 ModelBenchmarks::kMinUsableRating 保持一致；预演里据此标"跌出可用"
MIN_USABLE = 3.5


def rating(score: float) -> float:
    """与 ModelBenchmarks::accuracyRating 同一映射（锚点 30/60/75/85/95 → 1..5）。"""
    anchors = [(30, 1.0), (60, 2.0), (75, 3.0), (85, 4.0), (95, 5.0)]
    if score <= 30:
        return 1.0
    for (s0, r0), (s1, r1) in zip(anchors, anchors[1:]):
        if score <= s1:
            return round((r0 + (r1 - r0) * (score - s0) / (s1 - s0)) * 10) / 10
    return 5.0
