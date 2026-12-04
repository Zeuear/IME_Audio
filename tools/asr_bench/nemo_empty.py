"""NeMo FastConformer（ka/hy）部分长句整句无输出：整句 vs 对半切，当前 sherpa 版本下复现。
用法：python nemo_empty.py   （在哪个 sherpa_onnx 版本的 python 下跑就测哪个版本）"""
import json, sys
from pathlib import Path
import numpy as np, soundfile as sf
import sherpa_onnx as so

BENCH = Path(__file__).resolve().parent
sys.path.insert(0, str(BENCH))
import bench  # noqa: E402

print("sherpa_onnx", so.__version__)
for lang, key, code, repo in (("Georgian", "nemo-ka", "ka_ge", "LukeJacob2023/sherpa-onnx-stt_ka_fastconformer_hybrid_large_pc"),
                              ("Armenian", "nemo-hy", "hy_am", "LukeJacob2023/sherpa-onnx-fastconformer-hybrid-arm-as")):
    root, _ = bench.locate_model(key)
    d = Path(root) / repo.split("/")[-1]
    rec = so.OfflineRecognizer.from_transducer(encoder=str(d / "encoder.onnx"), decoder=str(d / "decoder.onnx"),
                                               joiner=str(d / "joiner.onnx"), tokens=str(d / "tokens.txt"),
                                               model_type="nemo_transducer", num_threads=4)
    rows = [json.loads(l) for l in open(BENCH / f"results/raw/{lang}__{key}.jsonl", encoding="utf-8")][1:]
    bad = [r["file"] for r in rows if not any(c.isalpha() for c in r["hyp"])]
    def run(x):
        s = rec.create_stream(); s.accept_waveform(16000, x); rec.decode_stream(s); return s.result.text.strip()
    whole = half = 0
    for f in bad:
        x, _ = sf.read(BENCH / "data/fleurs" / code / f, dtype="float32")
        a = run(x); m = len(x) // 2; b = run(x[:m]) + " " + run(x[m:])
        whole += any(c.isalpha() for c in a); half += any(c.isalpha() for c in b)
        print(f"  {lang} {len(x)/16000:5.1f}s 整句:{a[:40]!r} | 对半:{b[:40]!r}", flush=True)
    print(f"{lang}: {len(bad)} 句原无输出 → 整句重跑有输出 {whole}，对半切有输出 {half}", flush=True)
