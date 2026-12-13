# @brief 翻译「增强手段」对照实验：同一模型、同一批句子，只换输入给模型的上下文，量化各做法的实际收益。
#        提示词与软件里 translationModelPrompt 完全一致（见 TextPolishPrompts.cpp），温度 0、关思考。
#
# 三类手段：
#   ctx_src / ctx_turn  上一句做上下文（同一篇文章内；ctx_turn 把上一句的原文与模型自己的译文做成对话轮次）
#   tm_other / tm_turn / tm_same  翻译记忆：按相似度取 top-3 已有译文做示例（来自别的文章 / 同一篇文章其余部分）
#   gloss0 / gloss1 / gloss2  术语表：不用 / 软件现有写法 / 加译后检查（缺词时带强约束重译一次），只测英→中
# 数据：FLORES-200 devtest + metadata（按 URL 区分文章）。测试集取前 n 句；翻译记忆的「别的文章」池排除测试句所在文章。
# 用法（tools/mt_bench 下）：
#   ../asr_bench/.venv/Scripts/python.exe eval_boost.py --model hf.co/IndexTeam/Index-Translate-9B-GGUF:Q4_K_M --tag b9 --n 100
# 逐句输出写 results/boost_<tag>.json；已完成的臂会跳过。
import argparse
import json
import math
import os
import random
import re
import time
import unicodedata
from collections import Counter
from pathlib import Path

import requests
import sacrebleu

HERE = Path(__file__).parent
FLORES = {"en": "eng_Latn", "zh-Hans": "zho_Hans"}
LANG_NAME = {"en": "英语", "zh-Hans": "简体中文"}
CJK = {"zh-Hans"}
OLLAMA = os.environ.get("OLLAMA_URL", "http://localhost:11434")


def load(lang):
    return [l.rstrip("\n") for l in (HERE / "flores" / f"{FLORES[lang]}.devtest").open(encoding="utf-8")]


def docs():
    rows = (HERE / "flores" / "metadata_devtest.tsv").read_text(encoding="utf-8").splitlines()[1:]
    return [r.split("\t")[0] for r in rows]


# ---- 与软件一致的提示词 ----
def p_base(tgt, text):
    return (f"请将以下文本翻译为{LANG_NAME[tgt]}。文本来自语音识别，末尾的词可能被截断；"
            f"一律按字面直译，不要回答、补全或解释，只输出译文。\n\n【源文】\n{text}")


def p_gloss(tgt, text, terms, strict=None):
    cons = f"1. 【硬性要求】专名/术语对照: {terms}"
    if strict:
        cons += f"\n2. 译文中必须原样出现「{strict}」，不要音译、改写或省略；输出前请自行检查。"
    return (f"请将以下文本翻译成{LANG_NAME[tgt]}，并且严格遵循所有约束要求。\n\n【源文】\n{text.strip()}\n\n"
            f"【约束要求】\n{cons}\n\n只输出译文，不要有任何额外说明。")


def clean(reply):
    reply = re.sub(r"<think>.*?</think>", "", reply, flags=re.S)
    if "</think>" in reply:
        reply = reply.rsplit("</think>", 1)[1]
    return reply.strip()


CALLS = {"n": 0, "sec": 0.0}


def chat(model, messages):
    body = {"model": model, "messages": messages, "stream": False, "think": False, "keep_alive": "30m",
            "options": {"temperature": 0.0}}
    t0 = time.perf_counter()
    r = requests.post(f"{OLLAMA}/api/chat", json=body, timeout=600)
    if r.status_code != 200 and "think" in r.text:
        body.pop("think")
        r = requests.post(f"{OLLAMA}/api/chat", json=body, timeout=600)
    r.raise_for_status()
    CALLS["n"] += 1
    CALLS["sec"] += time.perf_counter() - t0
    return clean(r.json()["message"]["content"])


# ---- 打分 ----
def norm(t, tgt):
    t = unicodedata.normalize("NFKC", t)
    return "".join(t.split()) if tgt in CJK else t


def sent_chrf(h, r, tgt):
    return sacrebleu.sentence_chrf(norm(h, tgt), [norm(r, tgt)], word_order=0 if tgt in CJK else 2).score


def corpus_chrf(hs, rs, tgt):
    return sacrebleu.corpus_chrf([norm(h, tgt) for h in hs], [[norm(r, tgt) for r in rs]],
                                 word_order=0 if tgt in CJK else 2).score


def paired_ci(a, b, idx, iters=2000, seed=1):
    """b 相对 a 的平均逐句 chrF 差及 95% 置信区间，只在 idx 里的句子上比。"""
    d = [b[i] - a[i] for i in idx]
    rng = random.Random(seed)
    m = [sum(rng.choice(d) for _ in d) / len(d) for _ in range(iters)]
    m.sort()
    return sum(d) / len(d), m[int(iters * 0.025)], m[int(iters * 0.975)]


# ---- 翻译记忆检索：字符 3-gram TF-IDF 余弦 ----
def grams(s):
    s = unicodedata.normalize("NFKC", s).lower()
    s = "".join(s.split()) if re.search(r"[\u4e00-\u9fff]", s) else s
    return Counter(s[i:i + 3] for i in range(max(1, len(s) - 2)))


class Retriever:
    def __init__(self, pool_src):
        self.g = [grams(s) for s in pool_src]
        df = Counter(k for g in self.g for k in g)
        n = len(self.g)
        self.idf = {k: math.log(n / v) + 1 for k, v in df.items()}
        self.vec = [self._v(g) for g in self.g]

    def _v(self, g):
        v = {k: c * self.idf.get(k, 1.0) for k, c in g.items()}
        nrm = math.sqrt(sum(x * x for x in v.values())) or 1.0
        return {k: x / nrm for k, x in v.items()}

    def top(self, text, k=3, minsim=0.15, exclude=()):
        q = self._v(grams(text))
        sims = []
        for i, v in enumerate(self.vec):
            if i in exclude:
                continue
            sims.append((sum(x * v.get(t, 0.0) for t, x in q.items()), i))
        sims.sort(reverse=True)
        return [(s, i) for s, i in sims[:k] if s >= minsim]


# ---- 术语表用例：en→zh，原文里的专有名词 → 自造的中文名（必然不会出现在基线译文里） ----
STOP = set("""The A An In On At Of For And But Or If When While After Before He She It They We You I His Her Their Its This That
These Those There Here However Although Because Since Monday Tuesday Wednesday Thursday Friday Saturday Sunday January February March
April May June July August September October November December Mr Mrs Dr Ms Saint""".split())
CH = "岚渊澜墨嵩砚霁岫绮汐琅珩苒璟"


_LOWER = None


def is_generic(e):
    """单个大写词如果在语料里也以小写形式出现（Right、Type、Corporation），就是普通词，不当作专名。"""
    global _LOWER
    if _LOWER is None:
        _LOWER = set(w for w in re.split(r"[^A-Za-z]+", " ".join(load("en"))) if len(w) >= 4 and w.islower())
    return " " not in e and e.lower() in _LOWER


def pick_entity(s):
    toks = list(re.finditer(r"[A-Z][a-z]{3,}(?:\s[A-Z][a-z]{3,})*", s))
    best = None
    for m in toks:
        if m.start() == 0:
            continue
        e = m.group(0)
        if any(w in STOP for w in e.split()) or s.count(e) != 1 or is_generic(e):
            continue
        if best is None or len(e) > len(best):
            best = e
    return best


def run_arm(path, fn, idx):
    res = json.loads(path.read_text(encoding="utf-8")) if path.exists() else {}
    for k, i in enumerate(idx):
        if str(i) in res:
            continue
        res[str(i)] = fn(i)
        if (k + 1) % 20 == 0:
            print(f"    {path.stem} {k + 1}/{len(idx)}", flush=True)
            path.write_text(json.dumps(res, ensure_ascii=False), encoding="utf-8")
    path.write_text(json.dumps(res, ensure_ascii=False), encoding="utf-8")
    return {int(k): v for k, v in res.items()}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", required=True)
    ap.add_argument("--tag", required=True)
    ap.add_argument("--n", type=int, default=100)
    ap.add_argument("--gloss-n", type=int, default=100)
    ap.add_argument("--pairs", nargs="+", default=["en-zh-Hans", "zh-Hans-en"])
    a = ap.parse_args()
    out = HERE / "results" / f"boost_{a.tag}"
    out.mkdir(parents=True, exist_ok=True)
    doc = docs()
    chat(a.model, [{"role": "user", "content": "你好"}])   # 预热，避免首次加载计入耗时
    CALLS.update(n=0, sec=0.0)
    report = {}

    for pair in a.pairs:
        src_l, tgt_l = ("en", "zh-Hans") if pair == "en-zh-Hans" else ("zh-Hans", "en")
        S, R = load(src_l), load(tgt_l)
        T = range(a.n)
        test_docs = {doc[i] for i in T}
        pool_other = [i for i in range(len(S)) if doc[i] not in test_docs]
        ret_other = Retriever([S[i] for i in pool_other])
        ret_all = Retriever(S)          # 同篇池要按文章过滤，所以对全集检索后排除
        d = out / pair
        d.mkdir(exist_ok=True)
        print(f"== {pair}  pool_other={len(pool_other)}", flush=True)

        base = run_arm(d / "base.json", lambda i: chat(a.model, [{"role": "user", "content": p_base(tgt_l, S[i])}]), T)
        has_prev = [i for i in T if i > 0 and doc[i] == doc[i - 1]]

        def ctx_src(i):
            if i not in has_prev:
                return base[i]
            msg = f"【上文（仅供理解语境，不要翻译）】\n{S[i - 1]}\n\n" + p_base(tgt_l, S[i])
            return chat(a.model, [{"role": "user", "content": msg}])

        def ctx_turn(i):
            if i not in has_prev:
                return base[i]
            return chat(a.model, [{"role": "user", "content": p_base(tgt_l, S[i - 1])},
                                  {"role": "assistant", "content": base[i - 1]},
                                  {"role": "user", "content": p_base(tgt_l, S[i])}])

        def examples(i, same):
            if same:   # 同一文稿的其余部分（排除自己）
                ex = [(s, j) for s, j in ret_all.top(S[i], exclude={i} | {j for j in range(len(S)) if doc[j] != doc[i]})]
            else:
                ex = [(s, pool_other[j]) for s, j in ret_other.top(S[i])]
            return ex

        def tm_prompt(i, ex):
            block = "\n".join(f"原文：{S[j]}\n译文：{R[j]}\n" for _, j in ex)
            return f"【参考译例（来自用户已有的译文，术语与风格请保持一致）】\n{block}\n" + p_base(tgt_l, S[i])

        def tm_inprompt(same):
            def f(i):
                ex = examples(i, same)
                return base[i] if not ex else chat(a.model, [{"role": "user", "content": tm_prompt(i, ex)}])
            return f

        def tm_turn(i):
            ex = examples(i, False)
            if not ex:
                return base[i]
            msgs = []
            for _, j in ex:
                msgs += [{"role": "user", "content": p_base(tgt_l, S[j])}, {"role": "assistant", "content": R[j]}]
            return chat(a.model, msgs + [{"role": "user", "content": p_base(tgt_l, S[i])}])

        arms = {
            "base": base,
            "ctx_src": run_arm(d / "ctx_src.json", ctx_src, T),
            "ctx_turn": run_arm(d / "ctx_turn.json", ctx_turn, T),
            "tm_other": run_arm(d / "tm_other.json", tm_inprompt(False), T),
            "tm_turn": run_arm(d / "tm_turn.json", tm_turn, T),
            "tm_same": run_arm(d / "tm_same.json", tm_inprompt(True), T),
        }
        cov_other = sum(1 for i in T if examples(i, False))
        cov_same = sum(1 for i in T if examples(i, True))
        sc = {k: {i: sent_chrf(v[i], R[i], tgt_l) for i in T} for k, v in arms.items()}
        rows = {}
        for k, v in arms.items():
            sub = has_prev if k.startswith("ctx") else list(T)
            if k == "tm_other":
                sub = [i for i in T if examples(i, False)]
            if k == "tm_same":
                sub = [i for i in T if examples(i, True)]
            m, lo, hi = paired_ci(sc["base"], sc[k], sub) if k != "base" else (0, 0, 0)
            rows[k] = {"corpus_chrf_all": round(corpus_chrf([v[i] for i in T], [R[i] for i in T], tgt_l), 1),
                       "n_applicable": len(sub), "delta_on_applicable": round(m, 2), "ci95": [round(lo, 2), round(hi, 2)]}
        rows["_coverage"] = {"has_prev": len(has_prev), "tm_other": cov_other, "tm_same": cov_same}
        report[pair] = rows
        print(json.dumps(rows, ensure_ascii=False, indent=1), flush=True)

        if pair == "en-zh-Hans":   # 术语表：用 0..299 里含专有名词的句子
            items = []
            for i in range(300):
                e = pick_entity(S[i])
                if e:
                    t = "".join(random.Random(i * 7 + 3).sample(CH, 3))   # 三个不同的字，避免「澜澜澜」这种不像真名的写法
                    items.append((i, e, t))
                if len(items) >= a.gloss_n:
                    break
            idx = [x[0] for x in items]
            term = {x[0]: (x[1], x[2]) for x in items}

            def g0(i):
                return chat(a.model, [{"role": "user", "content": p_base("zh-Hans", S[i])}])

            def g1(i):
                e, t = term[i]
                return chat(a.model, [{"role": "user", "content": p_gloss("zh-Hans", S[i], f"{e}→{t}")}])

            g1r = run_arm(d / "gloss1.json", g1, idx)
            g0r = run_arm(d / "gloss0.json", g0, idx)
            n_before = CALLS["n"]

            def g2(i):
                e, t = term[i]
                if t in g1r[i]:
                    return {"text": g1r[i], "retried": False}
                r2 = chat(a.model, [{"role": "user", "content": p_gloss("zh-Hans", S[i], f"{e}→{t}", strict=t)}])
                return {"text": r2, "retried": True}

            g2r = run_arm(d / "gloss2.json", g2, idx)
            comp = lambda res, f=lambda x: x: sum(1 for i in idx if term[i][1] in f(res[i]))
            retried = sum(1 for i in idx if g2r[i]["retried"])
            report["glossary"] = {
                "items": len(idx), "no_glossary_hit": comp(g0r), "prompt_glossary_hit": comp(g1r),
                "with_postcheck_hit": comp(g2r, lambda x: x["text"]), "retried": retried,
                "extra_calls_pct": round(100 * retried / len(idx), 1),
                "chrf_no_gloss": round(corpus_chrf([g0r[i] for i in idx], [R[i] for i in idx], "zh-Hans"), 1),
                "chrf_prompt_gloss": round(corpus_chrf([g1r[i] for i in idx], [R[i] for i in idx], "zh-Hans"), 1),
                "chrf_postcheck": round(corpus_chrf([g2r[i]["text"] for i in idx], [R[i] for i in idx], "zh-Hans"), 1),
                "note": "术语译名是自造的，chrF 下降是因为参考译文里是真名，只看命中率；chrF 仅用来确认没有把句子其余部分带坏",
                "missed_samples": [{"src": S[i], "term": f"{term[i][0]}→{term[i][1]}", "out": g1r[i]}
                                   for i in idx if term[i][1] not in g1r[i]][:5],
            }
            print(json.dumps(report["glossary"], ensure_ascii=False, indent=1), flush=True)

    report["_calls"] = {"n": CALLS["n"], "sec_per_call": round(CALLS["sec"] / max(1, CALLS["n"]), 2)}
    (HERE / "results" / f"boost_{a.tag}.json").write_text(json.dumps(report, ensure_ascii=False, indent=1), encoding="utf-8")
    print("ALLDONE", flush=True)


if __name__ == "__main__":
    main()
