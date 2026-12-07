# 发布暂存目录：`cmake --install build --config Release --prefix <dir>`
#
# 为什么不直接打包 app/Release：它是开发输出目录，里面混着测试程序、gtest 输出、日志、锁文件、
# 本机下载的 CUDA provider（400+ MB）以及运行期生成的用户数据。这里按「白名单」把发行内容
# 装进一个干净目录，安装包（installer.iss）和绿色版 zip 都从它取，不再靠 Excludes / Remove-Item 事后清理。
#
# 全部规则归入 ImeAudioRuntime 组件：googletest、libarchive 等第三方子工程也带 install() 规则，
# 必须用 --component ImeAudioRuntime 只装自己的，否则头文件和 .lib 会混进发行目录。
#   imeaudio_configure_install(<t>)   # 仅 Windows；macOS / Linux 的打包由 CI 另行负责
include_guard(GLOBAL)

function(imeaudio_configure_install target)
    if(NOT WIN32)
        return()
    endif()

    install(TARGETS ${target} RUNTIME DESTINATION . COMPONENT ImeAudioRuntime)
    foreach(_lib IN LISTS _sherpa_runtime_libs)
        install(FILES "${_lib}" DESTINATION . COMPONENT ImeAudioRuntime)
    endforeach()
    install(FILES "$<TARGET_FILE:kissfft>" DESTINATION . COMPONENT ImeAudioRuntime)
    if(_worker_file)
        install(FILES "${_worker_file}" DESTINATION . RENAME "${_worker_name}" COMPONENT ImeAudioRuntime)
    endif()
    install(FILES "${VAD_MODEL_PATH}" DESTINATION sherpa/vad COMPONENT ImeAudioRuntime)
    install(FILES "${IMEAUDIO_WINDOWS_QT_CONF}" DESTINATION . COMPONENT ImeAudioRuntime)

    # VC++ 运行库随程序放（app-local），用户机器不必先装 vc_redist
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ".")
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_COMPONENT ImeAudioRuntime)
    include(InstallRequiredSystemLibraries)

    _imeaudio_find_qt_tool(_windeployqt windeployqt)
    if(NOT _windeployqt)
        message(FATAL_ERROR "windeployqt not found, cannot create a deployable install tree")
    endif()
    list(JOIN IMEAUDIO_WINDEPLOYQT_ARGS " " _deploy_args)
    install(CODE "
        execute_process(
            COMMAND \"${_windeployqt}\" --release --no-compiler-runtime ${_deploy_args}
                    --plugindir \"\${CMAKE_INSTALL_PREFIX}/plugins\"
                    \"\${CMAKE_INSTALL_PREFIX}/$<TARGET_FILE_NAME:${target}>\"
            RESULT_VARIABLE _deploy_result)
        if(NOT _deploy_result EQUAL 0)
            message(FATAL_ERROR \"windeployqt failed (\${_deploy_result})\")
        endif()
    " COMPONENT ImeAudioRuntime)
endfunction()
