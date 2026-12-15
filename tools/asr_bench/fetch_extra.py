# @brief 为 FLEURS 没有的语种下载替代测试集，输出格式与 fetch_fleurs.py 相同：
#        data/fleurs/<code>/{*.wav, refs.tsv}，音频统一转成 16 kHz 单声道 WAV。
#
# 来源（均为开放许可）：
# - Common Voice 17 test（CC0，fsicoli 镜像，按 tsv 取句、流式读 tar，取够即断开）
# - HuggingFace datasets-server 行接口（Parquet 数据集，按偏移均匀抽样，避免只测到同一个说话人）
# - WebDataset 分片（manifest + tar，取时长合适的句子）
# 这些集合的录音条件、文本风格与 FLEURS 不同，分数只在同一语种内横向比较模型。
import argparse
import csv
import io
import json
import sys
import tarfile
import time
import urllib.error
import urllib.parse
import urllib.request
from dataclasses import dataclass
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy.signal import resample_poly

ROOT = Path(__file__).parent / "data" / "fleurs"
HF = "https://huggingface.co/datasets"
ROWS = "https://datasets-server.huggingface.co/rows"
MAX_SEC = 20.0  # 软件单句最长 20 秒，过长的片段不代表听写场景


@dataclass
class Source:
    kind: str          # "cv" / "rows" / "wds"
    repo: str
    config: str = ""   # rows：config 名；cv：语言代码
    split: str = "test"
    text: str = ""     # rows / wds：文本字段名
    label: str = ""    # 写进报告的数据集名称
    max_words: int = 0  # rows：只取不超过这么多词的句子（凑短句场景），逐页扫全集


# 目录名 -> 来源；目录名同时是 langs.py 里 Lang.fleurs 的取值
SOURCES: dict[str, Source] = {
    "cv_eu": Source("cv", "fsicoli/common_voice_17_0", "eu", label="Common Voice 17 test"),
    "cv_sq": Source("cv", "fsicoli/common_voice_17_0", "sq", label="Common Voice 17 test"),
    "cv_br": Source("cv", "fsicoli/common_voice_17_0", "br", label="Common Voice 17 test"),
    "cv_tt": Source("cv", "fsicoli/common_voice_17_0", "tt", label="Common Voice 17 test"),
    "cv_ba": Source("cv", "fsicoli/common_voice_17_0", "ba", label="Common Voice 17 test"),
    "cv_tk": Source("cv", "fsicoli/common_voice_17_0", "tk", label="Common Voice 17 test"),
    "cv_yi": Source("cv", "fsicoli/common_voice_17_0", "yi", label="Common Voice 17 test"),
    "cv_nn": Source("cv", "fsicoli/common_voice_17_0", "nn-NO", label="Common Voice 17 test"),
    # 场景基准（scenario_bench.py）用：大语种取 test 前若干句，其中含自然短句
    "cv_ne": Source("cv", "fsicoli/common_voice_17_0", "ne-NP", label="Common Voice 17 test"),
    "cv_zh": Source("cv", "fsicoli/common_voice_17_0", "zh-CN", label="Common Voice 17 test"),
    "cv_en": Source("cv", "fsicoli/common_voice_17_0", "en", label="Common Voice 17 test"),
    "cv_ja": Source("cv", "fsicoli/common_voice_17_0", "ja", label="Common Voice 17 test"),
    "cv_ko": Source("cv", "fsicoli/common_voice_17_0", "ko", label="Common Voice 17 test"),
    "cv_yue": Source("cv", "fsicoli/common_voice_17_0", "yue", label="Common Voice 17 test"),
    "cv_fr": Source("cv", "fsicoli/common_voice_17_0", "fr", label="Common Voice 17 test"),
    "cv_es": Source("cv", "fsicoli/common_voice_17_0", "es", label="Common Voice 17 test"),
    "cv_hi": Source("cv", "fsicoli/common_voice_17_0", "hi", label="Common Voice 17 test"),
    "cv_de": Source("cv", "fsicoli/common_voice_17_0", "de", label="Common Voice 17 test"),
    "cv_it": Source("cv", "fsicoli/common_voice_17_0", "it", label="Common Voice 17 test"),
    "cv_pt": Source("cv", "fsicoli/common_voice_17_0", "pt", label="Common Voice 17 test"),
    "cv_ru": Source("cv", "fsicoli/common_voice_17_0", "ru", label="Common Voice 17 test"),
    "ravnursson_fo": Source("rows", "carlosdanielhernandezmena/ravnursson_asr", "ravnursson_asr", "test",
                            "normalized_text", "Ravnursson test (CC BY 4.0)"),
    "nict_bo": Source("rows", "billingsmoore/nict-tib1", "default", "test", "transcription", "NICT-Tib1 test (CC BY 4.0)"),
    "slr36_su": Source("rows", "saddadnabbil/openslr36-sundanese-asr", "default", "test", "transcription",
                       "OpenSLR 36 test (CC BY-SA 4.0)"),
    "slr52_si": Source("rows", "SPEAK-ASR/openslr-sinhala-asr", "default", "test", "text", "OpenSLR 52 test (CC BY-SA 4.0)"),
    # 只有 train 一个划分；被测模型都不是用它训练的
    "shrutilipi_sa": Source("rows", "surajp/shrutilipi_sanskrit", "default", "train", "transcriptions",
                            "Shrutilipi Sanskrit (CC BY 4.0)"),
    "afrivoice_mg": Source("wds", "Professor/malagasy-speech-data", text="text", label="AfriVoice Malagasy (CC BY 4.0)"),
    # 2010 年 CMU 朗读语料，句子多出自圣经；许可允许无限制使用和再分发
    "cmu_ht": Source("rows", "phatjmo/cmu_haitian", "default", "test", "transcription",
                     "CMU Haitian Creole test"),
    # 同一测试集里的短句（≤6 词，全集约 50 句），供场景基准的短句场景
    "cmu_ht_short": Source("rows", "phatjmo/cmu_haitian", "default", "test", "transcription",
                           "CMU Haitian Creole test（短句）", max_words=6),
    # 与 CMU 无关的口语录音（MIT），只有 train 30 句
    "zilora_ht": Source("rows", "ZiloraSystems/zilora-haitian-creole-speech", "default", "train", "transcription",
                        "Zilora Haitian Creole (MIT)"),
}


def _get(url: str) -> bytes:
    req = urllib.request.Request(url, headers={"User-Agent": "imeaudio-asr-bench"})
    # datasets-server 对频繁请求回 429，退避后重试
    for attempt in range(6):
        try:
            with urllib.request.urlopen(req, timeout=120) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if e.code != 429 or attempt == 5:
                raise
            time.sleep(10 * (attempt + 1))
    raise AssertionError("unreachable")


def _save_wav(out: Path, name: str, data: bytes) -> float:
    samples, sr = sf.read(io.BytesIO(data), dtype="float32")
    if samples.ndim > 1:
        samples = samples.mean(axis=1)
    if sr != 16000:
        g = np.gcd(sr, 16000)
        samples = resample_poly(samples, 16000 // g, sr // g).astype(np.float32)
    sf.write(out / name, samples, 16000, subtype="PCM_16")
    return len(samples) / 16000


def _fetch_cv(out: Path, src: Source, n: int) -> list[tuple[str, str]]:
    base = f"{HF}/{src.repo}/resolve/main"
    got = []
    # 小语种的 test 可能只有几句，不够时依次补 dev、train（被测模型都没用 Common Voice 训练）
    for split in ("test", "dev", "train"):
        tsv = _get(f"{base}/transcript/{src.config}/{split}.tsv").decode("utf-8")
        refs = {row["path"]: row["sentence"]
                for row in csv.DictReader(io.StringIO(tsv), delimiter="\t", quoting=csv.QUOTE_NONE)}
        if not refs:
            continue
        req = urllib.request.Request(f"{base}/audio/{src.config}/{split}/{src.config}_{split}_0.tar",
                                     headers={"User-Agent": "imeaudio-asr-bench"})
        with urllib.request.urlopen(req, timeout=120) as r, tarfile.open(fileobj=r, mode="r|") as tar:
            for m in tar:
                mp3 = Path(m.name).name
                if not m.isfile() or mp3 not in refs:
                    continue
                name = Path(mp3).with_suffix(".wav").name
                if _save_wav(out, name, tar.extractfile(m).read()) <= MAX_SEC:
                    got.append((name, refs[mp3]))
                if len(got) >= n:
                    return got
    return got


def _fetch_rows(out: Path, src: Source, n: int) -> list[tuple[str, str]]:
    q = lambda off, ln: (f"{ROWS}?dataset={urllib.parse.quote(src.repo)}&config={src.config}"
                         f"&split={src.split}&offset={off}&length={ln}")
    total = json.loads(_get(q(0, 1)))["num_rows_total"]
    # 分 15 段、每段取连续若干行：既覆盖不同说话人，请求数也少（逐行请求会被限流）
    chunks, per = 15, -(-(n + n // 4) // 15)
    if src.max_words:
        chunks, per = -(-total // 100), 100
    got = []
    for c in range(chunks):
        off0 = c * total // chunks if not src.max_words else c * 100
        for item in json.loads(_get(q(off0, per)))["rows"]:
            row, off = item["row"], item["row_idx"]
            text = (row.get(src.text) or "").strip()
            audio = row["audio"][0]["src"] if isinstance(row["audio"], list) else row["audio"]["src"]
            if not text or (src.max_words and len(text.split()) > src.max_words):
                continue
            name = f"{off:06d}.wav"
            if _save_wav(out, name, _get(audio)) <= MAX_SEC:
                got.append((name, text))
            else:
                (out / name).unlink()
            if len(got) >= n:
                return got
    return got


def _fetch_wds(out: Path, src: Source, n: int) -> list[tuple[str, str]]:
    base = f"{HF}/{src.repo}/resolve/main"
    manifest = [json.loads(l) for l in _get(f"{base}/manifest.jsonl").decode("utf-8").splitlines() if l.strip()]
    first_shard = manifest[0]["shard"]
    wanted = {m["key"]: m[src.text] for m in manifest
              if m["shard"] == first_shard and m["duration"] <= MAX_SEC and m[src.text].strip()}
    got = []
    req = urllib.request.Request(f"{base}/shards/{first_shard}", headers={"User-Agent": "imeaudio-asr-bench"})
    with urllib.request.urlopen(req, timeout=120) as r, tarfile.open(fileobj=r, mode="r|") as tar:
        for m in tar:
            key, _, ext = Path(m.name).name.partition(".")
            if not m.isfile() or key not in wanted or ext not in ("wav", "flac", "mp3", "ogg"):
                continue
            name = f"{key}.wav"
            _save_wav(out, name, tar.extractfile(m).read())
            got.append((name, wanted[key]))
            if len(got) >= n:
                break
    return got


def fetch(code: str, n: int) -> None:
    out = ROOT / code
    refs_path = out / "refs.tsv"
    if refs_path.exists() and sum(1 for _ in refs_path.open(encoding="utf-8")) >= n:
        print(f"[{code}] already fetched, skip")
        return
    out.mkdir(parents=True, exist_ok=True)
    src = SOURCES[code]
    got = {"cv": _fetch_cv, "rows": _fetch_rows, "wds": _fetch_wds}[src.kind](out, src, n)
    with refs_path.open("w", encoding="utf-8", newline="") as f:
        for name, ref in got:
            f.write(f"{name}\t{' '.join(ref.split())}\n")
    print(f"[{code}] {len(got)} utterances from {src.label}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("-n", type=int, default=100, help="utterances per language")
    ap.add_argument("--only", nargs="*", help="dataset dirs to fetch (default: all)")
    args = ap.parse_args()
    for code in args.only or SOURCES:
        try:
            fetch(code, args.n)
        except Exception as e:  # 单个语种失败不影响其它
            print(f"[{code}] FAILED: {e}", file=sys.stderr)


if __name__ == "__main__":
    main()
