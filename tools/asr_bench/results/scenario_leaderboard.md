# 场景化基准（长句 / 短句 / 噪声 / 中英混说）

- 场景分 = 100 × (1 − 主指标错误率)；多个语料先各自计分再等权平均；括号为 95% 置信区间（分层自助法）
- 综合分 = 长句、短句、噪声三项等权平均（噪声 = SNR20 与 SNR10 的平均），任一场景不足 20 句则不给
- ⚠短板：任一场景 < 70 分，说明该模型在某类场景下基本不可用，均值会掩盖它
- ≈ 表示与本语种最佳模型的置信区间重叠，差异不显著，不应据此排名
- ⚠ 不稳定：空输出率 > 3% 或跳语种率 > 5%
- 跳语种率取短句 / SNR10 / 截短 1.0s / 2.0s 中的最大值；英文保留率仅中日韩粤混说句

## Cantonese（CER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| FunASR Nano | **92.3** | 93.7 (92–95) | 91.8 (89–95) | 91.3 (90–93) | 89.5 | 93.2 | 87.3 | 0.0 | 5.0 | 0.46 | 0.163 |  |
| SenseVoice 2025-09-09 (WSYue) | **91.3** | 92.7 (91–94) | 90.4 (87–93) | 90.8 (89–92) | 89.1 | 92.4 | 87.7 | 0.2 | 1.2 | 0.00 | 0.032 | ≈最佳 |
| WeNetSpeech-Yue CTC | **90.8** | 92.7 (91–94) | 91.5 (88–94) | 88.2 (87–90) | 85.5 | 91.0 | 86.1 | 0.4 | 1.2 | 0.00 | 0.02 | ≈最佳 |
| SenseVoice Funasr-Nano | **88.1** | 89.6 (88–91) | 88.8 (85–92) | 85.8 (84–87) | 83.8 | 87.7 | 83.9 | 0.2 | 5.0 | 0.09 | 0.03 |  |
| Omnilingual 1B | **74.4** | 80.0 (75–83) | 80.3 (72–87) | 63.0 (57–69) | 54.1 | 71.8 | 77.2 | 0.8 | 23.8 | 0.27 | 0.252 | ⚠不稳定 ⚠短板 |

各场景的语料明细（分 / 句数）：

- FunASR Nano：long: yue_hant_hk 94/60, cv_yue 93/60；noisy10: yue_hant_hk 93/30, cv_yue 86/60；short: cv_yue 92/60
- SenseVoice 2025-09-09 (WSYue)：long: yue_hant_hk 94/60, cv_yue 91/60；noisy10: yue_hant_hk 92/30, cv_yue 87/60；short: cv_yue 90/60
- WeNetSpeech-Yue CTC：long: yue_hant_hk 92/60, cv_yue 94/60；noisy10: yue_hant_hk 88/30, cv_yue 83/60；short: cv_yue 92/60
- SenseVoice Funasr-Nano：long: yue_hant_hk 90/60, cv_yue 90/60；noisy10: yue_hant_hk 87/30, cv_yue 80/60；short: cv_yue 89/60
- Omnilingual 1B：long: yue_hant_hk 79/60, cv_yue 81/60；noisy10: yue_hant_hk 76/30, cv_yue 32/60；short: cv_yue 80/60

## Chinese（CER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Qwen3-ASR 0.6B | **91.1** | 93.2 (91–95) | 88.0 (80–94) | 92.2 (90–94) | 90.9 | 93.6 | 71.7 | 1.2 | 2.5 | 0.07 | 0.295 |  |
| Zipformer CTC zh | **90.7** | 92.1 (90–94) | 89.1 (82–95) | 90.9 (89–93) | 89.5 | 92.3 | 70.5 | 1.8 | 0.0 | 0.00 | 0.036 | ≈最佳 |
| Omnilingual 1B | **78.7** | 82.2 (80–85) | 75.0 (66–83) | 78.8 (76–82) | 76.6 | 81.0 | 66.8 | 1.2 | 1.2 | 0.07 | 0.27 |  |
| Cohere Transcribe 2B | **71.6** | 70.1 (65–75) | 73.4 (64–81) | 71.2 (67–75) | 68.9 | 73.6 | 41.1 | 1.8 | 0.0 | 0.14 | 0.674 |  |

各场景的语料明细（分 / 句数）：

- Qwen3-ASR 0.6B：long: cmn_hans_cn 93/60, cv_zh 93/60；noisy10: cmn_hans_cn 93/30, cv_zh 89/60；short: cv_zh 88/30
- Zipformer CTC zh：long: cmn_hans_cn 93/60, cv_zh 91/60；noisy10: cmn_hans_cn 92/30, cv_zh 87/60；short: cv_zh 89/30
- Omnilingual 1B：long: cmn_hans_cn 87/60, cv_zh 78/60；noisy10: cmn_hans_cn 84/30, cv_zh 69/60；short: cv_zh 75/30
- Cohere Transcribe 2B：long: cmn_hans_cn 68/60, cv_zh 73/60；noisy10: cmn_hans_cn 71/30, cv_zh 67/60；short: cv_zh 73/30

## Dutch（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Cohere Transcribe 2 Nano | **-** | 92.3 (90–95) | - | 90.9 (89–93) | 89.3 | 92.5 | - | 1.5 | 0.0 | - | 0.102 | 场景不全 |
| Cohere Transcribe 2 Nano (int4) | **-** | 92.0 (90–94) | - | 90.7 (88–93) | 89.5 | 91.9 | - | 1.5 | 0.0 | - | 0.15 | 场景不全 |

各场景的语料明细（分 / 句数）：

- Cohere Transcribe 2 Nano：long: nl_nl 92/60；noisy10: nl_nl 89/30
- Cohere Transcribe 2 Nano (int4)：long: nl_nl 92/60；noisy10: nl_nl 90/30

## English（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Cohere Transcribe 2 Nano | **93.6** | 94.8 (93–96) | 93.4 (89–97) | 92.5 (91–94) | 91.6 | 93.5 | - | 1.0 | 0.0 | - | 0.073 |  |
| Cohere Transcribe 2 Nano (int4) | **93.3** | 95.4 (94–97) | 92.3 (87–96) | 92.3 (90–94) | 91.3 | 93.4 | - | 1.1 | 0.0 | - | 0.282 | ≈最佳 |
| Cohere Transcribe 2B | **92.3** | 95.2 (94–97) | 90.9 (84–96) | 90.7 (88–93) | 88.7 | 92.7 | - | 0.0 | 0.0 | - | 0.312 | ≈最佳 |
| Whisper small.en | **87.0** | 89.9 (87–93) | 86.6 (81–92) | 84.6 (82–87) | 79.0 | 90.2 | - | 0.0 | 0.0 | - | 0.578 |  |
| Paraformer en | **82.0** | 87.9 (85–90) | 80.3 (74–87) | 77.8 (75–80) | 72.7 | 82.9 | - | 0.2 | 0.0 | - | 0.029 |  |
| Omnilingual 1B | **77.9** | 86.1 (83–89) | 78.1 (71–85) | 69.5 (65–73) | 62.8 | 76.2 | - | 11.0 | 30.0 | - | 0.342 | ⚠不稳定 ⚠短板 |

各场景的语料明细（分 / 句数）：

- Cohere Transcribe 2 Nano：long: en_us 96/60, cv_en 94/60；noisy10: en_us 94/30, cv_en 89/60；short: cv_en 93/60
- Cohere Transcribe 2 Nano (int4)：long: en_us 96/60, cv_en 95/60；noisy10: en_us 94/30, cv_en 88/60；short: cv_en 92/60
- Cohere Transcribe 2B：long: en_us 95/60, cv_en 95/60；noisy10: en_us 94/30, cv_en 84/60；short: cv_en 91/60
- Whisper small.en：long: en_us 95/60, cv_en 85/60；noisy10: en_us 85/30, cv_en 73/60；short: cv_en 87/60
- Paraformer en：long: en_us 90/60, cv_en 86/60；noisy10: en_us 76/30, cv_en 69/60；short: cv_en 80/60
- Omnilingual 1B：long: en_us 89/60, cv_en 83/60；noisy10: en_us 73/30, cv_en 52/60；short: cv_en 78/60

## French（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Cohere Transcribe 2 Nano (int4) | **93.4** | 94.5 (93–96) | 94.8 (92–97) | 90.8 (89–93) | 88.4 | 93.2 | - | 0.6 | 0.0 | - | 0.326 |  |
| Cohere Transcribe 2 Nano | **93.3** | 94.5 (93–96) | 94.2 (91–97) | 91.1 (89–93) | 88.9 | 93.3 | - | 0.6 | 0.0 | - | 0.059 | ≈最佳 |
| Cohere Transcribe 2B | **93.2** | 95.6 (95–96) | 92.9 (88–97) | 91.2 (89–93) | 87.0 | 95.3 | - | 0.0 | 0.0 | - | 0.225 | ≈最佳 |
| NeMo FastConformer 10-lang | **87.6** | 92.3 (90–94) | 90.6 (86–95) | 79.9 (76–83) | 72.3 | 87.5 | - | 1.5 | 6.2 | - | 0.035 | ⚠不稳定 |
| Omnilingual 1B | **86.5** | 90.0 (88–92) | 89.6 (86–93) | 79.9 (76–83) | 74.8 | 85.1 | - | 5.4 | 25.0 | - | 0.549 | ⚠不稳定 |
| Parakeet TDT 0.6B v3 | **85.9** | 93.4 (92–95) | 88.6 (82–94) | 75.8 (71–80) | 66.9 | 84.6 | - | 3.1 | 0.0 | - | 0.105 | ⚠不稳定 |
| Omnilingual 300M | **73.5** | 80.4 (77–83) | 79.9 (74–86) | 60.1 (56–64) | 50.8 | 69.4 | - | 3.1 | 46.2 | - | 0.149 | ⚠不稳定 ⚠短板 |
| Whisper base | **53.9** | 67.5 (63–72) | 53.9 (42–64) | 40.2 (34–46) | 29.0 | 51.4 | - | 0.0 | 11.7 | - | 0.203 | ⚠不稳定 ⚠短板 |

各场景的语料明细（分 / 句数）：

- Cohere Transcribe 2 Nano (int4)：long: fr_fr 93/60, cv_fr 96/60；noisy10: fr_fr 85/30, cv_fr 92/60；short: cv_fr 95/60
- Cohere Transcribe 2 Nano：long: fr_fr 93/60, cv_fr 96/60；noisy10: fr_fr 86/30, cv_fr 92/60；short: cv_fr 94/60
- Cohere Transcribe 2B：long: fr_fr 93/60, cv_fr 98/60；noisy10: fr_fr 82/30, cv_fr 92/60；short: cv_fr 93/60
- NeMo FastConformer 10-lang：long: fr_fr 91/60, cv_fr 94/60；noisy10: fr_fr 66/30, cv_fr 79/60；short: cv_fr 91/60
- Omnilingual 1B：long: fr_fr 90/60, cv_fr 90/60；noisy10: fr_fr 73/30, cv_fr 77/60；short: cv_fr 90/60
- Parakeet TDT 0.6B v3：long: fr_fr 92/60, cv_fr 95/60；noisy10: fr_fr 58/30, cv_fr 75/60；short: cv_fr 89/60
- Omnilingual 300M：long: fr_fr 80/60, cv_fr 81/60；noisy10: fr_fr 44/30, cv_fr 58/60；short: cv_fr 80/60
- Whisper base：long: fr_fr 67/60, cv_fr 68/60；noisy10: fr_fr 17/30, cv_fr 41/60；short: cv_fr 54/60

## German（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Cohere Transcribe 2 Nano | **93.6** | 95.9 (94–97) | 93.8 (90–97) | 91.0 (89–93) | 87.7 | 94.2 | - | 0.2 | 0.0 | - | 0.111 |  |
| Cohere Transcribe 2 Nano (int4) | **93.2** | 95.9 (94–97) | 92.8 (89–96) | 91.0 (88–93) | 87.2 | 94.8 | - | 0.2 | 0.0 | - | 0.31 | ≈最佳 |
| Cohere Transcribe 2B | **93.1** | 94.9 (93–96) | 93.5 (89–97) | 91.0 (89–93) | 87.8 | 94.3 | - | 0.0 | 0.0 | - | 0.311 | ≈最佳 |
| NeMo FastConformer RNNT de | **88.1** | 94.2 (92–96) | 86.3 (79–92) | 83.7 (81–86) | 76.7 | 90.6 | - | 1.1 | 0.0 | - | 0.038 |  |
| NeMo FastConformer CTC de | **86.4** | 91.5 (89–94) | 87.3 (80–93) | 80.4 (77–84) | 71.8 | 89.1 | - | 1.0 | 0.0 | - | 0.023 |  |
| NeMo FastConformer 10-lang | **84.0** | 92.0 (90–94) | 83.1 (75–90) | 77.0 (73–80) | 68.1 | 85.9 | - | 1.0 | 15.0 | - | 0.023 | ⚠不稳定 |
| Omnilingual 1B | **82.8** | 91.0 (89–93) | 79.2 (71–86) | 78.1 (75–81) | 73.2 | 83.0 | - | 0.2 | 31.2 | - | 0.288 | ⚠不稳定 |
| Parakeet TDT 0.6B v3 | **79.8** | 91.3 (88–94) | 79.5 (70–88) | 68.5 (63–74) | 53.0 | 83.9 | - | 4.6 | 1.2 | - | 0.073 | ⚠不稳定 ⚠短板 |
| Omnilingual 300M | **68.8** | 82.4 (80–85) | 65.5 (56–74) | 58.6 (55–62) | 50.1 | 67.1 | - | 1.1 | 32.5 | - | 0.117 | ⚠不稳定 ⚠短板 |
| Whisper base | **56.9** | 75.6 (72–79) | 48.2 (37–59) | 46.8 (42–52) | 32.9 | 60.7 | - | 0.0 | 11.2 | - | 0.093 | ⚠不稳定 ⚠短板 |

各场景的语料明细（分 / 句数）：

- Cohere Transcribe 2 Nano：long: de_de 96/60, cv_de 96/60；noisy10: de_de 89/30, cv_de 86/60；short: cv_de 94/60
- Cohere Transcribe 2 Nano (int4)：long: de_de 96/60, cv_de 96/60；noisy10: de_de 89/30, cv_de 85/60；short: cv_de 93/60
- Cohere Transcribe 2B：long: de_de 95/60, cv_de 95/60；noisy10: de_de 90/30, cv_de 86/60；short: cv_de 94/60
- NeMo FastConformer RNNT de：long: de_de 95/60, cv_de 93/60；noisy10: de_de 76/30, cv_de 78/60；short: cv_de 86/60
- NeMo FastConformer CTC de：long: de_de 93/60, cv_de 90/60；noisy10: de_de 70/30, cv_de 73/60；short: cv_de 87/60
- NeMo FastConformer 10-lang：long: de_de 94/60, cv_de 90/60；noisy10: de_de 72/30, cv_de 65/60；short: cv_de 83/60
- Omnilingual 1B：long: de_de 93/60, cv_de 89/60；noisy10: de_de 82/30, cv_de 64/60；short: cv_de 79/60
- Parakeet TDT 0.6B v3：long: de_de 92/60, cv_de 90/60；noisy10: de_de 44/30, cv_de 61/60；short: cv_de 80/60
- Omnilingual 300M：long: de_de 84/60, cv_de 81/60；noisy10: de_de 54/30, cv_de 46/60；short: cv_de 66/60
- Whisper base：long: de_de 78/60, cv_de 74/60；noisy10: de_de 23/30, cv_de 42/60；short: cv_de 48/60

## Haitian Creole（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Whisper small ht (misterkissi) | **80.0** | 82.7 (80–86) | 86.8 (80–93) | 70.5 (68–73) | 65.9 | 75.0 | - | 0.0 | - | - | 0.46 |  |
| Whisper medium ht (phatjmo) | **74.4** | 83.4 (80–87) | 66.3 (60–72) | 73.6 (70–77) | 68.9 | 78.3 | - | 0.0 | - | - | 1.464 | ⚠短板 |
| Whisper small ht (ZeeshanGeoPk) | **73.4** | 76.5 (72–81) | 78.8 (69–91) | 64.9 (62–68) | 59.1 | 70.7 | - | 0.0 | - | - | 0.408 | ≈最佳 ⚠短板 |
| Omnilingual 1B v2 | **63.0** | 70.2 (63–77) | 61.6 (54–71) | 57.1 (53–61) | 51.3 | 62.9 | - | 0.6 | - | - | 0.379 | ⚠短板 |
| Omnilingual 1B | **62.4** | 72.4 (67–78) | 51.2 (27–70) | 63.5 (60–67) | 59.8 | 67.2 | - | 1.7 | - | - | 0.624 | ⚠短板 |
| Omnilingual 300M | **58.1** | 63.7 (59–69) | 58.9 (51–66) | 51.7 (48–55) | 45.6 | 57.7 | - | 2.8 | - | - | 0.263 | ⚠短板 |
| Whisper base | **0.0** | 0.0 (0–1) | 0.0 (0–0) | 0.0 (0–0) | 0.0 | 0.0 | - | 0.0 | - | - | 0.2 | ⚠短板 |

各场景的语料明细（分 / 句数）：

- Whisper small ht (misterkissi)：long: cmu_ht 95/60, cmu_ht_short 93/17, zilora_ht 60/30；short: cmu_ht 100/2, cmu_ht_short 74/30；noisy10: cmu_ht 87/32, cmu_ht_short 57/47, zilora_ht 53/30
- Whisper medium ht (phatjmo)：long: cmu_ht 93/60, cmu_ht_short 90/17, zilora_ht 67/30；short: cmu_ht 58/2, cmu_ht_short 74/30；noisy10: cmu_ht 87/32, cmu_ht_short 60/47, zilora_ht 59/30
- Whisper small ht (ZeeshanGeoPk)：long: cmu_ht 86/60, cmu_ht_short 87/17, zilora_ht 56/30；short: cmu_ht 83/2, cmu_ht_short 74/30；noisy10: cmu_ht 79/32, cmu_ht_short 56/47, zilora_ht 42/30
- Omnilingual 1B v2：long: cmu_ht 78/60, cmu_ht_short 68/17, zilora_ht 65/30；short: cmu_ht 92/2, cmu_ht_short 32/30；noisy10: cmu_ht 68/32, cmu_ht_short 23/47, zilora_ht 63/30
- Omnilingual 1B：long: cmu_ht 77/60, cmu_ht_short 61/17, zilora_ht 79/30；short: cmu_ht 58/2, cmu_ht_short 44/30；noisy10: cmu_ht 69/32, cmu_ht_short 38/47, zilora_ht 72/30
- Omnilingual 300M：long: cmu_ht 72/60, cmu_ht_short 57/17, zilora_ht 62/30；short: cmu_ht 83/2, cmu_ht_short 35/30；noisy10: cmu_ht 62/32, cmu_ht_short 20/47, zilora_ht 54/30
- Whisper base：long: cmu_ht 0/60, cmu_ht_short 0/17, zilora_ht 0/30；short: cmu_ht 0/2, cmu_ht_short 0/30；noisy10: cmu_ht 0/32, cmu_ht_short 0/47, zilora_ht 0/30

## Hindi（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| IndicConformer multi hi | **85.5** | 88.6 (86–91) | 83.9 (79–88) | 84.0 (82–86) | 80.0 | 87.9 | - | 0.0 | - | - | 0.039 |  |
| IndicConformer 600M CTC hi | **84.7** | 86.4 (83–89) | 85.0 (80–89) | 82.7 (80–85) | 78.9 | 86.4 | - | 0.6 | - | - | 0.068 | ≈最佳 |
| IndicConformer large hi | **83.6** | 87.4 (84–90) | 81.8 (77–87) | 81.7 (80–84) | 76.8 | 86.5 | - | 3.1 | - | - | 0.058 | ≈最佳 ⚠不稳定 |
| Omnilingual 1B | **39.2** | 61.4 (56–67) | 28.3 (18–39) | 28.0 (22–34) | 28.0 | 28.0 | - | 0.8 | - | - | 0.267 | ⚠短板 |

各场景的语料明细（分 / 句数）：

- IndicConformer multi hi：long: hi_in 88/60, cv_hi 89/60；noisy10: hi_in 83/30, cv_hi 77/60；short: cv_hi 84/60
- IndicConformer 600M CTC hi：long: hi_in 86/60, cv_hi 86/60；noisy10: hi_in 82/30, cv_hi 75/60；short: cv_hi 85/60
- IndicConformer large hi：long: hi_in 88/60, cv_hi 87/60；noisy10: hi_in 80/30, cv_hi 73/60；short: cv_hi 82/60
- Omnilingual 1B：long: hi_in 81/60, cv_hi 42/60；noisy10: hi_in 39/30, cv_hi 17/60；short: cv_hi 28/60

## Italian（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Cohere Transcribe 2 Nano | **95.9** | 97.4 (96–98) | 96.0 (93–99) | 94.3 (92–96) | 93.2 | 95.4 | - | 1.0 | 0.0 | - | 0.107 |  |
| Cohere Transcribe 2 Nano (int4) | **95.7** | 97.4 (96–98) | 95.6 (92–98) | 94.2 (92–96) | 93.2 | 95.3 | - | 0.8 | 0.0 | - | 0.306 | ≈最佳 |
| Cohere Transcribe 2B | **94.8** | 97.3 (96–98) | 94.1 (89–98) | 93.0 (91–95) | 91.5 | 94.5 | - | 0.0 | 1.2 | - | 0.221 | ≈最佳 |
| NeMo FastConformer 10-lang | **89.4** | 93.6 (92–95) | 89.4 (85–94) | 85.1 (82–88) | 81.1 | 89.1 | - | 6.9 | 5.6 | - | 0.042 | ⚠不稳定 |
| Parakeet TDT 0.6B v3 | **89.0** | 95.2 (94–96) | 87.5 (77–96) | 84.2 (80–88) | 79.1 | 89.3 | - | 8.5 | 0.0 | - | 0.116 | ⚠不稳定 |
| Omnilingual 1B | **88.4** | 93.0 (91–95) | 88.3 (82–94) | 83.8 (80–87) | 78.6 | 89.0 | - | 3.3 | 25.0 | - | 0.543 | ⚠不稳定 |
| Qwen3-ASR 0.6B | **83.5** | 89.1 (86–91) | 80.2 (73–87) | 81.2 (77–85) | 77.9 | 84.5 | - | 1.7 | 7.5 | - | 0.442 | ⚠不稳定 |
| Omnilingual 300M | **77.4** | 86.8 (85–89) | 75.1 (68–82) | 70.2 (67–74) | 65.3 | 75.2 | - | 1.5 | 42.5 | - | 0.142 | ⚠不稳定 |
| Whisper base | **58.1** | 74.2 (71–78) | 49.1 (38–60) | 51.0 (45–57) | 41.1 | 61.0 | - | 0.0 | 6.7 | - | 0.092 | ⚠不稳定 ⚠短板 |

各场景的语料明细（分 / 句数）：

- Cohere Transcribe 2 Nano：long: it_it 98/60, cv_it 97/60；noisy10: it_it 98/30, cv_it 89/60；short: cv_it 96/60
- Cohere Transcribe 2 Nano (int4)：long: it_it 98/60, cv_it 97/60；noisy10: it_it 97/30, cv_it 89/60；short: cv_it 96/60
- Cohere Transcribe 2B：long: it_it 97/60, cv_it 98/60；noisy10: it_it 94/30, cv_it 89/60；short: cv_it 94/60
- NeMo FastConformer 10-lang：long: it_it 93/60, cv_it 94/60；noisy10: it_it 89/30, cv_it 73/60；short: cv_it 89/60
- Parakeet TDT 0.6B v3：long: it_it 95/60, cv_it 95/60；noisy10: it_it 92/30, cv_it 66/60；short: cv_it 88/60
- Omnilingual 1B：long: it_it 94/60, cv_it 92/60；noisy10: it_it 89/30, cv_it 68/60；short: cv_it 88/60
- Qwen3-ASR 0.6B：long: it_it 92/60, cv_it 87/60；noisy10: it_it 87/30, cv_it 69/60；short: cv_it 80/60
- Omnilingual 300M：long: it_it 89/60, cv_it 84/60；noisy10: it_it 80/30, cv_it 51/60；short: cv_it 75/60
- Whisper base：long: it_it 79/60, cv_it 69/60；noisy10: it_it 60/30, cv_it 22/60；short: cv_it 49/60

## Japanese（CER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Cohere Transcribe 2B | **90.1** | 89.4 (86–93) | 91.9 (88–95) | 89.0 (86–91) | 88.7 | 89.3 | 85.4 | 0.0 | 2.5 | 0.46 | 0.218 |  |
| ReazonSpeech k2 v2 | **87.8** | 91.5 (89–94) | 84.3 (79–90) | 87.5 (84–90) | 86.7 | 88.2 | 89.9 | 0.0 | 2.5 | 0.54 | 0.043 | ≈最佳 |
| Omnilingual 1B | **69.6** | 79.0 (72–84) | 56.7 (42–69) | 73.1 (69–77) | 69.9 | 76.2 | 74.2 | 6.1 | 36.2 | 0.31 | 0.255 | ⚠不稳定 ⚠短板 |

各场景的语料明细（分 / 句数）：

- Cohere Transcribe 2B：long: ja_jp 88/60, cv_ja 91/60；noisy10: ja_jp 92/30, cv_ja 86/60；short: cv_ja 92/55
- ReazonSpeech k2 v2：long: ja_jp 92/60, cv_ja 91/60；noisy10: ja_jp 89/30, cv_ja 84/60；short: cv_ja 84/55
- Omnilingual 1B：long: ja_jp 84/60, cv_ja 74/60；noisy10: ja_jp 80/30, cv_ja 59/60；short: cv_ja 57/55

## Korean（CER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Cohere Transcribe 2 Nano | **90.7** | 94.0 (93–95) | 87.6 (84–91) | 90.6 (89–92) | 88.4 | 92.7 | 85.6 | 0.2 | 1.2 | 0.20 | 0.095 |  |
| Cohere Transcribe 2 Nano (int4) | **90.4** | 94.0 (93–95) | 87.0 (83–91) | 90.3 (89–92) | 88.1 | 92.5 | 85.6 | 0.2 | 1.2 | 0.20 | 0.139 | ≈最佳 |
| Cohere Transcribe 2B | **88.7** | 91.9 (90–94) | 87.6 (83–92) | 86.5 (84–89) | 83.0 | 90.1 | 81.9 | 0.0 | 2.2 | 0.20 | 0.255 | ≈最佳 |
| Omnilingual 1B | **84.3** | 88.7 (87–90) | 83.0 (79–87) | 81.3 (79–83) | 76.6 | 86.1 | 81.5 | 0.8 | 31.2 | 0.15 | 0.348 | ⚠不稳定 |

各场景的语料明细（分 / 句数）：

- Cohere Transcribe 2 Nano：long: ko_kr 97/60, cv_ko 91/60；noisy10: ko_kr 95/30, cv_ko 81/60；short: cv_ko 88/60
- Cohere Transcribe 2 Nano (int4)：long: ko_kr 97/60, cv_ko 91/60；noisy10: ko_kr 95/30, cv_ko 81/60；short: cv_ko 87/60
- Cohere Transcribe 2B：long: ko_kr 94/60, cv_ko 90/60；noisy10: ko_kr 92/30, cv_ko 74/60；short: cv_ko 88/60
- Omnilingual 1B：long: ko_kr 92/60, cv_ko 85/60；noisy10: ko_kr 90/30, cv_ko 64/60；short: cv_ko 83/60

## Nepali（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Indic Canary ne | **76.3** | 78.5 (75–82) | 74.1 (67–81) | 76.4 (74–79) | 74.8 | 78.0 | - | 0.0 | - | - | 0.21 |  |
| IndicConformer 600M CTC ne | **68.1** | 74.0 (71–78) | 63.3 (56–71) | 67.0 (63–71) | 62.6 | 71.5 | - | 0.0 | - | - | 0.06 | ⚠短板 |

各场景的语料明细（分 / 句数）：

- Indic Canary ne：long: ne_np 80/60, cv_ne 78/60；noisy10: ne_np 75/30, cv_ne 75/60；short: cv_ne 74/60
- IndicConformer 600M CTC ne：long: ne_np 75/60, cv_ne 73/60；noisy10: ne_np 64/30, cv_ne 61/60；short: cv_ne 63/60

## Portuguese（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Cohere Transcribe 2 Nano | **94.6** | 97.7 (97–98) | 91.5 (86–96) | 94.6 (92–96) | 92.9 | 96.2 | - | 0.0 | 0.0 | - | 0.095 |  |
| Cohere Transcribe 2 Nano (int4) | **94.2** | 97.4 (96–98) | 90.4 (84–96) | 94.7 (93–96) | 93.2 | 96.2 | - | 0.0 | 0.0 | - | 0.082 | ≈最佳 |
| Cohere Transcribe 2B | **93.6** | 97.0 (96–98) | 90.0 (82–96) | 93.8 (92–96) | 91.5 | 96.0 | - | 0.0 | 0.0 | - | 0.262 | ≈最佳 |
| NeMo FastConformer RNNT pt | **91.5** | 94.8 (94–96) | 89.7 (84–95) | 89.9 (88–92) | 87.6 | 92.2 | - | 0.2 | 0.0 | - | 0.043 | ≈最佳 |
| NeMo FastConformer CTC pt | **90.0** | 94.3 (93–96) | 87.5 (81–93) | 88.3 (86–91) | 85.1 | 91.6 | - | 0.6 | 0.0 | - | 0.039 |  |
| Parakeet TDT 0.6B v3 | **87.8** | 94.4 (93–96) | 84.3 (76–91) | 84.6 (81–88) | 81.2 | 88.0 | - | 2.7 | 0.0 | - | 0.118 |  |
| Omnilingual 1B | **85.3** | 92.7 (90–94) | 82.6 (74–90) | 80.5 (77–83) | 75.2 | 85.8 | - | 5.4 | 38.8 | - | 0.424 | ⚠不稳定 |
| Omnilingual 300M | **72.8** | 84.5 (82–87) | 66.5 (57–76) | 67.5 (64–71) | 61.0 | 73.9 | - | 2.9 | 50.0 | - | 0.172 | ⚠不稳定 ⚠短板 |
| Whisper base | **65.4** | 77.8 (73–82) | 58.7 (45–72) | 59.7 (54–65) | 53.6 | 65.8 | - | 0.0 | 13.8 | - | 0.15 | ⚠不稳定 ⚠短板 |

各场景的语料明细（分 / 句数）：

- Cohere Transcribe 2 Nano：long: pt_br 97/60, cv_pt 99/60；noisy10: pt_br 93/30, cv_pt 92/60；short: cv_pt 92/60
- Cohere Transcribe 2 Nano (int4)：long: pt_br 97/60, cv_pt 98/60；noisy10: pt_br 94/30, cv_pt 92/60；short: cv_pt 90/60
- Cohere Transcribe 2B：long: pt_br 95/60, cv_pt 99/60；noisy10: pt_br 92/30, cv_pt 91/60；short: cv_pt 90/60
- NeMo FastConformer RNNT pt：long: pt_br 93/60, cv_pt 97/60；noisy10: pt_br 89/30, cv_pt 86/60；short: cv_pt 90/60
- NeMo FastConformer CTC pt：long: pt_br 93/60, cv_pt 96/60；noisy10: pt_br 88/30, cv_pt 82/60；short: cv_pt 88/60
- Parakeet TDT 0.6B v3：long: pt_br 94/60, cv_pt 95/60；noisy10: pt_br 88/30, cv_pt 75/60；short: cv_pt 84/60
- Omnilingual 1B：long: pt_br 92/60, cv_pt 93/60；noisy10: pt_br 85/30, cv_pt 65/60；short: cv_pt 83/60
- Omnilingual 300M：long: pt_br 85/60, cv_pt 84/60；noisy10: pt_br 75/30, cv_pt 46/60；short: cv_pt 66/60
- Whisper base：long: pt_br 84/60, cv_pt 71/60；noisy10: pt_br 72/30, cv_pt 35/60；short: cv_pt 59/60

## Russian（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| GigaAM v2 RNNT | **95.3** | 96.0 (94–97) | 96.0 (92–99) | 93.8 (92–95) | 92.3 | 95.4 | - | 2.0 | 0.0 | - | 0.137 |  |
| GigaAM v3 RNNT | **94.7** | 96.7 (95–98) | 94.0 (89–98) | 93.5 (92–95) | 91.6 | 95.5 | - | 1.8 | 0.0 | - | 0.099 | ≈最佳 |
| GigaAM v2 CTC | **94.4** | 95.8 (94–97) | 95.0 (91–99) | 92.5 (91–94) | 90.8 | 94.2 | - | 1.8 | 0.0 | - | 0.11 | ≈最佳 |
| GigaAM v3 CTC | **94.3** | 96.1 (95–97) | 94.0 (89–98) | 92.8 (91–95) | 90.6 | 95.0 | - | 1.4 | 0.0 | - | 0.065 | ≈最佳 |
| GigaAM v3 RNNT (punct) | **93.8** | 95.3 (94–97) | 94.0 (90–97) | 92.0 (90–94) | 90.2 | 93.7 | - | 1.8 | 0.0 | - | 0.08 | ≈最佳 |
| GigaAM v1 RNNT | **93.5** | 96.8 (96–98) | 96.0 (91–100) | 87.6 (84–92) | 82.8 | 92.4 | - | 4.7 | 0.0 | - | 0.143 | ≈最佳 ⚠不稳定 |
| GigaAM v1 CTC | **92.5** | 95.9 (94–97) | 92.5 (86–98) | 89.0 (86–91) | 84.7 | 93.3 | - | 2.4 | 0.0 | - | 0.117 | ≈最佳 |
| Vosk ru | **88.9** | 91.6 (89–94) | 91.0 (86–95) | 84.2 (81–87) | 81.4 | 86.9 | - | 0.6 | 0.0 | - | 0.023 |  |
| Parakeet TDT 0.6B v3 | **82.8** | 90.6 (88–93) | 81.6 (71–90) | 76.2 (72–80) | 70.0 | 82.4 | - | 4.9 | 20.0 | - | 0.103 | ⚠不稳定 |
| Omnilingual 1B | **78.6** | 88.8 (86–91) | 74.6 (65–83) | 72.3 (68–76) | 66.5 | 78.2 | - | 1.8 | 23.8 | - | 0.337 | ⚠不稳定 |
| NeMo FastConformer 10-lang | **76.6** | 87.4 (83–91) | 64.2 (54–74) | 78.3 (75–82) | 72.1 | 84.5 | - | 2.0 | 7.8 | - | 0.022 | ⚠不稳定 ⚠短板 |

各场景的语料明细（分 / 句数）：

- GigaAM v2 RNNT：long: ru_ru 95/60, cv_ru 97/60；noisy10: ru_ru 92/30, cv_ru 92/60；short: cv_ru 96/51
- GigaAM v3 RNNT：long: ru_ru 96/60, cv_ru 97/60；noisy10: ru_ru 92/30, cv_ru 91/60；short: cv_ru 94/51
- GigaAM v2 CTC：long: ru_ru 95/60, cv_ru 96/60；noisy10: ru_ru 92/30, cv_ru 89/60；short: cv_ru 95/51
- GigaAM v3 CTC：long: ru_ru 95/60, cv_ru 97/60；noisy10: ru_ru 91/30, cv_ru 90/60；short: cv_ru 94/51
- GigaAM v3 RNNT (punct)：long: ru_ru 96/60, cv_ru 95/60；noisy10: ru_ru 92/30, cv_ru 88/60；short: cv_ru 94/51
- GigaAM v1 RNNT：long: ru_ru 94/60, cv_ru 99/60；noisy10: ru_ru 84/30, cv_ru 81/60；short: cv_ru 96/51
- GigaAM v1 CTC：long: ru_ru 93/60, cv_ru 98/60；noisy10: ru_ru 88/30, cv_ru 82/60；short: cv_ru 92/51
- Vosk ru：long: ru_ru 94/60, cv_ru 89/60；noisy10: ru_ru 85/30, cv_ru 77/60；short: cv_ru 91/51
- Parakeet TDT 0.6B v3：long: ru_ru 93/60, cv_ru 88/60；noisy10: ru_ru 78/30, cv_ru 62/60；short: cv_ru 82/51
- Omnilingual 1B：long: ru_ru 90/60, cv_ru 88/60；noisy10: ru_ru 79/30, cv_ru 54/60；short: cv_ru 75/51
- NeMo FastConformer 10-lang：long: ru_ru 89/60, cv_ru 86/60；noisy10: ru_ru 75/30, cv_ru 70/60；short: cv_ru 64/51

## Spanish（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Cohere Transcribe 2B | **93.4** | 96.2 (94–98) | 92.1 (87–96) | 91.8 (90–94) | 89.6 | 94.0 | - | 0.0 | 0.0 | - | 0.183 |  |
| Cohere Transcribe 2 Nano (int4) | **92.2** | 95.9 (94–97) | 89.6 (85–94) | 91.2 (89–93) | 90.2 | 92.3 | - | 0.4 | 0.0 | - | 0.081 | ≈最佳 |
| Cohere Transcribe 2 Nano | **92.1** | 95.9 (94–97) | 88.8 (84–94) | 91.5 (90–93) | 90.5 | 92.5 | - | 0.4 | 0.0 | - | 0.093 | ≈最佳 |
| NeMo FastConformer CTC es | **89.2** | 91.8 (90–94) | 88.8 (83–94) | 86.9 (84–89) | 84.9 | 88.9 | - | 0.2 | 0.0 | - | 0.022 |  |
| Parakeet TDT 0.6B v3 | **84.9** | 92.0 (88–95) | 78.8 (70–87) | 83.8 (80–87) | 81.1 | 86.5 | - | 5.6 | 0.0 | - | 0.076 | ⚠不稳定 |
| NeMo FastConformer 10-lang | **82.2** | 91.3 (88–94) | 75.5 (65–86) | 79.7 (76–83) | 75.0 | 84.3 | - | 2.1 | 13.3 | - | 0.023 | ⚠不稳定 |
| Omnilingual 1B | **82.0** | 90.2 (87–93) | 74.5 (65–83) | 81.4 (78–84) | 77.4 | 85.4 | - | 2.7 | 26.2 | - | 0.458 | ⚠不稳定 |
| Omnilingual 300M | **71.6** | 84.6 (81–88) | 63.3 (54–73) | 66.8 (63–70) | 61.5 | 72.0 | - | 2.3 | 50.0 | - | 0.148 | ⚠不稳定 ⚠短板 |
| Whisper base | **61.2** | 77.2 (72–82) | 43.9 (31–57) | 62.5 (57–68) | 54.3 | 70.8 | - | 0.4 | 8.3 | - | 0.176 | ⚠不稳定 ⚠短板 |

各场景的语料明细（分 / 句数）：

- Cohere Transcribe 2B：long: es_419 97/60, cv_es 96/60；noisy10: es_419 96/30, cv_es 84/60；short: cv_es 92/60
- Cohere Transcribe 2 Nano (int4)：long: es_419 98/60, cv_es 94/60；noisy10: es_419 97/30, cv_es 84/60；short: cv_es 90/60
- Cohere Transcribe 2 Nano：long: es_419 98/60, cv_es 94/60；noisy10: es_419 97/30, cv_es 84/60；short: cv_es 89/60
- NeMo FastConformer CTC es：long: es_419 93/60, cv_es 90/60；noisy10: es_419 90/30, cv_es 80/60；short: cv_es 89/60
- Parakeet TDT 0.6B v3：long: es_419 97/60, cv_es 87/60；noisy10: es_419 93/30, cv_es 69/60；short: cv_es 79/60
- NeMo FastConformer 10-lang：long: es_419 95/60, cv_es 88/60；noisy10: es_419 90/30, cv_es 60/60；short: cv_es 76/60
- Omnilingual 1B：long: es_419 95/60, cv_es 85/60；noisy10: es_419 90/30, cv_es 64/60；short: cv_es 74/60
- Omnilingual 300M：long: es_419 90/60, cv_es 80/60；noisy10: es_419 81/30, cv_es 42/60；short: cv_es 63/60
- Whisper base：long: es_419 89/60, cv_es 66/60；noisy10: es_419 72/30, cv_es 36/60；short: cv_es 44/60

## Vietnamese（WER）

| 模型 | 综合分 | 长句 | 短句 | 噪声 | 噪声10 | 噪声20 | 混说 | 空% | 跳语种% | 英文保留 | RTF | 备注 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Cohere Transcribe 2 Nano | **-** | 93.6 (92–95) | - | 93.4 (92–95) | 93.2 | 93.6 | - | 2.0 | 0.0 | - | 0.087 | 场景不全 |
| Cohere Transcribe 2 Nano (int4) | **-** | 93.1 (91–95) | - | 93.4 (92–95) | 92.9 | 93.9 | - | 2.0 | 0.0 | - | 0.154 | 场景不全 |

各场景的语料明细（分 / 句数）：

- Cohere Transcribe 2 Nano：long: vi_vn 94/60；noisy10: vi_vn 93/30
- Cohere Transcribe 2 Nano (int4)：long: vi_vn 93/60；noisy10: vi_vn 93/30

