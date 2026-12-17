#include "utils/OllamaApp.h"
#include <QProcess>
#include <QStandardPaths>

namespace {
QString cliPath()
{
    return QStandardPaths::findExecutable(QStringLiteral("ollama"));
}
}

bool isOllamaInstalled()
{
    return !cliPath().isEmpty();
}

bool launchOllama()
{
    const QString cli = cliPath();
    return !cli.isEmpty() && QProcess::startDetached(cli, { QStringLiteral("serve") });
}
