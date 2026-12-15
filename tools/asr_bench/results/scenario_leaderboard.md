# 场景化基准（长句 / 短句 / 噪声 / 中英混说）

- 场景分 = 100 × (1 − 主指标错误率)；多个语料先各自计分再等权平均；括号为 95% 置信区间（分层自助法）
- 综合分 = 长句、短句、噪声三项等权平均（噪声 = SNR20 与 SNR10 的平均），任一场景不足 20 句则不给
- ⚠短板：任一场景 < 70 分，说明该模型在某类场景下基本不可用，均值会掩盖它
- ≈ 表示与本语种最佳模型的置信区间重叠，差异不显著，不应据此排名
- ⚠ 不稳定：空输出率 > 3% 或跳语种率 > 5%
- 跳语种率取短句 / SNR10 / 截短 1.0s / 2.0s 中的最大值；英文保留率仅中日韩粤混说句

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

