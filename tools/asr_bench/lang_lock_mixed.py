"""SenseVoice 锁定 zh / yue 时，句中英文单词是否还能保留（中英混说场景的风险检查）。
取参考文本里含英文单词的句子，统计参考中的英文单词在输出里出现的比例。"""
import re, sys
from pathlib import Path
import soundfile as sf

BENCH = Path(__file__).resolve().parent
sys.path.insert(0, str(BENCH))
import bench, langs  # noqa: E402
import sherpa_onnx as so

m = langs.MODELS["sense-voice-2024"]
root, _ = bench.locate_model("sense-voice-2024")
d = Path(root) / m.dir
def rec(lang):
    return so.OfflineRecognizer.from_sense_voice(model=str(d / m.files["model"]), tokens=str(d / m.files["tokens"]),
                                                 language=lang, use_itn=True, num_threads=4)
for code, lang in (("cmn_hans_cn", "zh"), ("yue_hant_hk", "yue")):
    FL = BENCH / "data/fleurs" / code
    refs = dict(l.rstrip("\n").split("\t", 1) for l in open(FL / "refs.tsv", encoding="utf-8") if "\t" in l)
    mixed = {n: re.findall(r"[A-Za-z]{2,}", t) for n, t in refs.items()}
    mixed = {n: w for n, w in mixed.items() if w}
    for l in ("auto", lang):
        r = rec(l); hit = tot = 0; jump = 0
        for n, words in mixed.items():
            x, _ = sf.read(FL / n, dtype="float32")
            s = r.create_stream(); s.accept_waveform(16000, x); r.decode_stream(s)
            h = s.result.text.lower()
            hit += sum(w.lower() in h for w in words); tot += len(words)
        print(f"{code} {l:5s} 含英文的句子 {len(mixed)}，英文单词保留 {hit}/{tot}", flush=True)
