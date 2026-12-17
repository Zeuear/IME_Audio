#pragma once

// @brief 本机 Ollama 的安装检测与启动，各平台实现在 src/platform/<os>/OllamaApp_<os>.*
bool isOllamaInstalled();
// 只负责拉起进程；服务是否就绪由调用方轮询
bool launchOllama();
