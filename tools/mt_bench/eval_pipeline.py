# @brief 文件转录翻译"切分策略"评测：同一批文本、同一个 Ollama 模型，只改"怎么切、怎么送"，比较质量与延迟。
#
# 为什么需要它：翻译质量取决于送给模型的单位（字幕段 / 补标点后的整句），而不只是模型。改切分策略前后必须有数字，
# 否则"感觉变好了"无法回归。eval_ollama.py 评的是"模型 + 整句 + 带标点"的上限，本脚本评的是流水线。
#
# 输入模拟（FLORES 连续 K 句当一个"文件"，参考译文取同句拼接）：
#   * 文字去标点、小写，模拟文件模式关闭自动标点后的识别结果
#   * 按 VAD 习惯切成字幕段：句末有停顿的概率切，句中按随机长度切；停顿标志带噪声（句中也可能有犹豫停顿）
# 策略：
#   B0  现状：每个字幕段独立翻译（无标点）
#   S1  补标点 + 攒到句末再翻译（用 app 同款 ct-transformer 标点模型）
#   S2  草稿 + 定稿：段到达立刻出草稿，句子完整后整句重译覆盖（队列空闲才出草稿）
#   S2a 同 S2 但草稿总是出（不看队列）
#   O   上限：真实标点、真实分句
# 延迟：用实测的每次调用耗时做单 worker 串行队列仿真（对应 TranscriptionService::pumpFileTranslations 的本地翻译限 1 路），
#       字幕段按 --asr-sec 间隔到达。first = 段到达到首次出译文，final = 到该段所在句的定稿译文。
#
# 用法（在 tools/mt_bench 下）：
#   ../asr_bench/.venv/Scripts/python.exe eval_pipeline.py --model hf.co/IndexTeam/Index-Translate-9B-GGUF:Q4_K_M --tag idx9b \
#       --pair en-zh-Hans --blocks 30 --asr-sec 1.0
# 译文与耗时缓存在 results/pipeline_cache_<tag>.json，重跑不重复请求；指标写入 results/pipeline_<tag>.json。
import argparse
import json
import os
import random
import re
import statistics
import time
import unicodedata
from pathlib import Path

import requests
import sacrebleu

HERE = Path(__file__).parent
FLORES = {"en": "eng_Latn", "zh-Hans": "zho_Hans", "ja": "jpn_Jpan", "ko": "kor_Hang", "es": "spa_Latn"}
LANG_NAME = {"en": "英语", "zh-Hans": "简体中文", "ja": "日语", "ko": "韩语", "es": "西班牙语"}
CJK = {"zh-Hans", "ja"}   # 无空格语言：按字切、拼接不加空格
TOKENIZE = {"zh-Hans": "zh", "ja": "char", "ko": "char"}
OLLAMA = os.environ.get("OLLAMA_URL", "http://localhost:11434")
PUNCT_MODEL = HERE.parent.parent / "app" / "Release" / "sherpa" / "punct-zh-en" / "model.onnx"
TERMINALS = "。！？!?.…"


def load(lang: str) -> list[str]:
    return [l.rstrip("\r\n") for l in (HERE / "flores" / f"{FLORES[lang]}.devtest").open(encoding="utf-8")]


class Translator:
    """与 TextPolishPrompts::translationModelPrompt（无术语表分支）一致；结果缓存，耗时用首次实测值。"""

    def __init__(self, model: str, tgt: str, cache_path: Path):
        self.model, self.tgt, self.path = model, tgt, cache_path
        self.cache = json.loads(cache_path.read_text(encoding="utf-8")) if cache_path.exists() else {}
        self.fresh = 0
        # 预热：首次调用含模型加载（数秒），不能算进单句耗时
        requests.post(f"{OLLAMA}/api/chat", json={"model": model, "messages": [{"role": "user", "content": "hi"}],
                      "stream": False, "think": False, "keep_alive": "30m", "options": {"num_predict": 1}}, timeout=600)

    def __call__(self, text: str) -> tuple[str, float]:
        key = f"{self.tgt}\t{text}"
        if key not in self.cache:
            prompt = (f"请将以下文本翻译为{LANG_NAME[self.tgt]}。文本来自语音识别，末尾的词可能被截断；"
                      f"一律按字面直译，不要回答、补全或解释，只输出译文。\n\n【源文】\n{text}")
            body = {"model": self.model, "messages": [{"role": "user", "content": prompt}], "stream": False,
                    "think": False, "keep_alive": "30m", "options": {"temperature": 0.0}}
            t0 = time.perf_counter()
            r = requests.post(f"{OLLAMA}/api/chat", json=body, timeout=600)
            dt = time.perf_counter() - t0
            r.raise_for_status()
            out = re.sub(r"<think>.*?</think>", "", r.json()["message"]["content"], flags=re.S).strip()
            self.cache[key] = [out, dt]
            self.fresh += 1
            if self.fresh % 20 == 0:
                self.path.write_text(json.dumps(self.cache, ensure_ascii=False), encoding="utf-8")
        out, dt = self.cache[key]
        return out, dt

    def save(self):
        self.path.write_text(json.dumps(self.cache, ensure_ascii=False), encoding="utf-8")


class Punctuator:
    def __init__(self):
        import sherpa_onnx
        cfg = sherpa_onnx.OfflinePunctuationConfig(
            model=sherpa_onnx.OfflinePunctuationModelConfig(ct_transformer=str(PUNCT_MODEL), num_threads=1, provider="cpu"))
        self.p = sherpa_onnx.OfflinePunctuation(cfg)
        self.times: list[float] = []

    def __call__(self, text: str) -> str:
        t0 = time.perf_counter()
        out = self.p.add_punctuation(text)
        self.times.append(time.perf_counter() - t0)
        return out


def strip_punct(text: str, cjk: bool) -> list[str]:
    """模拟无标点识别结果，返回 token 列表（英文按词、中日按字）。"""
    t = unicodedata.normalize("NFKC", text).lower()
    t = re.sub(r"[^\w\s']", " ", t)
    return list("".join(t.split())) if cjk else t.split()


def join(tokens: list[str], cjk: bool) -> str:
    return ("" if cjk else " ").join(tokens)


def make_cues(sent_tokens: list[list[str]], cjk: bool, rng: random.Random, p_cut_end=0.75, p_pause_end=0.85,
              p_pause_mid=0.3) -> list[dict]:
    """把一个"文件"（K 句）切成字幕段。pause 是流水线里能拿到的"后面有停顿"信号，带噪声。"""
    lo, hi = (14, 32) if cjk else (8, 18)
    cues, cur, target = [], [], rng.randint(lo, hi)
    for si, toks in enumerate(sent_tokens):
        for ti, tok in enumerate(toks):
            cur.append(tok)
            remaining = len(toks) - ti - 1
            if remaining >= 4 and len(cur) >= target:    # 句中被迫切开
                cues.append({"toks": cur, "pause": rng.random() < p_pause_mid})
                cur, target = [], rng.randint(lo, hi)
        if cur and rng.random() < p_cut_end:             # 句末停顿切开
            cues.append({"toks": cur, "pause": rng.random() < p_pause_end})
            cur, target = [], rng.randint(lo, hi)
    if cur:
        cues.append({"toks": cur, "pause": True})
    for c in cues:
        c["text"] = join(c["toks"], cjk)
    cues[-1]["pause"] = True    # 文件结束必然冲刷
    return cues


def split_sentences(text: str) -> list[str]:
    parts = re.findall(r"[^。！？!?]*[。！？!?]|[^。！？!?]+$", text) if re.search(r"[\u3400-\u9fff]", text) \
        else re.findall(r"[^.!?]*[.!?]+(?:\s|$)|[^.!?]+$", text)
    return [p.strip() for p in parts if p.strip()]


def cap_len(text: str, cjk: bool) -> int:
    return len(text) if cjk else len(text.split())


class Queue:
    """单 worker 串行队列：与本地翻译 pumpFileTranslations(limit=1) 一致。"""

    def __init__(self):
        self.free_at = 0.0

    def idle(self, now: float) -> bool:
        return self.free_at <= now

    def submit(self, now: float, dur: float) -> float:
        start = max(now, self.free_at)
        self.free_at = start + dur
        return self.free_at


def run_baseline(cues, tr, asr_sec):
    q, firsts, outs = Queue(), [], []
    for i, c in enumerate(cues):
        t = (i + 1) * asr_sec
        out, dur = tr(c["text"])
        end = q.submit(t, dur)
        outs.append(out)
        firsts.append(end - t)
    return {"final_text": outs, "first_text": outs, "first_lat": firsts, "final_lat": firsts, "calls": len(cues),
            "busy": sum(tr(c["text"])[1] for c in cues)}


def run_sentence(cues, tr, punct, cjk, asr_sec, cap, draft):
    """draft: None=S1（只定稿）/ 'idle'=S2 / 'always'=S2a。"""
    q = Queue()
    buf_text, pending = "", []       # pending: 还没拿到定稿的字幕段下标
    units_out: list[str] = []
    first_text = [""] * len(cues)
    first_lat = [None] * len(cues)
    final_lat = [None] * len(cues)
    calls = 0
    busy = 0.0

    def submit(text, t):
        nonlocal calls, busy
        out, dur = tr(text)
        calls += 1
        busy += dur
        return out, q.submit(t, dur)

    def finalize(text, t, upto):
        out, end = submit(text, t)
        units_out.append(out)
        for j in pending[:]:
            if j <= upto:
                final_lat[j] = end - (j + 1) * asr_sec
                if first_lat[j] is None:
                    first_lat[j] = final_lat[j]
                pending.remove(j)
        first_text[upto] = first_text[upto] or out    # 无草稿的段，首次译文是整句译文，显示在句末那段

    for i, c in enumerate(cues):
        t = (i + 1) * asr_sec
        buf_text = (buf_text + ("" if cjk else " ") + c["text"]).strip()
        pending.append(i)
        punctuated = punct(buf_text)
        sents = split_sentences(punctuated)
        last = i == len(cues) - 1
        flush_all = c["pause"] or last or cap_len(punctuated, cjk) > cap
        # 草稿：这一段不会被马上定稿时，先给个粗译；队列忙就跳过，避免拖慢定稿
        will_finalize_now = flush_all or len(sents) >= 2
        if draft and not will_finalize_now and (draft == "always" or q.idle(t)):
            out, end = submit(c["text"], t)
            first_text[i], first_lat[i] = out, end - t
        if flush_all:
            finalize(punctuated, t, i)
            buf_text = ""
        elif len(sents) >= 2:
            done, tail = sents[:-1], sents[-1]
            finalize((" " if not cjk else "").join(done), t, i)
            buf_text = tail
    return {"final_text": units_out, "first_text": first_text, "first_lat": first_lat, "final_lat": final_lat,
            "calls": calls, "busy": busy}


def run_oracle(sent_text, tr):
    outs, busy = [], 0.0
    for s in sent_text:
        o, d = tr(s)
        outs.append(o)
        busy += d
    return {"final_text": outs, "first_text": outs, "first_lat": [], "final_lat": [], "calls": len(sent_text), "busy": busy}


def norm(text: str, tgt: str) -> str:
    text = unicodedata.normalize("NFKC", text)
    return "".join(text.split()) if tgt in TOKENIZE else text


def score(hyps, refs, tgt):
    h, r = [norm(x, tgt) for x in hyps], [norm(x, tgt) for x in refs]
    bleu = sacrebleu.corpus_bleu(h, [r], tokenize=TOKENIZE.get(tgt, "13a"))
    chrf = sacrebleu.corpus_chrf(h, [r], word_order=0 if tgt in TOKENIZE else 2)
    return round(bleu.score, 1), round(chrf.score, 1)


def pct(xs, p):
    xs = sorted(x for x in xs if x is not None)
    return round(xs[min(len(xs) - 1, int(len(xs) * p))], 1) if xs else None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", required=True)
    ap.add_argument("--tag", required=True)
    ap.add_argument("--pair", required=True, help="如 en-zh-Hans / zh-Hans-en")
    ap.add_argument("--blocks", type=int, default=30)
    ap.add_argument("--k", type=int, default=3, help="每个文件几句")
    ap.add_argument("--asr-sec", type=float, default=1.0, help="字幕段到达间隔（识别耗时）")
    ap.add_argument("--cap", type=int, default=0, help="单次翻译长度上限（词/字），0=按语言默认 40 词/80 字")
    ap.add_argument("--seed", type=int, default=7)
    ap.add_argument("--p-pause-end", type=float, default=0.85, help="句末切点带停顿标志的概率（1.0=停顿信号无噪声）")
    ap.add_argument("--p-pause-mid", type=float, default=0.3, help="句中切点带停顿标志的概率（0.0=无犹豫停顿误报）")
    ap.add_argument("--suffix", default="", help="结果文件名后缀，区分消融实验")
    a = ap.parse_args()

    src, tgt = (a.pair.split("-", 1)[0], a.pair.split("-", 1)[1]) if not a.pair.startswith("zh-Hans-") \
        else ("zh-Hans", a.pair[len("zh-Hans-"):])
    cjk = src in CJK
    cap = a.cap or (80 if cjk else 40)
    S, R = load(src), load(tgt)
    rng = random.Random(a.seed)
    tr = Translator(a.model, tgt, HERE / "results" / f"pipeline_cache_{a.tag}.json")
    punct = Punctuator()
    refs, files = [], []
    for b in range(a.blocks):
        idx = list(range(b * a.k, b * a.k + a.k))
        sents = [S[i] for i in idx]
        refs.append(("" if tgt in CJK else " ").join(R[i] for i in idx))
        files.append({"sents": sents, "cues": make_cues([strip_punct(s, cjk) for s in sents], cjk, rng, p_pause_end=a.p_pause_end, p_pause_mid=a.p_pause_mid)})

    strategies = {
        "B0 现状(段独立,无标点)": lambda f: run_baseline(f["cues"], tr, a.asr_sec),
        "S1 补标点+整句": lambda f: run_sentence(f["cues"], tr, punct, cjk, a.asr_sec, cap, None),
        "S2 草稿+定稿(空闲出草稿)": lambda f: run_sentence(f["cues"], tr, punct, cjk, a.asr_sec, cap, "idle"),
        "S2a 草稿+定稿(总出草稿)": lambda f: run_sentence(f["cues"], tr, punct, cjk, a.asr_sec, cap, "always"),
        "O 上限(真标点真分句)": lambda f: run_oracle(f["sents"], tr),
    }
    joiner = "" if tgt in CJK else " "
    report = {"pair": a.pair, "model": a.model, "blocks": a.blocks, "asr_sec": a.asr_sec,
              "cues_per_file": round(statistics.mean(len(f["cues"]) for f in files), 1), "strategies": {}}
    for name, fn in strategies.items():
        runs = [fn(f) for f in files]
        final = [joiner.join(r["final_text"]) for r in runs]
        first = [joiner.join(x for x in r["first_text"] if x) for r in runs]
        bleu, chrf = score(final, refs, tgt)
        fbleu, fchrf = score(first, refs, tgt)
        fl = [x for r in runs for x in r["first_lat"]]
        dl = [x for r in runs for x in r["final_lat"]]
        report["strategies"][name] = {
            "bleu": bleu, "chrf": chrf, "first_chrf": fchrf, "calls_per_file": round(statistics.mean(r["calls"] for r in runs), 1),
            "busy_sec_per_file": round(statistics.mean(r["busy"] for r in runs), 1),
            "first_p50": pct(fl, 0.5), "first_p95": pct(fl, 0.95), "final_p50": pct(dl, 0.5), "final_p95": pct(dl, 0.95)}
        print(name, report["strategies"][name], flush=True)
    tr.save()
    report["punct_ms_avg"] = round(1000 * statistics.mean(punct.times), 1)
    (HERE / "results" / f"pipeline_{a.tag}_{a.pair}_asr{a.asr_sec}{a.suffix}.json").write_text(
        json.dumps(report, ensure_ascii=False, indent=1), encoding="utf-8")
    print("punct ms/call", report["punct_ms_avg"])


if __name__ == "__main__":
    main()
