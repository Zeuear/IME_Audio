#!/usr/bin/env python3
"""把 NeMo 的 FastConformer hybrid（RNNT+CTC）.nemo 导出成 sherpa-onnx 可读的 transducer：
encoder.onnx / decoder.onnx / joiner.onnx / tokens.txt。

做法与 sherpa-onnx 官方 scripts/nemo/fast-conformer-hybrid-transducer-ctc 一致（非流式），
只导出 transducer 分支；用于测试社区微调的 NeMo 权重在本项目基准上是否比官方模型更准。

用法（需 nemo_toolkit[asr]、torch、onnx）：
    python export_nemo_transducer.py --nemo X.nemo --out DIR
"""
import argparse
import os

import nemo.collections.asr as nemo_asr
import onnx
import torch


def add_meta(path: str, meta: dict):
    m = onnx.load(path)
    while len(m.metadata_props):
        m.metadata_props.pop()
    for k, v in meta.items():
        p = m.metadata_props.add()
        p.key, p.value = k, str(v)
    onnx.save(m, path)


@torch.no_grad()
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--nemo", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)

    model = nemo_asr.models.ASRModel.restore_from(a.nemo, map_location="cpu")
    model.eval()
    model.change_decoding_strategy(decoder_type="rnnt")

    with open(os.path.join(a.out, "tokens.txt"), "w", encoding="utf-8") as f:
        for i, s in enumerate(model.joint.vocabulary):
            f.write(f"{s} {i}\n")
        f.write(f"<blk> {i + 1}\n")

    model.set_export_config({"decoder_type": "rnnt"})
    enc, dec, joi = (os.path.join(a.out, n) for n in ("encoder.onnx", "decoder.onnx", "joiner.onnx"))
    model.encoder.export(enc)
    model.decoder.export(dec)
    model.joint.export(joi)

    norm = model.cfg.preprocessor.normalize
    add_meta(enc, {
        "vocab_size": model.decoder.vocab_size,
        "normalize_type": "" if norm == "NA" else norm,
        "pred_rnn_layers": model.decoder.pred_rnn_layers,
        "pred_hidden": model.decoder.pred_hidden,
        "subsampling_factor": 8,
        "model_type": "EncDecHybridRNNTCTCBPEModel",
        "version": "1",
        "model_author": "NeMo",
        "comment": "Only the transducer branch is exported",
    })
    print("exported to", a.out, "normalize=", norm)


if __name__ == "__main__":
    main()
