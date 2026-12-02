#!/usr/bin/env bash
# 分阶段跑基准：先快模型，再 Omnilingual 1B，最慢的放最后。已有结果自动跳过。
cd B:/Project/SW/github/SW_ImeAudio/tools/asr_bench || exit 1
export PYTHONIOENCODING=utf-8
PY=.venv/Scripts/python.exe
rm -f results/raw/*.part
LANGS=(Bashkir Breton Faroese Malagasy Sanskrit Tatar Turkmen Yiddish Basque Albanian Sinhala Sundanese "Norwegian Nynorsk"
       Tibetan Tamil Telugu Malayalam Marathi Assamese Sindhi Urdu Hebrew Welsh Pashto Mongolian Amharic Luxembourgish
       Maori Occitan Somali Yoruba Irish Bengali Gujarati Kannada Nepali Punjabi)
FAST=$($PY -c "
import langs,sys
slow={'omnilingual-1b','omnilingual-v2-1b','whisper-medium','whisper-turbo'}
L=sys.argv[1:]
print(' '.join(sorted({k for l in L for k in langs.LANGS[l].models if k not in slow})))
" "${LANGS[@]}")
# bench.py 按语种顺序遍历模型，--models 的顺序不起作用；最有希望救回印度语种的 IndicConformer 单独先跑
INDIC=$(echo $FAST | tr ' ' '\n' | grep -E '^(indic|nemo-ctc-bn)' | tr '\n' ' ')
echo "== phase 0 (IndicConformer): $INDIC"
$PY bench.py --langs "${LANGS[@]}" --models $INDIC
echo "== phase 1 (fast): $FAST"
$PY bench.py --langs "${LANGS[@]}" --models $FAST
echo "== phase 2: omnilingual-1b"
$PY bench.py --langs "${LANGS[@]}" --models omnilingual-1b
echo "== phase 3: slow"
$PY bench.py --langs "${LANGS[@]}" --models omnilingual-v2-1b whisper-turbo whisper-medium
echo "== all done"
