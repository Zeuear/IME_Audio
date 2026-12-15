# @brief 把 HuggingFace transformers 格式的微调 Whisper 导出为 sherpa-onnx 格式（int8），
#        文件名用 encoder.int8.onnx / decoder.int8.onnx / tokens.txt（与 KB-Whisper 一致，WhisperFiles.name 留空）。
#
# 导出逻辑直接复用 sherpa-onnx 官方 scripts/whisper/export-onnx.py（需单独下载，按路径传入），
# 这里只把 HF 权重换成 openai-whisper 的命名后替换其 load_model。依赖：openai-whisper、onnx、onnxruntime。
#
#   python export_hf_whisper.py <export-onnx.py> <HF repo> <输出目录>
import argparse
import importlib.util
import os
import re
import sys
from pathlib import Path

import torch
import whisper
from transformers import WhisperForConditionalGeneration

_RULES = [
    (r"^model\.", ""),
    (r"\.layers\.", ".blocks."),
    (r"\.self_attn\.k_proj\.", ".attn.key."),
    (r"\.self_attn\.q_proj\.", ".attn.query."),
    (r"\.self_attn\.v_proj\.", ".attn.value."),
    (r"\.self_attn\.out_proj\.", ".attn.out."),
    (r"\.self_attn_layer_norm\.", ".attn_ln."),
    (r"\.encoder_attn\.k_proj\.", ".cross_attn.key."),
    (r"\.encoder_attn\.q_proj\.", ".cross_attn.query."),
    (r"\.encoder_attn\.v_proj\.", ".cross_attn.value."),
    (r"\.encoder_attn\.out_proj\.", ".cross_attn.out."),
    (r"\.encoder_attn_layer_norm\.", ".cross_attn_ln."),
    (r"\.final_layer_norm\.", ".mlp_ln."),
    (r"\.fc1\.", ".mlp.0."),
    (r"\.fc2\.", ".mlp.2."),
    (r"^encoder\.layer_norm\.", "encoder.ln_post."),
    (r"^decoder\.layer_norm\.", "decoder.ln."),
    (r"^encoder\.embed_positions\.weight$", "encoder.positional_embedding"),
    (r"^decoder\.embed_positions\.weight$", "decoder.positional_embedding"),
    (r"^decoder\.embed_tokens\.", "decoder.token_embedding."),
]


def hf_to_openai(repo: str) -> whisper.model.Whisper:
    hf = WhisperForConditionalGeneration.from_pretrained(repo)
    c = hf.config
    dims = whisper.model.ModelDimensions(
        n_mels=c.num_mel_bins, n_vocab=c.vocab_size,
        n_audio_ctx=c.max_source_positions, n_audio_state=c.d_model,
        n_audio_head=c.encoder_attention_heads, n_audio_layer=c.encoder_layers,
        n_text_ctx=c.max_target_positions, n_text_state=c.d_model,
        n_text_head=c.decoder_attention_heads, n_text_layer=c.decoder_layers,
    )
    state = {}
    for k, v in hf.state_dict().items():
        if k == "proj_out.weight":  # 与 token_embedding 共享
            continue
        for pat, rep in _RULES:
            k = re.sub(pat, rep, k)
        state[k] = v
    model = whisper.model.Whisper(dims)
    model.load_state_dict(state, strict=True)
    return model.eval()


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("exporter", type=Path, help="sherpa-onnx scripts/whisper/export-onnx.py")
    ap.add_argument("repo")
    ap.add_argument("out", type=Path)
    args = ap.parse_args()

    spec = importlib.util.spec_from_file_location("sherpa_whisper_export", args.exporter)
    exp = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(exp)

    model = hf_to_openai(args.repo)
    # 官方脚本按 --model 名决定 mel 维数与输出文件前缀；用 "hf" 作前缀，n_mels 80 与 small/medium 一致
    assert model.dims.n_mels == 80, "128 维 mel（large-v3/turbo）需另行处理"
    exp.load_model = lambda name: model
    exp.get_args = lambda: argparse.Namespace(model="hf")
    # 新版 torch 默认走 dynamo 导出器（需要 onnxscript），官方脚本按旧的 TorchScript 导出器写的
    _export = torch.onnx.export
    torch.onnx.export = lambda *a, **kw: _export(*a, **{**kw, "dynamo": False})

    args.out.mkdir(parents=True, exist_ok=True)
    os.chdir(args.out)
    from whisper.model import disable_sdpa
    torch.set_num_threads(4)
    with disable_sdpa():
        exp.main()

    for f in ("hf-encoder.onnx", "hf-decoder.onnx"):
        Path(f).unlink(missing_ok=True)
    Path("hf-encoder.int8.onnx").replace("encoder.int8.onnx")
    Path("hf-decoder.int8.onnx").replace("decoder.int8.onnx")
    Path("hf-tokens.txt").replace("tokens.txt")
    print("exported:", sorted(p.name for p in Path(".").iterdir()))


if __name__ == "__main__":
    sys.exit(main())
