# libuiohook：跨平台的全局键鼠钩子（Windows 低层钩子 / macOS CGEventTap / X11 XRecord）。
#   target_link_libraries(<t> PRIVATE uiohook)
#
# 用途：鼠标长按听写（MouseHook）。只在用户打开该功能时才安装钩子。
#
# 静态链接：许可证是 LGPL-3，本项目是 AGPL-3 且源码公开，用户可以自行修改并重新链接，
# 满足 LGPL 的重链接要求；静态后 Windows 不必多带 uiohook.dll、macOS 也不用把 dylib 塞进 bundle。
# 固定到具体提交并校验哈希：升级时两处一起改。
include(FetchContent)

FetchContent_Declare(imeaudio_uiohook_src
    URL https://github.com/kwhat/libuiohook/archive/1ebe3b43193d15b63d339613b8160017aa3facf7.zip
    URL_HASH SHA256=68116009ccaf3adeb5129676aa81d4961654c5a40d07c0688f38a759767e4b74
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

# 上游用 BUILD_SHARED_LIBS 决定动静态；只在这里强制静态，不能影响后面其它目标
set(_imeaudio_saved_shared "${BUILD_SHARED_LIBS}")
set(BUILD_SHARED_LIBS OFF)
FetchContent_MakeAvailable(imeaudio_uiohook_src)
set(BUILD_SHARED_LIBS "${_imeaudio_saved_shared}")

# 根 CMakeLists 全局定义了 UNICODE：上游 C 代码把 char 缓冲区传给 GetKeyboardLayoutName、RegOpenKeyEx 等，
# 在 UNICODE 下会被展开成宽字符版本（编译报 C4133），键盘布局探测会读到乱码。
# 它是按 ANSI 写的，所以只对这个目标取消定义
if(WIN32)
    target_compile_options(uiohook PRIVATE /UUNICODE /U_UNICODE)
endif()
