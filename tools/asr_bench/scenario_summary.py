# @brief 汇总各来源的场景基准结果为一份 markdown：本机 scenario_scores.json（法/西等）+ results/external/*.md（别处跑的）。
# 用法：先 `scenario_bench.py report` 生成 scenario_scores.json，再 `python scenario_summary.py`。
import json
import sys
from pathlib import Path

import scenario_bench as sb
from langs import LANGS, MODELS

HERE = Path(__file__).parent
OUT = HERE / "results" / "scenario_summary.md"


def local_tables() -> list[str]:
    scores = json.loads(sb.JSON_OUT.read_text(encoding="utf-8")) if sb.JSON_OUT.exists() else {}
    out = []
    for lang, models in scores.items():
        out += [f"## {lang}（{LANGS[lang].metric.upper()}）", "",
                "| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 空% | 跳语种% | RTF | 标记 |",
                "|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|"]
        for key, m in sorted(models.items(), key=lambda kv: -(kv[1]["gate"] or -1)):
            s = m["scenarios"]
            g = lambda n: f"{s[n]['score']:.1f}" if n in s else "-"
            ws = max(m["wrong_script"].values(), default=None)
            flags = " ".join(f for f, on in (("不稳定", m["unstable"]), ("短板", m["weak"])) if on) or "-"
            out.append(f"| {MODELS[key].display} | **{m['gate'] if m['gate'] is not None else '-'}** | {g('long')} | "
                       f"{g('short')} | {g('noisy')} | {g('noisy10')} | {g('noisy20')} | {m['empty_rate'] * 100:.1f} | "
                       f"{'-' if ws is None else f'{ws * 100:.1f}'} | {m['rtf'] if m['rtf'] is not None else '-'} | {flags} |")
        out.append("")
    return out


def main() -> None:
    md = ["# 场景基准汇总", "",
          "综合分 = mean(长句, 短句, 噪声)，噪声 = mean(SNR20, SNR10)；任一场景 < 70 标「短板」，空输出 > 3% 或跳语种 > 5% 标「不稳定」。",
          "不同来源的 sherpa-onnx 版本、机器不同：**分数可横向参考，RTF 不可跨来源比较**。", "",
          "# 来源 A：本机（sherpa-onnx 1.13.4，cap 60，FLEURS + Common Voice 17）", ""]
    md += local_tables()
    for p in sorted((HERE / "results" / "external").glob("*.md")):
        md += [f"# 来源 B：{p.stem}", "", p.read_text(encoding="utf-8"), ""]
    OUT.write_text("\n".join(md) + "\n", encoding="utf-8")
    print("written:", OUT)


if __name__ == "__main__":
    sys.exit(main())
