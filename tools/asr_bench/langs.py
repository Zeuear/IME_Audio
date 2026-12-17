# @brief 基准测试的语言表与模型表，对照 src/sherpa/SherpaConfig.cpp 的 LanguageTables()。
#
# 软件里各语言的模型表变更时，这里同步增减；已跑出的 raw 结果不会重跑，
# 所以只追加、不删除（软件下掉的模型保留作对照，由 NOT_IN_APP 排除导出）。
# 模型参数（线程数、文件名、Whisper 不指定语言）与 ModelRegistry::GetConfig 保持一致，
# 这样分数反映的是软件里真实跑出来的效果。
# in_app=False 的模型软件里没有，只作对照（如 FireRed、非商用许可的 Shenava）。
from dataclasses import dataclass, field


@dataclass
class Lang:
    fleurs: str | None       # data/fleurs/ 下的测试集目录（FLEURS 语言代码或 fetch_extra.py 的目录名）；None 表示没有可用公开集
    metric: str              # 主指标：无空格分词的语言用 cer，其余用 wer
    models: list[str] = field(default_factory=list)
    note: str = ""
    new: bool = False        # 软件里尚未提供的语种
    in_app: bool = True      # False：只测不进软件（不导出到 model_benchmarks.json）
    dataset: str = "FLEURS"  # 测试集名称；非 FLEURS 的由 fetch_extra.py 下载

    def __post_init__(self) -> None:
        # _EU / _WO 等列表被多个语种共用，直接持有会在 append 新模型时串到所有语种
        self.models = list(self.models)


# 与 SherpaConfig.cpp 共用的多语言模型组合
_WO = ["omnilingual-1b", "omnilingual-300m", "whisper-base"]  # WhisperOmniModels
# EuropeanMultiModels：Parakeet v3 与 Funasr-Nano 共同覆盖的欧洲语种
_EU = ["parakeet-tdt-v3", "funasr-sense-voice", "funasr-nano",
       "omnilingual-1b", "omnilingual-300m", "whisper-base"]
# 新增多语言模型的追加组合（旧语种在 SherpaConfig 里新增的）
_FU = ["funasr-sense-voice", "funasr-nano"]
_OM = ["omnilingual-1b", "omnilingual-300m"]

_NOSET = "FLEURS 无此语种公开测试集，暂无稳定可下载的开源测试集"


# key 为软件语言列表里的名字
LANGS: dict[str, Lang] = {
    "Chinese":    Lang("cmn_hans_cn", "cer", ["paraformer-zh", "zipformer-ctc-zh", "zipformer-multi-zh-en",
                                              "sense-voice", "sense-voice-2024", "qwen3-asr", "funasr-nano", "fire-red-asr",
                                              "funasr-sense-voice"] + _OM + ["whisper-base"]),
    "English":    Lang("en_us", "wer", ["parakeet-tdt-v3", "whisper-tiny.en", "whisper-base.en", "whisper-small.en",
                                        "moonshine-base-en", "paraformer-en", "zipformer-multi-zh-en",
                                        "sense-voice", "sense-voice-2024", "nemo-fc-20k", "fire-red-asr",
                                        "funasr-sense-voice", "funasr-nano"] + _OM + ["whisper-base"]),
    # ka/hy/tl：sherpa 没有其它专用模型，补测多语言模型作为替换候选
    "Georgian":   Lang("ka_ge", "wer", ["nemo-ka", "nemo-ka-lukab", "whisper-base", "whisper-small", "omnilingual-300m", "omnilingual-1b"]),
    "Armenian":   Lang("hy_am", "wer", ["nemo-hy", "whisper-base", "whisper-small", "omnilingual-300m", "omnilingual-1b"]),
    "Arabic":     Lang("ar_eg", "wer", ["nemo-ar", "whisper-base"] + _FU + _OM),
    "Cantonese":  Lang("yue_hant_hk", "cer", ["wenet-yue", "mdcc-zipformer", "sense-voice", "sense-voice-2024"] + _FU + _OM),
    "French":     Lang("fr_fr", "wer", ["parakeet-tdt-v3", "whisper-base", "nemo-fc-20k"] + _OM),
    "German":     Lang("de_de", "wer", ["parakeet-tdt-v3", "nemo-transducer-de", "nemo-ctc-de", "whisper-base",
                                        "nemo-fc-20k"] + _OM),
    "Japanese":   Lang("ja_jp", "cer", ["reazonspeech", "sense-voice", "sense-voice-2024", "whisper-base"] + _FU + _OM),
    "Korean":     Lang("ko_kr", "cer", ["zipformer-ko", "sense-voice", "sense-voice-2024", "whisper-base"] + _FU + _OM),
    "Portuguese": Lang("pt_br", "wer", ["parakeet-tdt-v3", "nemo-ctc-pt", "nemo-transducer-pt", "whisper-base"] + _FU + _OM),
    "Russian":    Lang("ru_ru", "wer", ["gigaam-ctc-v3", "gigaam-ctc-v2", "gigaam-ctc-v1",
                                        "gigaam-rnnt-v3", "gigaam-rnnt-v2", "gigaam-rnnt-v1", "gigaam-rnnt-punct-v3",
                                        "parakeet-tdt-v3", "whisper-base", "vosk-ru",
                                        "nemo-fc-20k"] + _OM),
    "Spanish":    Lang("es_419", "wer", ["parakeet-tdt-v3", "whisper-base", "nemo-ctc-es", "nemo-fc-20k"] + _OM),
    "Thai":       Lang("th_th", "cer", ["zipformer-th", "whisper-base"] + _FU + _OM),
    "Tibetan":    Lang("nict_bo", "cer", ["whisper-base", "omnilingual-1b", "omnilingual-300m"],
                       dataset="NICT-Tib1 test"),
    "Vietnamese": Lang("vi_vn", "wer", ["zipformer-vi", "whisper-base"] + _FU + _OM),
    "Tagalog":    Lang("fil_ph", "wer", ["nemo-tl", "whisper-base", "qwen3-asr", "whisper-small",
                                         "omnilingual-300m", "omnilingual-1b"] + _FU),

    # ---- 新增语种候选 ----
    "Italian":    Lang("it_it", "wer", ["parakeet-tdt-v3", "nemo-fc-20k", "qwen3-asr", "whisper-base"] + _OM, new=True),
    "Ukrainian":  Lang("uk_ua", "wer", ["parakeet-tdt-v3", "nemo-fc-20k", "moonshine-base-uk", "whisper-base"] + _OM, new=True),
    "Polish":     Lang("pl_pl", "wer", ["parakeet-tdt-v3", "nemo-fc-20k", "qwen3-asr", "whisper-base"] + _FU + _OM, new=True),
    "Dutch":      Lang("nl_nl", "wer", ["parakeet-tdt-v3", "qwen3-asr", "whisper-base"] + _FU + _OM, new=True),
    "Turkish":    Lang("tr_tr", "wer", ["qwen3-asr", "whisper-base"] + _OM, new=True),
    "Indonesian": Lang("id_id", "wer", ["qwen3-asr", "zipformer-streaming-8lang", "whisper-base"] + _FU + _OM, new=True),
    "Hindi":      Lang("hi_in", "wer", ["indic600-hi", "indic-multi-hi", "indic-large-hi", "qwen3-asr", "whisper-base"] + _FU + _OM,
                       new=True),
    "Persian":    Lang("fa_ir", "wer", ["omnilingual-1b", "omnilingual-300m", "whisper-base"], new=True),
    "Hebrew":     Lang("he_il", "wer", ["whisper-base", "whisper-small", "omnilingual-300m", "omnilingual-1b"], new=True),

    # ---- 软件新增语种（对照 LanguageTables）：多语言模型组合 ----
    "Bulgarian":  Lang("bg_bg", "wer", _EU, new=True),
    "Czech":      Lang("cs_cz", "wer", _EU, new=True),
    "Danish":     Lang("da_dk", "wer", ["parakeet-rnnt-da"] + _EU, new=True),
    "Greek":      Lang("el_gr", "wer", _EU, new=True),
    "Estonian":   Lang("et_ee", "wer", _EU, new=True),
    "Finnish":    Lang("fi_fi", "wer", _EU, new=True),
    "Hungarian":  Lang("hu_hu", "wer", _EU, new=True),
    "Lithuanian": Lang("lt_lt", "wer", ["parakeet-tdt-lt"] + _EU, new=True),
    "Latvian":    Lang("lv_lv", "wer", _EU, new=True),
    "Maltese":    Lang("mt_mt", "wer", _EU, new=True),
    "Romanian":   Lang("ro_ro", "wer", _EU, new=True),
    "Slovak":     Lang("sk_sk", "wer", _EU, new=True),
    "Slovenian":  Lang("sl_si", "wer", _EU, new=True),
    "Swedish":    Lang("sv_se", "wer", ["kb-whisper-small-sv"] + _EU, new=True),
    "Croatian":   Lang("hr_hr", "wer", ["nemo-fc-hr", "parakeet-tdt-v3", "nemo-fc-20k"] + _FU + _OM + ["whisper-base"], new=True),
    "Belarusian": Lang("be_by", "wer", ["nemo-fc-20k"] + _WO, new=True),
    "Malay":      Lang("ms_my", "wer", _FU + _WO, new=True),
    "Irish":      Lang("ga_ie", "wer", _FU + _OM, new=True),

    "Afrikaans":  Lang("af_za", "wer", _WO, new=True),
    "Amharic":    Lang("am_et", "wer", _WO, new=True),
    "Assamese":   Lang("as_in", "wer", _WO, new=True),
    "Azerbaijani": Lang("az_az", "wer", _WO, new=True),
    "Bengali":    Lang("bn_in", "wer", ["nemo-ctc-bn"] + _OM, new=True),
    "Bosnian":    Lang("bs_ba", "wer", _WO, new=True),
    "Catalan":    Lang("ca_es", "wer", _WO, new=True),
    "Welsh":      Lang("cy_gb", "wer", _WO, new=True),
    "Galician":   Lang("gl_es", "wer", _WO, new=True),
    "Gujarati":   Lang("gu_in", "wer", _WO, new=True),
    "Hausa":      Lang("ha_ng", "wer", _WO, new=True),
    "Icelandic":  Lang("is_is", "wer", _WO, new=True),
    "Javanese":   Lang("jv_id", "wer", _WO, new=True),
    "Kazakh":     Lang("kk_kz", "wer", _WO, new=True),
    "Khmer":      Lang("km_kh", "cer", _WO, new=True),
    "Kannada":    Lang("kn_in", "wer", _WO, new=True),
    "Lingala":    Lang("ln_cd", "wer", _WO, new=True),
    "Lao":        Lang("lo_la", "cer", _WO, new=True),
    "Maori":      Lang("mi_nz", "wer", _WO, new=True),
    "Macedonian": Lang("mk_mk", "wer", _WO, new=True),
    "Malayalam":  Lang("ml_in", "wer", _WO, new=True),
    "Mongolian":  Lang("mn_mn", "wer", _WO, new=True),
    "Marathi":    Lang("mr_in", "wer", _WO, new=True),
    "Burmese":    Lang("my_mm", "cer", _WO, new=True),
    "Nepali":     Lang("ne_np", "wer", ["indic-canary-ne", "indic-multi-ne", "indic600-ne"], new=True),
    "Norwegian":  Lang("nb_no", "wer", _WO, new=True),
    "Occitan":    Lang("oc_fr", "wer", _WO, new=True),
    "Punjabi":    Lang("pa_in", "wer", _WO, new=True),
    "Pashto":     Lang("ps_af", "wer", _WO, new=True),
    "Sindhi":     Lang("sd_in", "wer", _WO, new=True),
    "Shona":      Lang("sn_zw", "wer", _WO, new=True),
    "Somali":     Lang("so_so", "wer", _WO, new=True),
    "Serbian":    Lang("sr_rs", "wer", _WO, new=True),
    "Swahili":    Lang("sw_ke", "wer", _WO, new=True),
    "Tamil":      Lang("ta_in", "wer", _WO, new=True),
    "Telugu":     Lang("te_in", "wer", _WO, new=True),
    "Tajik":      Lang("tg_tj", "wer", _WO, new=True),
    "Luxembourgish": Lang("lb_lu", "wer", _WO, new=True),
    "Urdu":       Lang("ur_pk", "wer", _WO, new=True),
    "Uzbek":      Lang("uz_uz", "wer", _WO, new=True),
    "Yoruba":     Lang("yo_ng", "wer", _WO, new=True),

    # ---- FLEURS 没有的语种：用 fetch_extra.py 下载的替代测试集（录音条件不同，只在语种内比较模型）----
    "Bashkir":    Lang("cv_ba", "wer", _WO, new=True, dataset="Common Voice 17"),
    "Breton":     Lang("cv_br", "wer", _WO, new=True, dataset="Common Voice 17"),
    "Faroese":    Lang("ravnursson_fo", "wer", _WO, new=True, dataset="Ravnursson test"),
    "Malagasy":   Lang("afrivoice_mg", "wer", _WO, new=True, dataset="AfriVoice Malagasy"),
    "Sanskrit":   Lang("shrutilipi_sa", "wer", ["whisper-base"], new=True, dataset="Shrutilipi Sanskrit"),
    "Tatar":      Lang("cv_tt", "wer", _WO, new=True, dataset="Common Voice 17"),
    "Turkmen":    Lang("cv_tk", "wer", _WO, new=True, dataset="Common Voice 17"),
    "Yiddish":    Lang("cv_yi", "wer", _WO, new=True, dataset="Common Voice 17（全部约 50 句）"),
    "Basque":     Lang("cv_eu", "wer", _WO, new=True, dataset="Common Voice 17"),
    "Albanian":   Lang("cv_sq", "wer", _WO, new=True, dataset="Common Voice 17"),
    "Sinhala":    Lang("slr52_si", "wer", _WO, new=True, dataset="OpenSLR 52 test"),
    "Sundanese":  Lang("slr36_su", "wer", _WO, new=True, dataset="OpenSLR 36 test"),
    "Norwegian Nynorsk": Lang("cv_nn", "wer", ["whisper-base"], new=True, dataset="Common Voice 17"),
    "Haitian Creole": Lang("cmu_ht", "wer", _WO, new=True, dataset="CMU Haitian Creole test"),
    # 找不到可下载的开放测试集
    "Hawaiian":   Lang(None, "wer", _WO, _NOSET, new=True),
    "Latin":      Lang(None, "wer", _WO, _NOSET, new=True),
}


# 2026 新模型追加到各语种（与 SherpaConfig.cpp 中的语言表一致）
for _name in ("Chinese", "Cantonese"):
    LANGS[_name].models.append("fire-red-asr2-ctc")
for _name in ("English", "French", "German", "Italian", "Spanish", "Portuguese", "Greek", "Dutch", "Polish",
              "Chinese", "Japanese", "Korean", "Vietnamese", "Arabic"):
    LANGS[_name].models.append("cohere-transcribe")
for _name in ("English", "French", "German", "Italian", "Spanish", "Portuguese", "Dutch", "Korean", "Vietnamese"):
    LANGS[_name].models.extend(["cohere-nano", "cohere-nano-int8"])
LANGS["English"].models.append("moonshine-v2-en")

# 备选模型：只有一两个可用模型的语种，补测能跑该语种的其它模型（结果用于决定是否加进软件）
_ALT = {
    "Hindi": ["whisper-small", "whisper-medium", "whisper-turbo",
              "dolphin-small", "dolphin-base", "omnilingual-v2-1b"],
    # 已下架的语种：找能达到 3 分（约 75 分）的模型
    "Tamil": ["indic-large-ta", "indic-multi-ta", "dolphin-small", "omnilingual-v2-1b"],
    "Telugu": ["indic-large-te", "indic-multi-te", "dolphin-small", "omnilingual-v2-1b"],
    "Malayalam": ["indic-large-ml", "indic-multi-ml", "omnilingual-v2-1b"],
    "Marathi": ["indic-multi-mr", "dolphin-small", "omnilingual-v2-1b"],
    "Assamese": ["indic-multi-as", "omnilingual-v2-1b"],
    "Sindhi": ["indic-multi-sd", "omnilingual-v2-1b"],
    "Urdu": ["indic-multi-ur", "dolphin-small", "whisper-medium", "omnilingual-v2-1b"],
    "Hebrew": ["whisper-medium", "whisper-turbo", "omnilingual-v2-1b"],
    "Welsh": ["whisper-medium", "whisper-turbo", "omnilingual-v2-1b"],
    "Pashto": ["dolphin-small", "omnilingual-v2-1b"],
    "Mongolian": ["dolphin-small", "omnilingual-v2-1b"],
    "Amharic": ["omnilingual-v2-1b"], "Luxembourgish": ["omnilingual-v2-1b"], "Maori": ["omnilingual-v2-1b"],
    "Occitan": ["omnilingual-v2-1b"], "Somali": ["omnilingual-v2-1b"], "Yoruba": ["omnilingual-v2-1b"],
    "Irish": ["omnilingual-v2-1b"], "Haitian Creole": ["omnilingual-v2-1b", "whisper-small-ht", "whisper-small-ht-mk", "whisper-medium-ht"],
    # HF 上 sherpa 格式的菲律宾语专用模型只有现用的 NeMo FastConformer，补测通用大模型
    "Tagalog": ["omnilingual-v2-1b", "whisper-turbo"],
    # 格鲁吉亚/亚美尼亚：sherpa 格式只有 NeMo 专用模型和 Omnilingual，补测 v2
    "Georgian": ["omnilingual-v2-1b"], "Armenian": ["omnilingual-v2-1b"],
    # Canary 1B v2 覆盖 25 种欧洲语言，补测已下架的克罗地亚/匈牙利/斯洛文尼亚语
    "Croatian": ["canary-1b-v2"], "Hungarian": ["canary-1b-v2"], "Slovenian": ["canary-1b-v2"],
    # 现有只有单个专用模型的印度语种：补多语言 IndicConformer
    "Bengali": ["indic-multi-bn"], "Gujarati": ["indic-multi-gu"], "Kannada": ["indic-multi-kn"],
    "Nepali": ["indic-multi-ne", "omnilingual-v2-1b"], "Punjabi": ["indic-multi-pa"], "Sanskrit": ["indic-multi-sa"],
}
for _name, _keys in _ALT.items():
    LANGS[_name].models.extend(k for k in _keys if k not in LANGS[_name].models)


# 测过但没放进软件对应语言表的组合（得分 < 50 且有更好选择，或有缺陷），不导出到 model_benchmarks.json
NOT_IN_APP: set[tuple[str, str]] = {
    ("English", "zipformer-multi-zh-en"),
    ("English", "sense-voice"), ("Chinese", "sense-voice"),          # 已换成 2024-07-17 原版
    ("Japanese", "sense-voice"), ("Korean", "sense-voice"),
    ("Cantonese", "sense-voice-2024"),
    ("Korean", "zipformer-ko"),          # 超过约 10 秒的音频返回空结果
    ("Ukrainian", "moonshine-base-uk"),  # 超过约 9 秒的音频返回空结果
    # 软件语言表里有 whisper-base，必须导出分数：得分过低的由界面按 kMinUsableScore 隐藏；
    # 不导出则会以“未测试”混在列表里。whisper-small 不在软件表里，保留排除
    ("Georgian", "whisper-small"),
    ("Armenian", "whisper-small"),
    ("Tagalog", "whisper-small"),
    ("Hebrew", "whisper-small"),
}


@dataclass
class Model:
    repo: str              # HF repo id（与软件的 repoId 一致）；目录名取最后一段
    arch: str
    files: dict[str, str]  # 角色 -> 相对路径
    threads: int
    display: str
    in_app: bool = True    # False：软件中没有（候选或被注释掉的）
    archive: str = ""      # 不在 HF 上时的 tar.bz2 下载地址
    kw: dict = field(default_factory=dict)

    @property
    def dir(self) -> str:
        return self.repo.split("/")[-1]


def _tr(enc, dec, join, tokens="tokens.txt"):
    return {"encoder": enc, "decoder": dec, "joiner": join, "tokens": tokens}


def _w(name):
    return {"encoder": f"{name}-encoder.int8.onnx", "decoder": f"{name}-decoder.int8.onnx", "tokens": f"{name}-tokens.txt"}


def _w_plain():
    # 自托管 Whisper 仓库：文件名没有 "<name>-" 前缀，与软件里 WhisperFiles{.name = ""} 一致
    return {"encoder": "encoder.int8.onnx", "decoder": "decoder.int8.onnx", "tokens": "tokens.txt"}


_TR_INT8 = _tr("encoder.int8.onnx", "decoder.int8.onnx", "joiner.int8.onnx")
_TR_FP32 = _tr("encoder.onnx", "decoder.onnx", "joiner.onnx")
_GIGA_RNNT = _tr("encoder.int8.onnx", "decoder.onnx", "joiner.onnx")
_CTC_INT8 = {"model": "model.int8.onnx", "tokens": "tokens.txt"}
_E99 = _tr("encoder-epoch-99-avg-1.onnx", "decoder-epoch-99-avg-1.onnx", "joiner-epoch-99-avg-1.onnx")

# 线程数：app 默认 sherpa.threads=4；GetConfig 中 TransducerOffline / Whisper / Moonshine /
# FireRed / NemoCtc 写死为 2
MODELS: dict[str, Model] = {
    # 中文
    "paraformer-zh": Model("csukuangfj/sherpa-onnx-paraformer-zh-2024-03-09", "paraformer", _CTC_INT8, 4, "Paraformer zh"),
    "zipformer-ctc-zh": Model("csukuangfj/sherpa-onnx-zipformer-ctc-zh-int8-2025-07-03", "zipformer_ctc", _CTC_INT8, 4, "Zipformer CTC zh"),
    "zipformer-multi-zh-en": Model("zrjin/icefall-asr-zipformer-multi-zh-en-2023-11-22", "transducer",
                                   _tr("exp/encoder-epoch-34-avg-19.int8.onnx", "exp/decoder-epoch-34-avg-19.onnx",
                                       "exp/joiner-epoch-34-avg-19.int8.onnx", "data/lang_bbpe_2000/tokens.txt"),
                                   2, "Zipformer multi zh-en"),
    "sense-voice": Model("csukuangfj/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-int8-2025-09-09", "sense_voice",
                         {"model": "model.int8.onnx", "tokens": "tokens.txt"}, 4, "SenseVoice 2025-09-09 (WSYue)"),
    # 2025-09-09 版实为 ASLP-lab WSYue 粤语微调版，会把日/韩语识别成粤语；原版对照
    "sense-voice-2024": Model("csukuangfj/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17", "sense_voice",
                              {"model": "model.int8.onnx", "tokens": "tokens.txt"}, 4, "SenseVoice 2024-07-17"),
    # 软件多语言分组里的 SenseVoice（Funasr-Nano 多语言），与 GetConfig 默认 language=auto、use_itn=true 一致
    "funasr-sense-voice": Model("csukuangfj/sherpa-onnx-sense-voice-funasr-nano-int8-2025-12-17", "sense_voice",
                                {"model": "model.int8.onnx", "tokens": "tokens.txt"}, 4, "SenseVoice Funasr-Nano"),
    "qwen3-asr": Model("k2-fsa/sherpa-onnx-qwen3-asr-0.6B-int8-2026-03-25", "qwen3",
                       {"conv_frontend": "conv_frontend.onnx", "encoder": "encoder.int8.onnx",
                        "decoder": "decoder.int8.onnx", "tokenizer": "tokenizer"}, 4, "Qwen3-ASR 0.6B",
                       archive="https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/"
                               "sherpa-onnx-qwen3-asr-0.6B-int8-2026-03-25.tar.bz2"),
    "funasr-nano": Model("csukuangfj/sherpa-onnx-funasr-nano-int8-2025-12-30", "funasr_nano",
                         {"embedding": "embedding.int8.onnx", "encoder_adaptor": "encoder_adaptor.int8.onnx",
                          "llm": "llm.int8.onnx", "tok_json": "Qwen3-0.6B/tokenizer.json",
                          "tok_merges": "Qwen3-0.6B/merges.txt", "tok_vocab": "Qwen3-0.6B/vocab.json"},
                         4, "FunASR Nano"),
    "fire-red-asr": Model("csukuangfj/sherpa-onnx-fire-red-asr-large-zh_en-2025-02-16", "fire_red",
                          {"encoder": "encoder.int8.onnx", "decoder": "decoder.int8.onnx", "tokens": "tokens.txt"},
                          2, "FireRed ASR large", in_app=False),
    # 英文
    "parakeet-tdt-v3": Model("csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8", "transducer", _TR_INT8, 4,
                             "Parakeet TDT 0.6B v3"),
    "whisper-tiny.en": Model("csukuangfj/sherpa-onnx-whisper-tiny.en", "whisper", _w("tiny.en"), 2, "Whisper tiny.en"),
    "whisper-base.en": Model("csukuangfj/sherpa-onnx-whisper-base.en", "whisper", _w("base.en"), 2, "Whisper base.en"),
    "whisper-small.en": Model("csukuangfj/sherpa-onnx-whisper-small.en", "whisper", _w("small.en"), 2, "Whisper small.en"),
    "moonshine-base-en": Model("csukuangfj/sherpa-onnx-moonshine-base-en-int8", "moonshine",
                               {"preprocessor": "preprocess.onnx", "encoder": "encode.int8.onnx",
                                "uncached_decoder": "uncached_decode.int8.onnx",
                                "cached_decoder": "cached_decode.int8.onnx", "tokens": "tokens.txt"},
                               2, "Moonshine base en"),
    "paraformer-en": Model("csukuangfj/sherpa-onnx-paraformer-en-2024-03-09", "paraformer", _CTC_INT8, 4, "Paraformer en"),
    "nemo-fc-20k": Model("csukuangfj/sherpa-onnx-nemo-fast-conformer-transducer-be-de-en-es-fr-hr-it-pl-ru-uk-20k",
                         "transducer", _TR_FP32, 4, "NeMo FastConformer 10-lang"),
    # 其它现有语种
    "whisper-base": Model("csukuangfj/sherpa-onnx-whisper-base", "whisper", _w("base"), 2, "Whisper base"),
    # 软件里 ka/hy/tl 用的是默认 int8 文件名，但仓库只有 fp32，这里按仓库实际文件测
    "nemo-ka": Model("LukeJacob2023/sherpa-onnx-stt_ka_fastconformer_hybrid_large_pc", "transducer", _TR_FP32, 4, "NeMo FastConformer ka"),
    # 社区微调（lukab/ka-fastconformer，.nemo）经 export_nemo_transducer.py 导出；本地目录，不在 HF 上，仅测试用
    "nemo-ka-lukab": Model("Sporer/sherpa-onnx-stt_ka_fastconformer_hybrid_large_pc_lukab", "transducer", _TR_FP32, 4, "NeMo FastConformer ka (lukab 微调)"),
    "nemo-hy": Model("LukeJacob2023/sherpa-onnx-fastconformer-hybrid-arm-as", "transducer", _TR_FP32, 4, "NeMo FastConformer hy"),
    "nemo-tl": Model("LukeJacob2023/sherpa-onnx-stt_tl_fastconformer_hybrid_large", "transducer", _TR_FP32, 4, "NeMo FastConformer tl"),
    "nemo-ar": Model("LukeJacob2023/sherpa-onnx-stt_ar_fastconformer_hybrid_large_pc", "transducer", _TR_FP32, 4, "NeMo FastConformer ar"),
    "wenet-yue": Model("csukuangfj/sherpa-onnx-wenetspeech-yue-u2pp-conformer-ctc-zh-en-cantonese-int8-2025-09-10",
                       "wenet_ctc", _CTC_INT8, 4, "WeNetSpeech-Yue CTC"),
    "mdcc-zipformer": Model("zrjin/icefall-asr-mdcc-zipformer-2024-03-11", "transducer",
                            _tr("exp/encoder-epoch-45-avg-35.int8.onnx", "exp/decoder-epoch-45-avg-35.onnx",
                                "exp/joiner-epoch-45-avg-35.int8.onnx", "data/lang_char/tokens.txt"), 2, "Zipformer MDCC"),
    "nemo-transducer-de": Model("csukuangfj/sherpa-onnx-nemo-transducer-stt_de_fastconformer_hybrid_large_pc-int8",
                                "transducer", _TR_INT8, 4, "NeMo FastConformer RNNT de"),
    "nemo-ctc-de": Model("csukuangfj/sherpa-onnx-nemo-stt_de_fastconformer_hybrid_large_pc-int8", "nemo_ctc", _CTC_INT8, 2,
                         "NeMo FastConformer CTC de"),
    "reazonspeech": Model("reazon-research/reazonspeech-k2-v2", "transducer", _E99, 2, "ReazonSpeech k2 v2"),
    "zipformer-ko": Model("k2-fsa/sherpa-onnx-zipformer-korean-2024-06-24", "transducer", _E99, 2, "Zipformer ko"),
    "nemo-ctc-pt": Model("csukuangfj/sherpa-onnx-nemo-stt_pt_fastconformer_hybrid_large_pc-int8", "nemo_ctc", _CTC_INT8, 2,
                         "NeMo FastConformer CTC pt"),
    "nemo-transducer-pt": Model("csukuangfj/sherpa-onnx-nemo-transducer-stt_pt_fastconformer_hybrid_large_pc-int8",
                                "transducer", _TR_INT8, 4, "NeMo FastConformer RNNT pt"),
    "gigaam-ctc-v3": Model("csukuangfj/sherpa-onnx-nemo-ctc-giga-am-v3-russian-2025-12-16", "nemo_ctc", _CTC_INT8, 2, "GigaAM v3 CTC"),
    "gigaam-ctc-v2": Model("csukuangfj/sherpa-onnx-nemo-ctc-giga-am-v2-russian-2025-04-19", "nemo_ctc", _CTC_INT8, 2, "GigaAM v2 CTC"),
    "gigaam-ctc-v1": Model("csukuangfj/sherpa-onnx-nemo-ctc-giga-am-russian-2024-10-24", "nemo_ctc", _CTC_INT8, 2, "GigaAM v1 CTC"),
    "gigaam-rnnt-v3": Model("csukuangfj/sherpa-onnx-nemo-transducer-giga-am-v3-russian-2025-12-16", "transducer", _GIGA_RNNT, 4, "GigaAM v3 RNNT"),
    "gigaam-rnnt-v2": Model("csukuangfj/sherpa-onnx-nemo-transducer-giga-am-v2-russian-2025-04-19", "transducer", _GIGA_RNNT, 4, "GigaAM v2 RNNT"),
    "gigaam-rnnt-v1": Model("csukuangfj/sherpa-onnx-nemo-transducer-giga-am-russian-2024-10-24", "transducer", _GIGA_RNNT, 4, "GigaAM v1 RNNT"),
    "gigaam-rnnt-punct-v3": Model("csukuangfj/sherpa-onnx-nemo-transducer-punct-giga-am-v3-russian-2025-12-16", "transducer",
                                  _GIGA_RNNT, 4, "GigaAM v3 RNNT (punct)"),
    "vosk-ru": Model("alphacep/vosk-model-ru", "transducer",
                     _tr("am-onnx/encoder.int8.onnx", "am-onnx/decoder.int8.onnx", "am-onnx/joiner.int8.onnx",
                         "lang/tokens.txt"), 4, "Vosk ru"),
    "nemo-ctc-es": Model("csukuangfj/sherpa-onnx-nemo-fast-conformer-ctc-es-1424-int8", "nemo_ctc", _CTC_INT8, 2,
                         "NeMo FastConformer CTC es"),
    "zipformer-th": Model("yfyeung/icefall-asr-gigaspeech2-th-zipformer-2024-06-20", "transducer",
                          _tr("exp/encoder-epoch-12-avg-5.int8.onnx", "exp/decoder-epoch-12-avg-5.onnx",
                              "exp/joiner-epoch-12-avg-5.int8.onnx", "data/lang_bpe_2000/tokens.txt"), 2, "Zipformer GigaSpeech2 th"),
    "zipformer-vi": Model("csukuangfj/sherpa-onnx-zipformer-vi-int8-2025-04-20", "transducer",
                          _tr("encoder-epoch-12-avg-8.int8.onnx", "decoder-epoch-12-avg-8.onnx",
                              "joiner-epoch-12-avg-8.int8.onnx"), 2, "Zipformer vi"),
    # ---- 新增语种候选（软件中尚无）----
    "moonshine-base-uk": Model("csukuangfj2/sherpa-onnx-moonshine-base-uk-quantized-2026-02-27", "moonshine_v2",
                               {"encoder": "encoder_model.ort", "decoder": "decoder_model_merged.ort", "tokens": "tokens.txt"},
                               2, "Moonshine base uk"),
    "zipformer-streaming-8lang": Model("csukuangfj/sherpa-onnx-streaming-zipformer-ar_en_id_ja_ru_th_vi_zh-2025-02-10",
                                       "online_transducer",
                                       _tr("encoder-epoch-75-avg-11-chunk-16-left-128.int8.onnx",
                                           "decoder-epoch-75-avg-11-chunk-16-left-128.onnx",
                                           "joiner-epoch-75-avg-11-chunk-16-left-128.int8.onnx"),
                                       2, "Streaming Zipformer 8-lang"),
    "indic600-hi": Model("Sporer/sherpa-onnx-indic-conformer-600m-ctc-hi-int8", "nemo_ctc", _CTC_INT8, 4, "IndicConformer 600M CTC hi"),
    "parakeet-rnnt-da": Model("Sporer/sherpa-onnx-parakeet-rnnt-110m-da-dk-int8", "transducer", _TR_INT8, 4, "Parakeet RNNT 110M da"),
    "parakeet-tdt-lt": Model("Sporer/sherpa-onnx-parakeet-tdt-0.6b-lt-v4-int8", "transducer", _TR_INT8, 4, "Parakeet TDT 0.6B lt"),
    "kb-whisper-small-sv": Model("Sporer/sherpa-onnx-kb-whisper-small-int8", "whisper", _w_plain(), 2, "KB-Whisper small sv"),
    # 海地克里奥尔语微调 Whisper，经 export_hf_whisper.py 从 HF 导出；三个都用 CMU 语料训练，CMU 测试分偏高
    "whisper-small-ht": Model("Sporer/sherpa-onnx-whisper-small-haitian-int8", "whisper", _w_plain(), 2,
                              "Whisper small ht (ZeeshanGeoPk)", kw={"language": "ht"}),
    # CC BY-NC-SA，非商用
    "whisper-small-ht-mk": Model("Sporer/sherpa-onnx-whisper-small-haitian-misterkissi-int8", "whisper", _w_plain(), 2,
                                 "Whisper small ht (misterkissi)", kw={"language": "ht"}),
    "whisper-medium-ht": Model("Sporer/sherpa-onnx-whisper-medium-haitian-phatjmo-int8", "whisper", _w_plain(), 2,
                               "Whisper medium ht (phatjmo)", kw={"language": "ht"}),
    "nemo-fc-hr": Model("Sporer/sherpa-onnx-stt-hr-fastconformer-hybrid-large-pc-int8", "transducer", _TR_INT8, 4, "NeMo FastConformer hr"),
    "indic600-ne": Model("Sporer/sherpa-onnx-indic-conformer-600m-ctc-ne-int8", "nemo_ctc", _CTC_INT8, 4, "IndicConformer 600M CTC ne"),
    # Indic-Transcribe Canary：src/tgt 传 "en"，tokens 里 <|en|> 已对应尼泊尔语（sherpa C++ 只认 en/es/de/fr）
    "indic-canary-ne": Model("Sporer/sherpa-onnx-indic-canary-ne-int8", "nemo_canary",
                             {"encoder": "encoder.int8.onnx", "encoder_data": "encoder.int8.onnx.data",
                              "decoder": "decoder.int8.onnx", "tokens": "tokens.txt"},
                             4, "Indic Canary ne", kw={"src": "en", "tgt": "en"}),
    "nemo-ctc-bn": Model("Sporer/sherpa-onnx-nemo-fastconformer-ctc-bn-int8", "nemo_ctc", _CTC_INT8, 2, "NeMo FastConformer CTC bn"),
    "shenava-rizeh-fa": Model("mah92/sherpa-onnx-nemo-ctc-fa-shenava-rizeh-v1.0-non-streaming-int8-2026-06-26", "nemo_ctc",
                              _CTC_INT8, 2, "Shenava Rizeh fa (32M)", in_app=False),
    "shenava-koochik-fa": Model("mah92/sherpa-onnx-nemo-ctc-fa-shenava-koochik-v1.0-non-streaming-int8-2026-06-26", "nemo_ctc",
                                _CTC_INT8, 2, "Shenava Koochik fa", in_app=False),
    "whisper-small": Model("csukuangfj/sherpa-onnx-whisper-small", "whisper", _w("small"), 2, "Whisper small"),
    # ---- 2026 新模型 ----
    # FireRedASR2 CTC：中英 + 20 多种方言，单文件 CTC
    "fire-red-asr2-ctc": Model("csukuangfj2/sherpa-onnx-fire-red-asr2-ctc-zh_en-int8-2026-02-25", "fire_red_ctc",
                               _CTC_INT8, 4, "FireRedASR2 CTC", in_app=False),
    # Cohere Transcribe 2B：14 种语言，必须指定语言（按 COHERE_LANGS 传入，与软件按当前语言传入一致）；
    # encoder 权重在 encoder.int8.onnx.data，与 .onnx 同目录即可
    # NVIDIA Canary 1B v2（25 种欧洲语言，可指定源语言）社区 sherpa 导出，int8 约 1.4 GB，附导出脚本
    "canary-1b-v2": Model("fussraider/canary-1b-v2-sherpa-onnx-int8", "canary",
                          {"encoder": "encoder.int8.onnx", "decoder": "decoder.int8.onnx", "tokens": "tokens.txt"},
                          4, "Canary 1B v2", in_app=False),
    "cohere-transcribe": Model("csukuangfj2/sherpa-onnx-cohere-transcribe-14-lang-int8-2026-04-01", "cohere",
                               {"encoder": "encoder.int8.onnx", "encoder_data": "encoder.int8.onnx.data",
                                "decoder": "decoder.int8.onnx", "tokens": "tokens.txt"},
                               4, "Cohere Transcribe 2B"),
    # Cohere Transcribe 2.0 Nano（450M，约 0.5 GB）：自行转成 sherpa 双图布局并托管；encoder/decoder 的外部权重都要与 .onnx 同目录。
    # 只进 sherpa 1.13.x 下实测不低于 2B 的 9 个语种（中日丢字、希波阿被 6 token/秒截断，见 SherpaConfig.cpp kCohereNano）。
    # int4 版（melser 的 W4A8）在软件里已被 int8 版取代，只留作对照：同样 9 个语种 ORT 直跑 int8 平均低 0.14pp（95% CI 0.04~0.26），体积只大 35 MB
    "cohere-nano": Model("Sporer/sherpa-onnx-cohere-transcribe-2.0-nano-int4", "cohere",
                         {"encoder": "encoder.onnx", "encoder_data": "encoder.onnx.data",
                          "decoder": "decoder.onnx", "decoder_data": "decoder.onnx.data", "tokens": "tokens.txt"},
                         4, "Cohere Transcribe 2 Nano (int4)", in_app=False),
    "cohere-nano-int8": Model("Sporer/sherpa-onnx-cohere-transcribe-2.0-nano-int8", "cohere",
                              {"encoder": "encoder.onnx", "encoder_data": "encoder.onnx.data",
                               "decoder": "decoder.onnx", "decoder_data": "decoder.onnx.data", "tokens": "tokens.txt"},
                              4, "Cohere Transcribe 2 Nano"),
    # Moonshine v2：sherpa-onnx 对超过约 9.5 秒的音频直接返回空结果（en/uk 实测一致），
    # 9 秒以内的英文 WER 9.6% 也不如现有 Moonshine v1（8.8%），不进软件，只留作对照
    "moonshine-v2-en": Model("csukuangfj2/sherpa-onnx-moonshine-base-en-quantized-2026-02-27", "moonshine_v2",
                             {"encoder": "encoder_model.ort", "decoder": "decoder_model_merged.ort", "tokens": "tokens.txt"},
                             4, "Moonshine v2 base en", in_app=False),
    # 软件的 "1600+ languages" 分组里已有
    "omnilingual-300m": Model("csukuangfj/sherpa-onnx-omnilingual-asr-1600-languages-300M-ctc-int8-2025-11-12",
                              "omnilingual", _CTC_INT8, 4, "Omnilingual 300M"),
    "omnilingual-1b": Model("csukuangfj/sherpa-onnx-omnilingual-asr-1600-languages-1B-ctc-int8-2025-11-12",
                            "omnilingual", _CTC_INT8, 4, "Omnilingual 1B"),
    # ---- 候选：给只有一两个模型的语种补备选（软件中尚无）----
    "omnilingual-v2-1b": Model("csukuangfj2/sherpa-onnx-omnilingual-asr-1600-languages-1B-ctc-v2-int8-2026-02-05",
                               "omnilingual", _CTC_INT8, 4, "Omnilingual 1B v2", in_app=False),
    "whisper-medium": Model("csukuangfj/sherpa-onnx-whisper-medium", "whisper", _w("medium"), 2, "Whisper medium", in_app=False),
    "whisper-turbo": Model("csukuangfj/sherpa-onnx-whisper-turbo", "whisper", _w("turbo"), 2, "Whisper large-v3 turbo",
                           in_app=False),
    "dolphin-small": Model("csukuangfj/sherpa-onnx-dolphin-small-ctc-multi-lang-int8-2025-04-02", "dolphin", _CTC_INT8, 4,
                           "Dolphin small", in_app=False),
    "dolphin-base": Model("csukuangfj/sherpa-onnx-dolphin-base-ctc-multi-lang-int8-2025-04-02", "dolphin", _CTC_INT8, 4,
                          "Dolphin base", in_app=False),
    # AI4Bharat 单语 IndicConformer large（hybrid CTC/RNNT 的 CTC 头），约 140 MB
    "indic-large-hi": Model("daxpatel235/sherpa-onnx-indicconformer-hi-ctc-int8", "nemo_ctc", _CTC_INT8, 4,
                            "IndicConformer large hi"),
    "indic-large-ta": Model("csndhanasekar/sherpa-onnx-indicconformer-ta-int8", "nemo_ctc", _CTC_INT8, 4,
                            "IndicConformer large ta", in_app=False),
    "indic-large-te": Model("csndhanasekar/sherpa-onnx-indicconformer-te-int8", "nemo_ctc", _CTC_INT8, 4,
                            "IndicConformer large te", in_app=False),
    "indic-large-ml": Model("csndhanasekar/sherpa-onnx-indicconformer-ml-int8", "nemo_ctc", _CTC_INT8, 4,
                            "IndicConformer large ml", in_app=False),
}

# AI4Bharat IndicConformer 600M 多语言的逐语种导出（每种约 200 MB，共用一个 tokens.txt）
_INDIC_MULTI = "parismitaglobalsolutions/indicconformer-sherpa-onnx"
for _code in ("hi", "as", "bn", "gu", "kn", "ml", "mr", "ne", "pa", "sa", "sd", "ta", "te", "ur"):
    MODELS[f"indic-multi-{_code}"] = Model(_INDIC_MULTI, "nemo_ctc", {"model": f"{_code}/model.int8.onnx", "tokens": "tokens.txt"},
                                           4, f"IndicConformer multi {_code}", in_app=_code == "hi")
# 软件里的 id 与 HF 仓库名不同的模型：导出 model_benchmarks.json 时用软件的 id
APP_IDS = {"indic-multi-hi": _INDIC_MULTI + "@hi"}


# Cohere Transcribe 支持的语种 -> 语言代码（与 SherpaConfig.cpp 的 cohereLanguageCode 一致）
COHERE_LANGS: dict[str, str] = {
    "English": "en", "French": "fr", "German": "de", "Italian": "it", "Spanish": "es", "Portuguese": "pt",
    "Greek": "el", "Dutch": "nl", "Polish": "pl", "Chinese": "zh", "Japanese": "ja", "Korean": "ko",
    "Vietnamese": "vi", "Arabic": "ar",
}


# ---- 实时字幕（流式）候选模型：bench.py --streaming 单独测试，结果另出排行榜 ----
# 软件里实时字幕的识别器只用 CPU、线程数 min(2, 主模型线程数 / 2)，这里统一按 2 线程测。
# 只收 C++ 端能加载的流式架构：Transducer / Zipformer CTC / Paraformer / T-one CTC。

MODELS.update({
    "s-zh-en-2023": Model("csukuangfj/sherpa-onnx-streaming-zipformer-bilingual-zh-en-2023-02-20", "online_transducer",
                          _tr("encoder-epoch-99-avg-1.int8.onnx", "decoder-epoch-99-avg-1.onnx",
                              "joiner-epoch-99-avg-1.int8.onnx"), 2, "Zipformer 流式 zh-en 2023"),
    "s-zh-2025": Model("csukuangfj/sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30", "online_transducer",
                       _tr("encoder.int8.onnx", "decoder.onnx", "joiner.int8.onnx"), 2, "Zipformer 流式 zh 2025"),
    "s-ctc-zh-2025": Model("csukuangfj/sherpa-onnx-streaming-zipformer-ctc-zh-int8-2025-06-30", "online_ctc",
                           _CTC_INT8, 2, "Zipformer CTC 流式 zh 2025"),
    "s-small-ctc-zh": Model("csukuangfj/sherpa-onnx-streaming-zipformer-small-ctc-zh-int8-2025-04-01", "online_ctc",
                            _CTC_INT8, 2, "Zipformer CTC 流式 zh small"),
    "s-paraformer-zh-en": Model("csukuangfj/sherpa-onnx-streaming-paraformer-bilingual-zh-en", "online_paraformer",
                                {"encoder": "encoder.int8.onnx", "decoder": "decoder.int8.onnx", "tokens": "tokens.txt"},
                                2, "Paraformer 流式 zh-en"),
    "s-paraformer-yue": Model("csukuangfj/sherpa-onnx-streaming-paraformer-trilingual-zh-cantonese-en", "online_paraformer",
                              {"encoder": "encoder.int8.onnx", "decoder": "decoder.int8.onnx", "tokens": "tokens.txt"},
                              2, "Paraformer 流式 zh-yue-en"),
    "s-en-2023": Model("csukuangfj/sherpa-onnx-streaming-zipformer-en-2023-06-26", "online_transducer",
                       _tr("encoder-epoch-99-avg-1-chunk-16-left-128.int8.onnx",
                           "decoder-epoch-99-avg-1-chunk-16-left-128.int8.onnx",
                           "joiner-epoch-99-avg-1-chunk-16-left-128.int8.onnx"), 2, "Zipformer 流式 en 2023"),
    "s-en-kroko": Model("csukuangfj/sherpa-onnx-streaming-zipformer-en-kroko-2025-08-06", "online_transducer",
                        _TR_FP32, 2, "Kroko 流式 en"),
    "s-nemo-en-480": Model("csukuangfj/sherpa-onnx-nemo-streaming-fast-conformer-transducer-en-480ms-int8",
                           "online_transducer", _TR_INT8, 2, "NeMo FastConformer 流式 en 480ms"),
    "s-nemotron-en": Model("csukuangfj2/sherpa-onnx-nemotron-speech-streaming-en-0.6b-560ms-int8-2026-04-25",
                           "online_transducer", _TR_INT8, 2, "Nemotron Speech 流式 en 0.6B"),
    "s-nemotron35": Model("csukuangfj2/sherpa-onnx-nemotron-3.5-asr-streaming-0.6b-560ms-int8-2026-06-11",
                          "online_transducer", _TR_INT8, 2, "Nemotron 3.5 流式 0.6B (en/ja)"),
    "s-parakeet-en": Model("csukuangfj2/sherpa-onnx-nemo-parakeet-unified-en-0.6b-int8-streaming-560ms",
                           "online_transducer", _TR_INT8, 2, "Parakeet Unified 流式 en 0.6B"),
    "s-fr-2023": Model("shaojieli/sherpa-onnx-streaming-zipformer-fr-2023-04-14", "online_transducer",
                       _tr("encoder-epoch-29-avg-9-with-averaged-model.int8.onnx",
                           "decoder-epoch-29-avg-9-with-averaged-model.onnx",
                           "joiner-epoch-29-avg-9-with-averaged-model.int8.onnx"), 2, "Zipformer 流式 fr 2023"),
    "s-fr-kroko": Model("csukuangfj/sherpa-onnx-streaming-zipformer-fr-kroko-2025-08-06", "online_transducer",
                        _TR_FP32, 2, "Kroko 流式 fr"),
    "s-de-kroko": Model("csukuangfj/sherpa-onnx-streaming-zipformer-de-kroko-2025-08-06", "online_transducer",
                        _TR_FP32, 2, "Kroko 流式 de"),
    "s-es-kroko": Model("csukuangfj/sherpa-onnx-streaming-zipformer-es-kroko-2025-08-06", "online_transducer",
                        _TR_FP32, 2, "Kroko 流式 es"),
    "s-ru-vosk": Model("csukuangfj/sherpa-onnx-streaming-zipformer-small-ru-vosk-int8-2025-08-16", "online_transducer",
                       _tr("encoder.int8.onnx", "decoder.onnx", "joiner.int8.onnx"), 2, "Vosk 流式 ru small"),
    "s-t-one-ru": Model("csukuangfj/sherpa-onnx-streaming-t-one-russian-2025-09-08", "t_one_ctc",
                        {"model": "model.onnx", "tokens": "tokens.txt"}, 2, "T-one 流式 ru"),
    "s-ko-2024": Model("k2-fsa/sherpa-onnx-streaming-zipformer-korean-2024-06-16", "online_transducer",
                       _tr("encoder-epoch-99-avg-1.int8.onnx", "decoder-epoch-99-avg-1.onnx",
                           "joiner-epoch-99-avg-1.int8.onnx"), 2, "Zipformer 流式 ko"),
    "s-bn-vosk": Model("csukuangfj2/sherpa-onnx-streaming-zipformer-bn-vosk-2026-02-09", "online_transducer",
                       _TR_FP32, 2, "Vosk 流式 bn"),
})

_S8 = "zipformer-streaming-8lang"
# 语言 -> 流式候选，软件当前使用的见 STREAMING_CURRENT
STREAMING: dict[str, list[str]] = {
    "Chinese":    ["s-zh-en-2023", "s-zh-2025", "s-ctc-zh-2025", "s-small-ctc-zh", "s-paraformer-zh-en",
                   "s-paraformer-yue", _S8],
    "English":    ["s-en-2023", "s-en-kroko", "s-nemo-en-480", "s-nemotron-en", "s-nemotron35", "s-parakeet-en",
                   "s-zh-en-2023", "s-paraformer-zh-en", "s-ctc-zh-2025", "s-zh-2025", _S8],
    "Cantonese":  ["s-paraformer-yue"],
    "French":     ["s-fr-2023", "s-fr-kroko"],
    "German":     ["s-de-kroko"],
    "Spanish":    ["s-es-kroko"],
    "Russian":    [_S8, "s-ru-vosk", "s-t-one-ru"],
    "Korean":     ["s-ko-2024"],
    "Japanese":   [_S8, "s-nemotron35"],
    "Arabic":     [_S8],
    "Thai":       [_S8],
    "Vietnamese": [_S8],
    "Indonesian": [_S8],
    "Bengali":    ["s-bn-vosk"],
}
# 软件当前的伴随模型（对照 ModelRegistry::StreamingModelFor）
STREAMING_CURRENT: dict[str, str] = {
    "Chinese": "s-paraformer-zh-en", "Cantonese": "s-paraformer-yue", "English": "s-en-kroko",
    "French": "s-fr-kroko", "German": "s-de-kroko", "Spanish": "s-es-kroko", "Russian": "s-ru-vosk",
    "Bengali": "s-bn-vosk", "Korean": "s-ko-2024",
    "Arabic": _S8, "Indonesian": _S8, "Japanese": _S8, "Thai": _S8, "Vietnamese": _S8,
}


CANARY_LANGS = {"Croatian": "hr", "Hungarian": "hu", "Slovenian": "sl", "English": "en", "German": "de"}


def create_recognizer(key: str, models_root, language: str = ""):
    """按 ModelRegistry::GetConfig 的参数构建识别器（CPU）。返回 (recognizer, is_online)。
    language 只对需要指定语种的模型（Cohere）有效，传软件语言名。"""
    import sherpa_onnx as so

    m = MODELS[key]
    d = models_root / m.dir
    f = {role: str(d / rel) for role, rel in m.files.items()}
    R, t = so.OfflineRecognizer, m.threads
    if m.arch == "paraformer":
        return R.from_paraformer(paraformer=f["model"], tokens=f["tokens"], num_threads=t), False
    if m.arch == "zipformer_ctc":
        return R.from_zipformer_ctc(model=f["model"], tokens=f["tokens"], num_threads=t), False
    if m.arch == "nemo_ctc":
        return R.from_nemo_ctc(model=f["model"], tokens=f["tokens"], num_threads=t), False
    if m.arch == "dolphin":
        return R.from_dolphin_ctc(model=f["model"], tokens=f["tokens"], num_threads=t), False
    if m.arch == "omnilingual":
        return R.from_omnilingual_asr_ctc(model=f["model"], tokens=f["tokens"], num_threads=t), False
    if m.arch == "wenet_ctc":
        return R.from_wenet_ctc(model=f["model"], tokens=f["tokens"], num_threads=t), False
    if m.arch == "sense_voice":
        # SenseVoiceFiles 默认 language="auto"、use_itn=true
        return R.from_sense_voice(model=f["model"], tokens=f["tokens"], language="auto", use_itn=True, num_threads=t), False
    if m.arch == "transducer":
        # 软件不设 model_type，由模型元数据自动识别（icefall / NeMo 都走这里）
        return R.from_transducer(encoder=f["encoder"], decoder=f["decoder"], joiner=f["joiner"], tokens=f["tokens"],
                                 num_threads=t, model_type=""), False
    if m.arch == "online_transducer":
        return so.OnlineRecognizer.from_transducer(tokens=f["tokens"], encoder=f["encoder"], decoder=f["decoder"],
                                                   joiner=f["joiner"], num_threads=t), True
    if m.arch == "online_ctc":
        return so.OnlineRecognizer.from_zipformer2_ctc(tokens=f["tokens"], model=f["model"], num_threads=t), True
    if m.arch == "online_paraformer":
        return so.OnlineRecognizer.from_paraformer(tokens=f["tokens"], encoder=f["encoder"], decoder=f["decoder"],
                                                   num_threads=t), True
    if m.arch == "t_one_ctc":
        return so.OnlineRecognizer.from_t_one_ctc(tokens=f["tokens"], model=f["model"], num_threads=t), True
    if m.arch == "whisper":
        # C++ 的 OfflineWhisperModelConfig.language 默认空串（自动识别语言），
        # Python 包装默认 "en"，这里必须显式传空串才与软件一致。
        # 单语种微调模型在 kw 里固定语言：软件按当前语言传代码，选中该语种时就是它
        return R.from_whisper(encoder=f["encoder"], decoder=f["decoder"], tokens=f["tokens"],
                              language=m.kw.get("language", ""), num_threads=t), False
    if m.arch == "moonshine":
        return R.from_moonshine(preprocessor=f["preprocessor"], encoder=f["encoder"],
                                uncached_decoder=f["uncached_decoder"], cached_decoder=f["cached_decoder"],
                                tokens=f["tokens"], num_threads=t), False
    if m.arch == "moonshine_v2":
        return R.from_moonshine_v2(encoder=f["encoder"], decoder=f["decoder"], tokens=f["tokens"], num_threads=t), False
    if m.arch == "fire_red":
        return R.from_fire_red_asr(encoder=f["encoder"], decoder=f["decoder"], tokens=f["tokens"], num_threads=t), False
    if m.arch == "fire_red_ctc":
        return R.from_fire_red_asr_ctc(model=f["model"], tokens=f["tokens"], num_threads=t), False
    if m.arch == "cohere":
        return R.from_cohere_transcribe(encoder=f["encoder"], decoder=f["decoder"], tokens=f["tokens"],
                                        language=COHERE_LANGS[language], num_threads=t), False
    if m.arch == "nemo_canary":
        return R.from_nemo_canary(encoder=f["encoder"], decoder=f["decoder"], tokens=f["tokens"],
                                  src_lang=m.kw["src"], tgt_lang=m.kw["tgt"], num_threads=t), False
    if m.arch == "canary":
        # sherpa C++ 的 Canary 只认 en/es/de/fr 四个语种名（其它语种名会把提示词拼错，输出夹杂 <|hr|> 等控制符并反复循环）；
        # 但语种 token 是按 tokens.txt 里的字符串查的，把目标语种和 <|es|> 的 id 对调，再传 es 即可转写任意语种
        code = CANARY_LANGS[language]
        tokens = f["tokens"]
        if code not in ("en", "es", "de", "fr"):
            lines = open(tokens, encoding="utf-8").read().split("\n")
            pos = {l.rsplit(" ", 1)[0]: i for i, l in enumerate(lines) if " " in l}
            a, b = pos["<|es|>"], pos[f"<|{code}|>"]
            (sa, ia), (sb, ib) = lines[a].rsplit(" ", 1), lines[b].rsplit(" ", 1)
            lines[a], lines[b] = f"{sb} {ia}", f"{sa} {ib}"
            tokens = str(d / f"tokens_{code}.txt")
            open(tokens, "w", encoding="utf-8", newline="").write("\n".join(lines))
            code = "es"
        return R.from_nemo_canary(encoder=f["encoder"], decoder=f["decoder"], tokens=tokens,
                                  src_lang=code, tgt_lang=code, num_threads=t), False
    if m.arch == "qwen3":
        return R.from_qwen3_asr(conv_frontend=f["conv_frontend"], encoder=f["encoder"], decoder=f["decoder"],
                                tokenizer=f["tokenizer"], num_threads=t), False
    if m.arch == "funasr_nano":
        # user_prompt 用 C++ 默认值（全角冒号），Python 包装的默认值是半角
        return R.from_funasr_nano(encoder_adaptor=f["encoder_adaptor"], llm=f["llm"], embedding=f["embedding"],
                                  tokenizer=str(d / "Qwen3-0.6B"), user_prompt="语音转写：", num_threads=t), False
    raise KeyError(m.arch)
