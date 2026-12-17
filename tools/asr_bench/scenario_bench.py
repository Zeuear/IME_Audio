# @brief 场景化基准：同一批模型在 长句 / 短句 / 噪声 / 中英混说 四种场景下分别打分，
#        再以"最差场景"作为可用性分数，取代只看 FLEURS 长句的单一分数。
#
# 子命令：
#   run     解码并把逐句结果追加到 results/scenario_raw/<语言>__<模型>.jsonl（可断点续跑）
#   report  只读 raw 打分，生成 results/scenario_leaderboard.md 与 scenario_scores.json
#   export  把场景分写进 resources/model_benchmarks.json（默认只预演，--write 才落盘）
# 方法与取舍见 SCENARIO_BENCH.md。
import argparse
import json
import re
import shutil
import sys
import time
import zlib
from pathlib import Path

import numpy as np

import bench
import scenarios as sc
from langs import APP_IDS, LANGS, MODELS, NOT_IN_APP, create_recognizer

HERE = Path(__file__).parent
RAW = HERE / "results" / "scenario_raw"
JSON_OUT = HERE / "results" / "scenario_scores.json"
MD_OUT = HERE / "results" / "scenario_leaderboard.md"
EXPORT = HERE.parents[1] / "resources" / "model_benchmarks.json"
# 与 bench.py / robust.py 分开缓存：它们跑完一个模型会删缓存，并行时会在读的时候被删
bench.CACHE = HERE / "model_cache_scen"

# 试点语种；其余语种按需用 --langs 指定
PILOT = ["Chinese", "English", "Japanese", "Korean"]
# 每个语种参与评测的语料目录（data/fleurs/ 下）。各语料等权，缺目录自动跳过并在报告里标注。
# cv_* 由 fetch_extra.py 下载
CORPORA = {
    "Chinese":   ["cmn_hans_cn", "cv_zh"],
    "English":   ["en_us", "cv_en"],
    "Japanese":  ["ja_jp", "cv_ja"],
    "Korean":    ["ko_kr", "cv_ko"],
    "Cantonese": ["yue_hant_hk", "cv_yue"],
    "French":    ["fr_fr", "cv_fr"],
    "Spanish":   ["es_419", "cv_es"],
    "Hindi": ["hi_in", "cv_hi"],
    "German": ["de_de", "cv_de"],
    "Italian": ["it_it", "cv_it"],
    "Portuguese": ["pt_br", "cv_pt"],
    "Russian": ["ru_ru", "cv_ru"],
    "Nepali": ["ne_np", "cv_ne"],
    # CMU 测试集长句几乎没有短句，短句另取；Zilora 为与 CMU 无关的口语录音
    "Haitian Creole": ["cmu_ht", "cmu_ht_short", "zilora_ht"],
}
# 中英混说场景只对"句中常夹英文单词"的语种有意义
MIXED_LANGS = {"Chinese", "Cantonese", "Japanese", "Korean"}
# 场景 → 说明。noisy10 / noisy20 是同一批句子加噪；crop* 没有参考文本，只统计稳定性
GATE_SCENARIOS = ("long", "short", "noisy")   # noisy = SNR20 与 SNR10 的平均
MIN_N = 20          # 某场景有效句数不足时不给综合分，避免拿 5 句话判生死
WEAK_BELOW = 70     # 任一场景低于此分标记「短板」：均值会掩盖单一场景的崩溃
CROP_N = 40
EMPTY_FLAG = 0.03   # 空输出率超过即标记不稳定
WRONG_FLAG = 0.05   # 跳语种率超过即标记不稳定


# 软件把 SenseVoice 按当前语言锁定（ModelConfigFactory::senseVoiceLanguageCode），其余语言用 auto。
# langs.create_recognizer 为兼容旧排行榜仍用 auto，这里必须和软件一致，否则短句跳语种率被高估
SENSE_VOICE_CODE = {"Chinese": "zh", "English": "en", "Japanese": "ja", "Korean": "ko", "Cantonese": "yue"}


def build_recognizer(key: str, root, lang: str):
    m = MODELS[key]
    if m.arch == "sense_voice":
        import sherpa_onnx as so
        d = Path(root) / m.dir
        rec = so.OfflineRecognizer.from_sense_voice(
            model=str(d / m.files["model"]), tokens=str(d / m.files["tokens"]),
            language=SENSE_VOICE_CODE.get(lang, "auto"), use_itn=True, num_threads=m.threads)
        return rec, False
    return create_recognizer(key, root, lang)


def corpora_for(lang: str) -> list[str]:
    if lang in CORPORA:
        return CORPORA[lang]
    return [LANGS[lang].fleurs] if LANGS[lang].fleurs else []


# ================================================================ 计划

def build_plan(lang: str, cap: int) -> tuple[list[dict], list[str]]:
    """返回 (待解码条目, 缺失语料)。条目选择只由语料名和内容决定，换机器、重跑结果一致。"""
    items, missing = [], []
    for corpus in corpora_for(lang):
        utts = sc.load_corpus(corpus)
        if not utts:
            missing.append(corpus)
            continue
        rng = np.random.default_rng(zlib.crc32(corpus.encode()))
        ok = [u for u in utts if not sc.has_digit(u.ref)]
        longs = [ok[i] for i in rng.permutation(len(ok)) if ok[i].dur > sc.SHORT_MAX_S][:cap]
        shorts = [ok[i] for i in rng.permutation(len(ok)) if sc.SHORT_MIN_S <= ok[i].dur <= sc.SHORT_MAX_S][:cap]

        def add(scen, utt, **kw):
            items.append({"corpus": corpus, "scen": scen, "id": utt.id, "path": str(utt.path), "ref": utt.ref, **kw})

        for u in longs:
            add("long", u)
        for u in shorts:
            add("short", u)
        # 噪声场景用与干净场景同一批句子（长短各半），才能看出噪声本身造成的退化
        for u in longs[: cap // 2] + shorts[: cap // 2]:
            add("noisy20", u, snr=20)
            add("noisy10", u, snr=10)
        if lang in MIXED_LANGS:
            for u in [u for u in ok if re.search(r"[A-Za-z]{2,}", u.ref)][:cap]:
                add("mixed", u)
        for u in longs[:CROP_N]:
            add("crop1.0", u, crop=1.0)
            add("crop2.0", u, crop=2.0)
    return items, missing


def item_key(it: dict) -> str:
    return f"{it['corpus']}|{it['scen']}|{it['id']}"


def make_audio(it: dict) -> np.ndarray:
    x = sc.read_audio(Path(it["path"]))
    if "crop" in it:
        # 截短后同样走"软件收到的音频"链路，否则峰值电平与真实听写不符
        return sc.degrade(sc.crop_from_onset(x, it["crop"]), None, item_key(it))
    if "snr" in it:
        return sc.degrade(x, it["snr"], item_key(it))
    return x


# ================================================================ run

def raw_path(lang: str, key: str) -> Path:
    return RAW / f"{lang}__{key}.jsonl"


def done_keys(path: Path) -> set[str]:
    if not path.exists():
        return set()
    return {f"{r['corpus']}|{r['scen']}|{r['id']}" for r in map(json.loads, path.open(encoding="utf-8"))}


def cmd_run(args) -> None:
    langs = args.langs or PILOT
    plans = {l: build_plan(l, args.cap) for l in langs}
    for l, (items, missing) in plans.items():
        by = {}
        for it in items:
            by[it["scen"]] = by.get(it["scen"], 0) + 1
        print(f"[{l}] {len(items)} 条: {by}" + (f"  缺语料: {missing}" if missing else ""))

    by_model: dict[str, list[str]] = {}
    for l in langs:
        for key in LANGS[l].models:
            if args.models and key not in args.models:
                continue
            if not MODELS[key].in_app and not args.candidates:
                continue
            by_model.setdefault(key, []).append(l)

    if args.dry_run:
        print("\n== dry-run：待跑 (语言, 模型) 与剩余条数 ==")
        for key, ls in by_model.items():
            todo = {l: sum(item_key(it) not in done_keys(raw_path(l, key)) for it in plans[l][0]) for l in ls}
            print(f"  {key}: {todo}")
        return

    RAW.mkdir(parents=True, exist_ok=True)
    failures = []
    for key, ls in by_model.items():
        todo = {l: [it for it in plans[l][0] if item_key(it) not in done_keys(raw_path(l, key))] for l in ls}
        todo = {l: v for l, v in todo.items() if v}
        if not todo:
            continue
        try:
            root, temporary = bench.locate_model(key)
        except Exception as e:
            failures.append((key, f"download failed: {e}"))
            print(f"[{key}] download FAILED: {e}")
            shutil.rmtree(bench.CACHE / MODELS[key].dir, ignore_errors=True)
            continue
        rec = None
        try:
            for l, items in todo.items():
                # Cohere 的语种在构建时固定，每个语种单独建；其余模型只建一次
                if rec is None or MODELS[key].arch == "cohere":
                    rec = None
                    rec, online = build_recognizer(key, root, l)
                print(f"[{l} / {key}] {len(items)} 条")
                with raw_path(l, key).open("a", encoding="utf-8") as f:
                    for n, it in enumerate(items, 1):
                        x = make_audio(it)
                        t = time.perf_counter()
                        hyp = bench._decode(rec, online, sc.SR, x)
                        dt = time.perf_counter() - t
                        f.write(json.dumps({"corpus": it["corpus"], "scen": it["scen"], "id": it["id"],
                                            "ref": it["ref"], "hyp": hyp, "dur": len(x) / sc.SR, "dt": dt},
                                           ensure_ascii=False) + "\n")
                        f.flush()  # 逐条落盘：中断后能从断点继续
                        if n % 50 == 0:
                            print(f"    {n}/{len(items)}", flush=True)
        except Exception as e:
            failures.append((key, f"load/decode failed: {e}"))
            print(f"[{key}] FAILED: {e}")
        finally:
            rec = None
            import gc
            gc.collect()  # Windows 下识别器释放前模型文件被占用，删不掉
            if temporary:
                shutil.rmtree(bench.CACHE / MODELS[key].dir, ignore_errors=True)
    for k, why in failures:
        print(f"FAILED {k}: {why}")


# ================================================================ 打分

def aggregate(lang: str, key: str) -> dict | None:
    p = raw_path(lang, key)
    if not p.exists():
        return None
    metric = LANGS[lang].metric
    rows = [json.loads(l) for l in p.open(encoding="utf-8")]
    groups: dict[str, dict[str, list]] = {}   # scen → corpus → [(err, n)]
    empty = total = 0
    wrong: dict[str, list[int]] = {}
    keep = [0, 0]
    rtf = []
    for r in rows:
        scen, corpus = r["scen"], r["corpus"]
        total += 1
        empty += not r["hyp"].strip()
        wrong.setdefault(scen, []).append(sc.wrong_script(lang, r["hyp"]))
        if scen == "long":
            rtf.append(r["dt"] / r["dur"])
        if scen == "mixed":
            k, n = sc.english_retention(r["ref"], r["hyp"])
            keep[0] += k
            keep[1] += n
        if scen.startswith("crop"):
            continue
        ref, hyp = bench.normalize(r["ref"], lang), bench.normalize(r["hyp"], lang)
        if not ref:
            continue
        a, b = (list(ref.replace(" ", "")), list(hyp.replace(" ", ""))) if metric == "cer" else (ref.split(), hyp.split())
        groups.setdefault(scen, {}).setdefault(corpus, []).append((bench.edit_distance(a, b), len(a)))

    out: dict = {"scenarios": {}, "metric": metric}
    boots = {}
    for scen, g in groups.items():
        arr = {c: np.array(v, dtype=float) for c, v in g.items()}
        n = sum(len(v) for v in arr.values())
        b = sc.boot_scores(arr, seed=zlib.crc32(scen.encode()))
        boots[scen] = b
        out["scenarios"][scen] = {
            "score": round(sc.score_of(arr), 1), "lo": round(float(np.percentile(b, 2.5)), 1),
            "hi": round(float(np.percentile(b, 97.5)), 1), "n": n,
            "corpora": {c: {"score": round(sc.score_of({c: a}), 1), "n": len(a)} for c, a in arr.items()},
        }
    if "noisy10" in out["scenarios"] and "noisy20" in out["scenarios"]:
        # 噪声场景取 SNR20 与 SNR10 的平均：只看 SNR10 太苛刻，办公室里更常见的是轻度噪声
        a, b = out["scenarios"]["noisy10"], out["scenarios"]["noisy20"]
        boots["noisy"] = (boots["noisy10"] + boots["noisy20"]) / 2
        out["scenarios"]["noisy"] = {
            "score": round((a["score"] + b["score"]) / 2, 1),
            "lo": round(float(np.percentile(boots["noisy"], 2.5)), 1),
            "hi": round(float(np.percentile(boots["noisy"], 97.5)), 1), "n": min(a["n"], b["n"]), "corpora": {}}
    have = [s for s in GATE_SCENARIOS if s in out["scenarios"] and out["scenarios"][s]["n"] >= MIN_N]
    out["gate_from"] = have
    if len(have) == len(GATE_SCENARIOS):
        gb = np.mean([boots[s] for s in have], axis=0)  # 三个场景等权平均，不引入人为权重
        out["gate"] = round(float(np.mean([out["scenarios"][s]["score"] for s in have])), 1)
        out["worst"] = min(out["scenarios"][s]["score"] for s in have)
        out["weak"] = out["worst"] < WEAK_BELOW
        out["gate_lo"], out["gate_hi"] = round(float(np.percentile(gb, 2.5)), 1), round(float(np.percentile(gb, 97.5)), 1)
    else:
        out["gate"] = out["gate_lo"] = out["gate_hi"] = out["worst"] = None
        out["weak"] = False
    out["empty_rate"] = round(empty / max(total, 1), 4)
    out["wrong_script"] = ({s: round(float(np.mean(v)), 4) for s, v in wrong.items()
                            if s in ("short", "noisy10", "crop1.0", "crop2.0")} if sc.has_script_check(lang) else {})
    out["english_kept"] = round(keep[0] / keep[1], 3) if keep[1] else None
    out["rtf"] = round(float(np.median(rtf)), 3) if rtf else None
    ws = max(out["wrong_script"].values(), default=0.0)
    out["unstable"] = bool(out["empty_rate"] > EMPTY_FLAG or ws > WRONG_FLAG)
    return out


def collect(langs: list[str] | None = None, models: list[str] | None = None) -> dict:
    res: dict = {}
    for p in sorted(RAW.glob("*.jsonl")) if RAW.exists() else []:
        lang, _, key = p.stem.partition("__")
        if (langs and lang not in langs) or (models and key not in models) or lang not in LANGS or key not in MODELS:
            continue
        a = aggregate(lang, key)
        if a:
            res.setdefault(lang, {})[key] = a
    return res


def fmt(s: dict | None, ci: bool = False) -> str:
    if not s:
        return "-"
    return f"{s['score']:.1f}" + (f" ({s['lo']:.0f}–{s['hi']:.0f})" if ci else "")


def cmd_report(args) -> None:
    res = collect(args.langs, args.models)
    md = ["# 场景化基准（长句 / 短句 / 噪声 / 中英混说）", "",
          "- 场景分 = 100 × (1 − 主指标错误率)；多个语料先各自计分再等权平均；括号为 95% 置信区间（分层自助法）",
          "- 综合分 = 长句、短句、噪声三项等权平均（噪声 = SNR20 与 SNR10 的平均），任一场景不足 %d 句则不给" % MIN_N,
          f"- ⚠短板：任一场景 < {WEAK_BELOW} 分，说明该模型在某类场景下基本不可用，均值会掩盖它",
          "- ≈ 表示与本语种最佳模型的置信区间重叠，差异不显著，不应据此排名",
          f"- ⚠ 不稳定：空输出率 > {EMPTY_FLAG:.0%} 或跳语种率 > {WRONG_FLAG:.0%}",
          "- 跳语种率取短句 / SNR10 / 截短 1.0s / 2.0s 中的最大值；英文保留率仅中日韩粤混说句", ""]
    for lang, models in res.items():
        md += [f"## {lang}（{LANGS[lang].metric.upper()}）", "",
               "| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |",
               "|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|"]
        ranked = sorted(models.items(), key=lambda kv: -(kv[1]["gate"] if kv[1]["gate"] is not None else -1))
        best_lo = next((m["gate_lo"] for _, m in ranked if m["gate"] is not None), None)
        for key, m in ranked:
            s = m["scenarios"]
            note = []
            if m["gate"] is None:
                note.append("场景不全")
            elif best_lo is not None and m["gate_hi"] >= best_lo and key != ranked[0][0]:
                note.append("≈最佳")
            if m["unstable"]:
                note.append("⚠不稳定")
            if m["weak"]:
                note.append("⚠短板")
            ws = max(m["wrong_script"].values(), default=None)
            ws_txt = "-" if ws is None else f"{ws * 100:.1f}"
            kept = "-" if m["english_kept"] is None else f"{m['english_kept']:.2f}"
            gate = "-" if m["gate"] is None else m["gate"]
            rtf = "-" if m["rtf"] is None else m["rtf"]
            md.append(f"| {MODELS[key].display} | **{gate}** | "
                      f"{fmt(s.get('long'), True)} | {fmt(s.get('short'), True)} | {fmt(s.get('noisy'), True)} | {fmt(s.get('noisy10'))} | "
                      f"{fmt(s.get('noisy20'))} | {fmt(s.get('mixed'))} | {m['empty_rate'] * 100:.1f} | "
                      f"{ws_txt} | {kept} | {rtf} | {' '.join(note)} |")
        md += ["", "各场景的语料明细（分 / 句数）：", ""]
        for key, m in ranked:
            parts = [f"{sn}: " + ", ".join(f"{c} {v['score']:.0f}/{v['n']}" for c, v in sd["corpora"].items())
                     for sn, sd in m["scenarios"].items() if sn in ("long", "short", "noisy10")]
            md.append(f"- {MODELS[key].display}：" + "；".join(parts))
        md.append("")
    MD_OUT.parent.mkdir(parents=True, exist_ok=True)
    MD_OUT.write_text("\n".join(md) + "\n", encoding="utf-8")
    JSON_OUT.write_text(json.dumps(res, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print("report:", MD_OUT)
    print("scores:", JSON_OUT)


# ================================================================ export

def cmd_export(args) -> None:
    res = collect(args.langs, args.models)
    raw = EXPORT.read_bytes().decode("utf-8")
    doc = json.loads(raw)
    langs = doc["languages"]
    changes = []
    for lang, models in res.items():
        for key, m in models.items():
            mi = MODELS[key]
            if not mi.in_app or (lang, key) in NOT_IN_APP or m["gate"] is None:
                continue
            e = langs.get(lang, {}).get(APP_IDS.get(key, mi.repo))
            if e is None:
                e = langs.setdefault(lang, {})[APP_IDS.get(key, mi.repo)] = {"rtf": m["rtf"] or 0.0, "metric": m["metric"]}
            legacy = e.get("legacy_score", e.get("score"))
            before = e.get("score")
            e["legacy_score"] = legacy                      # 旧的 FLEURS 长句分，留作对照
            e["score"] = m["gate"]                           # C++ 只读 score，界面与可用门槛自动改用综合分
            e["scenarios"] = {s: {"score": d["score"], "lo": d["lo"], "hi": d["hi"], "n": d["n"]}
                              for s, d in m["scenarios"].items()}
            e["unstable"] = m["unstable"]
            e["weak"] = m["weak"]
            changes.append((lang, mi.display, before, m["gate"], m["unstable"]))
    print(f"{'语言':12s} {'模型':34s} {'旧分':>6s} {'综合分':>6s} {'旧星':>5s} {'新星':>5s}")
    for lang, name, b, a, unst in sorted(changes):
        rb = f"{sc.rating(b):.1f}" if b is not None else "-"
        flag = f"  ← 跌出可用(<{sc.MIN_USABLE})" if b is not None and sc.rating(b) >= sc.MIN_USABLE > sc.rating(a) else ""
        print(f"{lang:12s} {name[:34]:34s} {b if b is not None else '-':>6} {a:6.1f} {rb:>5s} {sc.rating(a):5.1f}"
              f"{'  ⚠不稳定' if unst else ''}{flag}")
    if not args.write:
        print("\n预演，未写入。确认后加 --write。")
        return
    shutil.copy2(EXPORT, EXPORT.with_suffix(".json.bak"))
    doc["scenario_method"] = {"version": 1, "generated": time.strftime("%Y-%m-%d"),
                              "overall": "mean(long, short, noisy=mean(snr20,snr10))", "note": "score = 综合分；legacy_score = 旧 FLEURS 长句分"}
    EXPORT.write_bytes((json.dumps(doc, ensure_ascii=False, indent=1) + "\n").replace("\n", "\r\n").encode("utf-8"))
    print("written:", EXPORT, "（备份 .json.bak）")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name, fn in (("run", cmd_run), ("report", cmd_report), ("export", cmd_export)):
        p = sub.add_parser(name)
        p.add_argument("--langs", nargs="*", help=f"软件语言名（run 默认 {PILOT}）")
        p.add_argument("--models", nargs="*", help="模型 key（默认该语种全部）")
        p.set_defaults(fn=fn)
        if name == "run":
            p.add_argument("--cap", type=int, default=60, help="每个语料每个场景最多句数")
            p.add_argument("--dry-run", action="store_true")
            p.add_argument("--candidates", action="store_true", help="同时测软件里没有的候选模型")
        if name == "export":
            p.add_argument("--write", action="store_true")
    args = ap.parse_args()
    args.fn(args)


if __name__ == "__main__":
    sys.exit(main())
