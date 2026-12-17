#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "services/UpdateManager.h"
#include "ui/models/UpdateStatusModel.h"

// ---- 版本比较：只有真的更新才算有新版本 ----

TEST(UpdateVersion, NewerPatchMinorAndMajorAreNewer) {
    EXPECT_TRUE(UpdateManager::isNewer("1.2.1", "1.2.0"));
    EXPECT_TRUE(UpdateManager::isNewer("1.3.0", "1.2.9"));
    EXPECT_TRUE(UpdateManager::isNewer("2.0.0", "1.9.9"));
}

TEST(UpdateVersion, EqualOrOlderIsNotNewer) {
    EXPECT_FALSE(UpdateManager::isNewer("1.2.0", "1.2.0"));
    EXPECT_FALSE(UpdateManager::isNewer("1.1.9", "1.2.0"));
}

TEST(UpdateVersion, LeadingVIsIgnoredOnEitherSide) {
    EXPECT_TRUE(UpdateManager::isNewer("v1.2.1", "1.2.0"));
    EXPECT_TRUE(UpdateManager::isNewer("1.2.1", "v1.2.0"));
    EXPECT_FALSE(UpdateManager::isNewer("V1.2.0", "v1.2.0"));
}

TEST(UpdateVersion, ComparesNumericallyNotAsText) {
    // 按字符串比 "1.10.0" < "1.9.0"，按版本号比才对
    EXPECT_TRUE(UpdateManager::isNewer("1.10.0", "1.9.0"));
    EXPECT_FALSE(UpdateManager::isNewer("1.9.0", "1.10.0"));
}

TEST(UpdateVersion, UnparsableVersionsFallBackToTextComparison) {
    // 和原来的行为一致：解析不出版本号时按字符串比
    EXPECT_TRUE(UpdateManager::isNewer("beta-b", "beta-a"));
    EXPECT_FALSE(UpdateManager::isNewer("beta-a", "beta-b"));
}

// ---- 关于页的更新状态：文字、按钮、进度条 ----

using State = UpdateStatusModel::State;

TEST(UpdateStatus, StartsIdleWithNothingShown) {
    UpdateStatusModel m;
    const auto v = m.view();
    EXPECT_EQ(m.state(), State::Idle);
    EXPECT_TRUE(v.text.isEmpty());
    EXPECT_TRUE(v.checkEnabled);
    EXPECT_FALSE(v.installVisible);
    EXPECT_FALSE(v.progressVisible);
}

TEST(UpdateStatus, CheckingDisablesTheCheckButton) {
    UpdateStatusModel m;
    m.startCheck();
    EXPECT_EQ(m.state(), State::Checking);
    EXPECT_FALSE(m.view().checkEnabled);
    EXPECT_EQ(m.view().text, "Checking for updates...");
}

TEST(UpdateStatus, UpToDateShowsTheCurrentVersion) {
    UpdateStatusModel m;
    m.startCheck();
    m.upToDate("1.4.0");
    EXPECT_EQ(m.state(), State::UpToDate);
    EXPECT_TRUE(m.view().checkEnabled);
    EXPECT_FALSE(m.view().installVisible);
    EXPECT_EQ(m.view().text, "You are on the latest version (1.4.0)");
}

TEST(UpdateStatus, AvailableOffersInstallAndKeepsCheckUsable) {
    UpdateStatusModel m;
    m.startCheck();
    m.available("1.5.0");
    EXPECT_EQ(m.state(), State::Available);
    EXPECT_TRUE(m.view().installVisible);
    EXPECT_TRUE(m.view().checkEnabled);
    EXPECT_EQ(m.view().text, "New version 1.5.0 is available");
}

TEST(UpdateStatus, FailureShowsTheReasonAndAllowsRetry) {
    UpdateStatusModel m;
    m.startCheck();
    m.failed("Host not found");
    EXPECT_EQ(m.state(), State::Failed);
    EXPECT_TRUE(m.view().checkEnabled);
    EXPECT_FALSE(m.view().installVisible);
    EXPECT_EQ(m.view().text, "Check failed: Host not found");
}

TEST(UpdateStatus, AutomaticStartupCheckResultsStayInvisible) {
    // 启动时的自动检查没有经过关于页，结果到达时关于页什么都不该显示（也不能弹"已是最新"）
    UpdateStatusModel m;
    m.upToDate("1.4.0");
    EXPECT_EQ(m.state(), State::Idle);
    m.available("1.5.0");
    EXPECT_EQ(m.state(), State::Idle);
    m.failed("x");
    EXPECT_EQ(m.state(), State::Idle);
    EXPECT_TRUE(m.view().text.isEmpty());
}

TEST(UpdateStatus, IsManualCheckOnlyWhileTheUserIsDrivingIt) {
    // 宿主据此决定要不要再弹自动检查的那个对话框：页面自己在显示结果时就不弹，避免重复
    UpdateStatusModel m;
    EXPECT_FALSE(m.isUserDriven());
    m.startCheck();
    EXPECT_TRUE(m.isUserDriven());
    m.available("1.5.0");
    EXPECT_TRUE(m.isUserDriven());
    m.startDownload();
    EXPECT_TRUE(m.isUserDriven());
}

TEST(UpdateStatus, DownloadShowsProgressInPercent) {
    UpdateStatusModel m;
    m.startCheck();
    m.available("1.5.0");
    m.startDownload();
    EXPECT_EQ(m.state(), State::Downloading);
    EXPECT_TRUE(m.view().progressVisible);
    EXPECT_FALSE(m.view().checkEnabled);
    EXPECT_FALSE(m.view().installVisible);

    m.progress(25, 100);
    EXPECT_EQ(m.view().percent, 25);
    m.progress(1500, 6000);
    EXPECT_EQ(m.view().percent, 25);
    m.progress(6000, 6000);
    EXPECT_EQ(m.view().percent, 100);
}

TEST(UpdateStatus, UnknownTotalSizeMeansIndeterminateProgress) {
    UpdateStatusModel m;
    m.startCheck();
    m.available("1.5.0");
    m.startDownload();
    m.progress(500, 0);
    EXPECT_EQ(m.view().percent, -1);
    m.progress(500, -1);
    EXPECT_EQ(m.view().percent, -1);
}

TEST(UpdateStatus, ProgressNeverLeavesZeroToHundred) {
    UpdateStatusModel m;
    m.startCheck();
    m.available("1.5.0");
    m.startDownload();
    m.progress(200, 100);
    EXPECT_EQ(m.view().percent, 100);
    m.progress(-5, 100);
    EXPECT_EQ(m.view().percent, 0);
}

TEST(UpdateStatus, FinishingTheDownloadHidesTheProgressBar) {
    UpdateStatusModel m;
    m.startCheck();
    m.available("1.5.0");
    m.startDownload();
    m.progress(50, 100);
    m.downloadFinished();
    EXPECT_FALSE(m.view().progressVisible);
    EXPECT_TRUE(m.view().checkEnabled);
    EXPECT_EQ(m.view().text, "Update downloaded");
}

TEST(UpdateStatus, ADownloadErrorGoesToFailedAndAllowsRetry) {
    UpdateStatusModel m;
    m.startCheck();
    m.available("1.5.0");
    m.startDownload();
    m.failed("Connection reset");
    EXPECT_EQ(m.state(), State::Failed);
    EXPECT_FALSE(m.view().progressVisible);
    EXPECT_TRUE(m.view().checkEnabled);
}

TEST(UpdateStatus, CheckingAgainClearsThePreviousResult) {
    UpdateStatusModel m;
    m.startCheck();
    m.available("1.5.0");
    m.startCheck();
    EXPECT_EQ(m.state(), State::Checking);
    EXPECT_FALSE(m.view().installVisible);
}


// ---- 更新包校验 ----

TEST(UpdateDigest, RejectsAFileThatDoesNotMatchAndSkipsWhenThereIsNoDigest) {
    QTemporaryDir dir;
    QFile f(dir.filePath("pkg.bin"));
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write("abc");
    f.close();
    const QString good = "sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    EXPECT_TRUE(UpdateManager::verifyDigest(f.fileName(), good).isEmpty());
    EXPECT_FALSE(UpdateManager::verifyDigest(f.fileName(), "sha256:00").isEmpty());
    EXPECT_TRUE(UpdateManager::verifyDigest(f.fileName(), QString()).isEmpty());
}

// ---- macOS 更新脚本：用假的 hdiutil/ditto/open 在本机 bash 里真跑一遍成功和失败两条路 ----

namespace {

void writeStub(const QString& dir, const QString& name, const QString& body)
{
    QFile f(dir + "/" + name);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write(("#!/bin/bash\n" + body + "\n").toUtf8());
    f.close();
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

// Windows 上 PATH 里的 bash 常是 System32 下的 WSL，看不到 B:/ 这类路径，只认 Git for Windows 自带的
QString findBash()
{
#ifdef Q_OS_WIN
    const QString git = QStandardPaths::findExecutable("git");
    if (git.isEmpty()) return {};
    QDir root(QFileInfo(git).absolutePath());
    root.cdUp();
    for (const char* rel : { "bin/bash.exe", "usr/bin/bash.exe" }) {
        const QString path = root.absoluteFilePath(rel);
        if (QFileInfo::exists(path)) return path;
    }
    return {};
#else
    return QStandardPaths::findExecutable("bash");
#endif
}

struct MacUpdateRun {
    QString targetVersion;   // 跑完后 .app 里的 VERSION 文件内容
    QString opened;          // open 被调用的参数（每行一次）
    QString log;
    bool dmgKept = false;
    bool oldLeft = false;
};

// failMoveAside：假的 mv 在「把旧 app 改名成 .old」时失败，模拟被系统拒绝修改应用包
// appNeverExits：假的 kill 一直报告旧进程还活着
MacUpdateRun runMacUpdateScript(bool failMoveAside, bool* ran, bool appNeverExits = false)
{
    *ran = false;
    MacUpdateRun r;
    const QString bash = findBash();
    if (bash.isEmpty()) return r;

    QTemporaryDir root;
    if (!root.isValid()) return r;
    const QString base = root.path();
    const QString stubs = base + "/stubs", home = base + "/home", target = base + "/ImeAudio.app";
    QDir().mkpath(stubs);
    QDir().mkpath(home);
    QDir().mkpath(target);
    QFile v(target + "/VERSION");
    v.open(QIODevice::WriteOnly); v.write("old"); v.close();
    const QString dmg = base + "/new.dmg";
    QFile d(dmg); d.open(QIODevice::WriteOnly); d.write("dmg"); d.close();
    const QString openLog = base + "/open.log";

    // attach：在 -mountpoint 指定的目录里放一个新版 app
    writeStub(stubs, "hdiutil",
        "if [ \"$1\" = attach ]; then\n"
        "  while [ $# -gt 0 ]; do [ \"$1\" = -mountpoint ] && MP=\"$2\"; shift; done\n"
        "  mkdir -p \"$MP/ImeAudio.app\"; echo -n new > \"$MP/ImeAudio.app/VERSION\"\n"
        "fi\nexit 0");
    writeStub(stubs, "ditto", "cp -R \"$1\" \"$2\"");
    writeStub(stubs, "open", "echo \"$@\" >> \"" + openLog + "\"");
    writeStub(stubs, "osascript", "exit 0");
    // 用 BASH_ENV 注入 shell 函数而不是 PATH 里放假 mv：Git for Windows 的 bash 启动时会把 /usr/bin 提到 PATH 最前，
    // 真 mv.exe 排在桩目录前面，假 mv 根本不会被调用；函数优先级高于 PATH 查找，各平台行为一致
    const QString bashEnv = base + "/bashenv.sh";
    QByteArray fakes;
    if (failMoveAside)
        fakes += "mv() { case \"$2\" in *.old) echo 'mv: Operation not permitted' >&2; return 1;; esac; command mv \"$@\"; }\n";
    if (appNeverExits)
        fakes += "kill() { return 0; }\nsleep() { :; }\n";
    if (!fakes.isEmpty()) {
        QFile be(bashEnv);
        be.open(QIODevice::WriteOnly);
        be.write(fakes);
        be.close();
    }

    const QString script = UpdateManager::macUpdaterScript(999999, dmg, target);
    QFile sf(base + "/update.sh");
    sf.open(QIODevice::WriteOnly); sf.write(script.toUtf8()); sf.close();

    QProcess p;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PATH", stubs + QDir::listSeparator() + env.value("PATH"));
    env.insert("HOME", home);
    if (!fakes.isEmpty()) env.insert("BASH_ENV", bashEnv);
    p.setProcessEnvironment(env);
    p.start(bash, { base + "/update.sh" });
    if (!p.waitForFinished(20000)) { p.kill(); return r; }

    *ran = true;
    QFile tv(target + "/VERSION");
    if (tv.open(QIODevice::ReadOnly)) r.targetVersion = QString::fromUtf8(tv.readAll());
    QFile ol(openLog);
    if (ol.open(QIODevice::ReadOnly)) r.opened = QString::fromUtf8(ol.readAll());
    QFile lg(home + "/Library/Logs/ImeAudio_update.log");
    if (lg.open(QIODevice::ReadOnly)) r.log = QString::fromUtf8(lg.readAll());
    r.dmgKept = QFile::exists(dmg);
    r.oldLeft = QFile::exists(target + ".old");
    return r;
}

}

TEST(MacUpdaterScript, ReplacesTheAppAndCleansUpWhenEverythingWorks) {
    bool ran = false;
    const MacUpdateRun r = runMacUpdateScript(false, &ran);
    if (!ran) GTEST_SKIP() << "no bash";
    EXPECT_EQ(r.targetVersion, "new");
    EXPECT_FALSE(r.dmgKept);
    EXPECT_FALSE(r.oldLeft);
    EXPECT_TRUE(r.log.contains("update ok")) << qPrintable(r.log);
    EXPECT_FALSE(r.opened.contains(".dmg"));
    EXPECT_TRUE(r.opened.contains("ImeAudio.app"));
}

// 以前这条路一声不吭：旧版没被换掉，脚本照样 open 它，用户只看到「更新完还是旧版」
TEST(MacUpdaterScript, WhenTheOldAppCannotBeMovedItIsKeptLoggedAndTheDmgIsOpened) {
    bool ran = false;
    const MacUpdateRun r = runMacUpdateScript(true, &ran);
    if (!ran) GTEST_SKIP() << "no bash";
    EXPECT_EQ(r.targetVersion, "old");
    EXPECT_TRUE(r.dmgKept);
    EXPECT_FALSE(r.oldLeft);
    EXPECT_TRUE(r.log.contains("update FAILED")) << qPrintable(r.log);
    EXPECT_TRUE(r.log.contains("Operation not permitted")) << qPrintable(r.log);
    EXPECT_TRUE(r.opened.contains("new.dmg")) << qPrintable(r.opened);
    EXPECT_FALSE(r.opened.contains("ImeAudio.app")) << qPrintable(r.opened);
}

TEST(MacUpdaterScript, GivesUpWithoutTouchingTheAppWhenTheOldProcessNeverExits) {
    bool ran = false;
    const MacUpdateRun r = runMacUpdateScript(false, &ran, true);
    if (!ran) GTEST_SKIP() << "no bash";
    EXPECT_EQ(r.targetVersion, "old");
    EXPECT_TRUE(r.dmgKept);
    EXPECT_TRUE(r.log.contains("did not exit")) << qPrintable(r.log);
    EXPECT_TRUE(r.opened.contains("new.dmg")) << qPrintable(r.opened);
    EXPECT_FALSE(r.opened.contains("ImeAudio.app")) << qPrintable(r.opened);
}
