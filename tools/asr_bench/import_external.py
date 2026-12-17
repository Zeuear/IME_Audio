"""把另一台机器测的场景基准结果（报告表格）并入 resources/model_benchmarks.json。

为什么需要：本机没有对方的逐句 jsonl，`scenario_bench.py export` 只能更新本机测过的模型，
同一语言里会新旧口径混排。本脚本从对方报告的表格读综合分与各场景分，写成与 export 同样的结构，
并加 source 字段标明"来自另一台机器、未在本机复算"。

规则：
- 本机 scenario_raw 里已有同一 (语言, 模型) 的数据时跳过，以本机实测为准（export 会写）。
- 不在软件里 / 在 NOT_IN_APP 里的模型跳过。
- RTF 不动：对方是另一台机器，速度不可比。
- 报告表格没有置信区间，scenarios 里只写 score 和 n。

用法：python import_external.py <报告.md> [--write]   不加 --write 只预演
"""
from __future__ import annotations

import argparse
import json
import re
import shutil
import sys
import time
from pathlib import Path

import scenario_bench as sb
import scenarios as sc

MIXED_N = {"Chinese": 12, "Japanese": 7, "Korean": 14}   # 混说句数：报告表只有分，没有句数


def num(cell: str) -> float | None:
    m = re.search(r"-?\d+(?:\.\d+)?", cell)
    return float(m.group()) if m and cell.strip() != "-" else None


def count(cell: str) -> int | None:
    m = re.search(r"\((\d+)\)", cell)
    return int(m.group(1)) if m else None


def parse(md: str) -> list[dict]:
    rows, lang = [], None
    for line in md.splitlines():
        m = re.match(r"## (\w+)（", line)
        if m:
            lang = m.group(1)
            continue
        if not lang or not re.match(r"\| [12] \|", line):
            continue
        c = [x.strip() for x in line.strip().strip("|").split("|")]
        if len(c) < 14:
            continue
        rows.append({
            "lang": lang, "key": c[1], "score": num(c[2]),
            "long": (num(c[3]), count(c[3])), "short": (num(c[4]), count(c[4])), "noisy": (num(c[5]), count(c[5])),
            "noisy10": num(c[6]), "noisy20": num(c[7]), "mixed": num(c[8]),
            "unstable": "不稳定" in c[11], "weak": "短板" in c[11], "legacy": num(c[12]),
        })
    return rows


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("report", type=Path)
    ap.add_argument("--write", action="store_true")
    args = ap.parse_args()

    rows = parse(args.report.read_text(encoding="utf-8"))
    doc = json.loads(sb.EXPORT.read_bytes().decode("utf-8"))
    langs = doc["languages"]
    source = f"external:{args.report.name}"
    print(f"{'语言':10s} {'模型':34s} {'旧分':>6s} {'综合分':>6s} {'旧星':>5s} {'新星':>5s}")
    done = 0
    for r in rows:
        lang, key = r["lang"], r["key"]
        mi = sb.MODELS.get(key)
        if mi is None or not mi.in_app or (lang, key) in sb.NOT_IN_APP:
            continue
        if (sb.RAW / f"{lang}__{key}.jsonl").exists():
            print(f"{lang:10s} {mi.display[:34]:34s}  本机已有实测，跳过")
            continue
        e = langs.get(lang, {}).get(sb.APP_IDS.get(key, mi.repo))
        if e is None or r["score"] is None:
            print(f"{lang:10s} {mi.display[:34]:34s}  json 里没有这一项，跳过", file=sys.stderr)
            continue
        before = e.get("score")
        e["legacy_score"] = e.get("legacy_score", before)
        e["score"] = r["score"]
        scen = {"long": {"score": r["long"][0], "n": r["long"][1]},
                "short": {"score": r["short"][0], "n": r["short"][1]},
                "noisy": {"score": r["noisy"][0], "n": r["noisy"][1]}}
        for name in ("noisy20", "noisy10"):
            if r[name] is not None:
                scen[name] = {"score": r[name], "n": r["noisy"][1]}
        if r["mixed"] is not None and lang in MIXED_N:
            scen["mixed"] = {"score": r["mixed"], "n": MIXED_N[lang]}
        e["scenarios"] = scen
        e["unstable"], e["weak"] = r["unstable"], r["weak"]
        e["source"] = source
        rb = f"{sc.rating(before):.1f}" if before is not None else "-"
        flag = f"  ← 跌出可用(<{sc.MIN_USABLE})" if before is not None and sc.rating(before) >= sc.MIN_USABLE > sc.rating(r["score"]) else ""
        print(f"{lang:10s} {mi.display[:34]:34s} {before if before is not None else '-':>6} {r['score']:6.1f} {rb:>5s} "
              f"{sc.rating(r['score']):5.1f}{'  ⚠不稳定' if r['unstable'] else ''}{flag}")
        done += 1
    print(f"\n共 {done} 项。")
    if not args.write:
        print("预演，未写入。确认后加 --write。")
        return 0
    shutil.copy2(sb.EXPORT, sb.EXPORT.with_suffix(".json.bak"))
    doc["scenario_method"] = {"version": 1, "generated": time.strftime("%Y-%m-%d"),
                              "overall": "mean(long, short, noisy=mean(snr20,snr10))",
                              "note": "score = 综合分；legacy_score = 旧 FLEURS 长句分；source 标明数据来自其他机器的报告"}
    sb.EXPORT.write_bytes((json.dumps(doc, ensure_ascii=False, indent=1) + "\n").replace("\n", "\r\n").encode("utf-8"))
    print("written:", sb.EXPORT, "（备份 .json.bak）")
    return 0


if __name__ == "__main__":
    sys.exit(main())
