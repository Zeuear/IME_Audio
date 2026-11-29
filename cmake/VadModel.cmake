# silero_vad_v6.onnx：configure 时下载到构建目录，构建后复制到程序旁。
# 用 Silero VAD v6.3（MIT）。旧的 k2-fsa 导出版是 v4：干净录音里约 8% 的静音帧会被判成语音，音量一低升到 20% 以上，
# 误报的静音会被切成句子送去识别。v5/v6 与 sherpa-onnx 的 v5 接口兼容，不需要改识别代码。
# 文件名带版本号：已安装的用户目录里可能留着旧的 silero_vad.onnx，不换名会被 ensureVadModel 当成「已就绪」继续用 v4
#   imeaudio_deploy_vad_model(<t>)

set(VAD_MODEL_URL "https://github.com/snakers4/silero-vad/raw/v6.3/src/silero_vad/data/silero_vad.onnx")
set(VAD_MODEL_DIR "${CMAKE_BINARY_DIR}/sherpa/vad")
set(VAD_MODEL_PATH "${VAD_MODEL_DIR}/silero_vad_v6.onnx")

# v6.3 标签下 silero_vad.onnx 的 SHA256，防止下载损坏或被篡改
set(VAD_MODEL_SHA256 "f6f4407b41e05e277e7f5cfd9b9ae957b1dfe763c6076a934734c0b448e09b31" CACHE STRING "Expected SHA256 of silero_vad_v6.onnx")

if(NOT EXISTS "${VAD_MODEL_PATH}")
    message(STATUS "Downloading silero_vad_v6.onnx ...")
    file(MAKE_DIRECTORY "${VAD_MODEL_DIR}")

    if(VAD_MODEL_SHA256)
        file(DOWNLOAD "${VAD_MODEL_URL}" "${VAD_MODEL_PATH}"
            EXPECTED_HASH SHA256=${VAD_MODEL_SHA256}
            SHOW_PROGRESS
            TLS_VERIFY ON)
    else()
        file(DOWNLOAD "${VAD_MODEL_URL}" "${VAD_MODEL_PATH}"
            SHOW_PROGRESS
            TLS_VERIFY ON)
    endif()

    if(NOT EXISTS "${VAD_MODEL_PATH}")
        message(FATAL_ERROR "Failed to download silero_vad_v6.onnx from ${VAD_MODEL_URL}")
    endif()
else()
    message(STATUS "silero_vad_v6.onnx already exists, skip downloading.")
endif()

function(imeaudio_deploy_vad_model target)
    # 落点必须与 AppPaths::vadModelFile() 的解析结果一致：macOS 上是 bundle 的
    # Contents/Resources，其它平台是可执行文件同级目录。
    if(APPLE)
        set(_vad_dest_dir "$<TARGET_BUNDLE_CONTENT_DIR:${target}>/Resources/sherpa/vad")
    else()
        set(_vad_dest_dir "$<TARGET_FILE_DIR:${target}>/sherpa/vad")
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${_vad_dest_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${VAD_MODEL_PATH}"
            "${_vad_dest_dir}/silero_vad_v6.onnx"
        COMMENT "Copying silero_vad_v6.onnx to output directory"
    )
endfunction()
