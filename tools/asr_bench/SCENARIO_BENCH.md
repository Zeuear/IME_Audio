# 场景化基准（scenario_bench）交接说明

目的：把"只看 FLEURS 长句"的单一分数，换成 长句 / 短句 / 噪声 / 中英混说 分场景打分，
界面分与可用门槛改用三个场景的**等权平均**（不用任意权重），并标出短板。设计依据见 HF Open ASR Leaderboard（arXiv 2510.06961）：
多数据集、统一归一化、分赛道报告、不合成总分。

## 方法

| 场景 | 数据 | 计分 |
|---|---|---|
| long | 时长 > 3.5s 的自然句（FLEURS + Common Voice） | CER/WER |
| short | 时长 0.8–3.5s 的自然句（主要来自 Common Voice） | CER/WER |
| noisy10 / noisy20（报告里「噪声」= 两者平均） | long+short 各一半，叠加底噪，SNR 10 / 20 dB | CER/WER |
| mixed | 中日韩粤参考文本含英文单词的句子 | CER + 英文保留率 |
| crop1.0 / crop2.0 | long 句从语音起点截 1.0 / 2.0s，无参考 | 只统计空输出、跳语种 |

- 加噪链路：语音压到 -38 dBFS → 按 SNR 叠加（50% 用户真实底噪 `data/noise/user_floor_*.wav`，50% ESC-50 片段）→ 16 bit 量化 → 软件同款峰值归一化。噪声片段由「语料|场景|句 id」哈希决定，断点续跑结果一致。
- 数字句整句排除（读法与写法对不上）；归一化复用 `bench.normalize`。
- 多语料先各自计分再**等权**平均；置信区间 = 分层自助法 1000 次。
- **综合分 = mean(long, short, noisy)**，noisy = mean(noisy20, noisy10)；任一场景 < 20 句则不给。任一场景 < 70 分标「⚠短板」（均值会掩盖单点崩溃，需人工看）。导出时写入 `score`（C++ 零改动），旧分保留为 `legacy_score`。
- 不稳定标记：空输出率 > 3% 或跳语种率 > 5%（短句/SNR10/截短取最大）。目前只标记，不影响 `score`，是否让它影响可用性由用户决定。
- SenseVoice 与软件一致按语言锁定（`langs.create_recognizer` 仍是 auto，仅为兼容旧榜；冒烟：韩语 auto 跳语种 16.7% → 锁定 0%）。

## 文件

- `scenarios.py` 公共工具（语料、加噪、截短、书写系统、自助法）
- `scenario_bench.py` 子命令 `run / report / export`
- `fetch_extra.py` 新增 `cv_zh / cv_en / cv_ja / cv_ko / cv_yue`
- 输出：`results/scenario_raw/<语言>__<模型>.jsonl`（逐句，可续跑）、`results/scenario_leaderboard.md`、`results/scenario_scores.json`

## 执行步骤（试点：Chinese English Japanese Korean）

在 `tools/asr_bench` 下，用 `.venv/Scripts/python.exe`，`export PYTHONIOENCODING=utf-8`。

```bash
# 1. 语料。短句只占 Common Voice 的 ~18%，要凑够每语料 60 句短句需取 400 句
python fetch_extra.py -n 400 --only cv_zh cv_en cv_ja cv_ko
# 2. 预演：看每个 (语言, 模型) 要跑多少条
python scenario_bench.py run --dry-run
# 3. 正式跑。慢模型（omnilingual-1b RTF≈0.5，qwen3/funasr-nano）占绝大部分时间；已完成的条目自动跳过
python scenario_bench.py run --cap 60
# 4. 报告，再预演导出（会列出旧分→综合分、旧星→新星、跌出可用线(<4.0)的模型）
python scenario_bench.py report
python scenario_bench.py export
# 5. 用户确认后才落盘（自动备份 model_benchmarks.json.bak）
python scenario_bench.py export --write
```

## 注意（来自既有踩坑）

- **跑基准时不要编译或做其它 CPU 重活**：RTF 是墙钟时间，会被污染并进入界面速度星级。
- 模型不在 `app/Release/sherpa/models` 时会下载到 `model_cache_scen/`，测完自动删。
- `export --write` 只改已有的 `(语言, repo)` 或新增 in_app 且场景齐全的条目，不会像 `bench.py --score-only` 那样覆盖其它行。`rtf` 沿用原值，缺失才用本次测量。
- 改了 `--cap` 后想完全重来，先删 `results/scenario_raw/` 对应文件（旧条目仍会被计入）。
- 「英文保留率」只对中文/粤语有意义（日韩常把英文音译成假名/谚文，会恒为 0）。
- 没有自录语料：公开集（FLEURS、Common Voice）可能被大模型训练见过，分数偏乐观；报告末尾有各语料明细，两个语料分差大时要警惕。
- 提交由用户决定；本说明与脚本均未提交。
