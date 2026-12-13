#include <gtest/gtest.h>
#include <QApplication>
#include <QGuiApplication>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QElapsedTimer>
#include <QStringList>
#include <QTemporaryDir>
#include <QThread>

#include <vector>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "config/ConfigManager.h"
#include "ui/controls/ShortcutEdit.h"
#include "../support/native_desktop.h"

// 录制式快捷键输入框：用合成的鼠标/按键事件验证交互。
// 用 F22/F23 + 三个修饰键做测试组合，几乎不会和真实软件的全局热键冲突。

namespace {

constexpr Qt::KeyboardModifiers kAll = Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier;

struct Harness {
    ShortcutEdit edit;
    QStringList changes;
    Harness() {
        edit.resize(260, 30);
        QObject::connect(&edit, &ShortcutEdit::shortcutChanged, &edit, [this](const QString& s) { changes << s; });
    }
    void click(const QPoint& pos) {
        QMouseEvent press(QEvent::MouseButtonPress, pos, edit.mapToGlobal(pos), Qt::LeftButton, Qt::LeftButton, {});
        QApplication::sendEvent(&edit, &press);
    }
    void clickField() { click(QPoint(20, 15)); }
    void key(int k, Qt::KeyboardModifiers mods = {}) {
        QKeyEvent e(QEvent::KeyPress, k, mods);
        QApplication::sendEvent(&edit, &e);
    }
};

bool osHotkeyAvailable() {
#ifdef Q_OS_LINUX
    return QGuiApplication::platformName() == QLatin1String("xcb");
#else
    return true;
#endif
}

void pump(int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
}

#ifdef Q_OS_WIN
void pressGlobally(WORD key) {
    const WORD mods[] = { VK_CONTROL, VK_SHIFT, VK_MENU };
    std::vector<INPUT> in;
    auto add = [&](WORD vk, bool up) {
        INPUT i{};
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = vk;
        i.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
        in.push_back(i);
    };
    for (WORD m : mods) add(m, false);
    add(key, false);
    add(key, true);
    for (int i = 2; i >= 0; --i) add(mods[i], true);
    SendInput(static_cast<UINT>(in.size()), in.data(), sizeof(INPUT));
}
#endif

}  // namespace

TEST(ShortcutEdit, ClickThenKeyRecordsComboAndEmitsOnce) {
    Harness h;
    h.clickField();
    EXPECT_TRUE(h.edit.isRecording());
    h.key(Qt::Key_Control, Qt::ControlModifier);   // 只按修饰键不算完成
    EXPECT_TRUE(h.edit.isRecording());
    EXPECT_TRUE(h.changes.isEmpty());
    h.key(Qt::Key_F23, kAll);
    EXPECT_FALSE(h.edit.isRecording());
    EXPECT_EQ(h.edit.getShortCut(), QString("Ctrl+Shift+Alt+F23"));
    EXPECT_EQ(h.changes, QStringList{ "Ctrl+Shift+Alt+F23" });
}

TEST(ShortcutEdit, EscapeCancelsAndKeepsPreviousShortcut) {
    Harness h;
    h.edit.setShortCut("Ctrl+Shift+Alt+F22");
    h.clickField();
    h.key(Qt::Key_Escape);
    EXPECT_FALSE(h.edit.isRecording());
    EXPECT_EQ(h.edit.getShortCut(), QString("Ctrl+Shift+Alt+F22"));
    EXPECT_TRUE(h.changes.isEmpty());
}

TEST(ShortcutEdit, BackspaceClearsShortcut) {
    Harness h;
    h.edit.setShortCut("Ctrl+Shift+Alt+F22");
    h.clickField();
    h.key(Qt::Key_Backspace);
    EXPECT_FALSE(h.edit.isRecording());
    EXPECT_TRUE(h.edit.getShortCut().isEmpty());
    EXPECT_EQ(h.changes, QStringList{ QString() });
}

TEST(ShortcutEdit, UnsupportedKeyIsIgnoredAndRecordingContinues) {
    // 方向键、Tab 这类不在支持范围内：不能被当成设置成功，也不能中断录制
    Harness h;
    h.clickField();
    h.key(Qt::Key_Left, Qt::ControlModifier);
    h.key(Qt::Key_Tab);
    EXPECT_TRUE(h.edit.isRecording());
    EXPECT_TRUE(h.changes.isEmpty());
    EXPECT_TRUE(h.edit.getShortCut().isEmpty());
}

TEST(ShortcutEdit, LosingFocusWhileRecordingCancels) {
    Harness h;
    h.edit.setShortCut("Ctrl+Shift+Alt+F22");
    h.clickField();
    QFocusEvent out(QEvent::FocusOut, Qt::TabFocusReason);
    QApplication::sendEvent(&h.edit, &out);
    EXPECT_FALSE(h.edit.isRecording());
    EXPECT_EQ(h.edit.getShortCut(), QString("Ctrl+Shift+Alt+F22"));
    EXPECT_TRUE(h.changes.isEmpty());
}

TEST(ShortcutEdit, ClearButtonRemovesShortcut) {
    Harness h;
    h.edit.setShortCut("Ctrl+Shift+Alt+F22");
    h.click(QPoint(h.edit.width() - 8 - 9, 15));   // 右侧清除按钮中心
    EXPECT_TRUE(h.edit.getShortCut().isEmpty());
    EXPECT_FALSE(h.edit.isRecording());
    EXPECT_EQ(h.changes, QStringList{ QString() });
}

TEST(ShortcutEdit, LegacyConfigWithOnlyModifiersShowsAsUnset) {
    Harness h;
    h.edit.setShortCut("Ctrl+Alt");
    EXPECT_TRUE(h.edit.getShortCut().isEmpty());
    EXPECT_TRUE(h.changes.isEmpty());   // 回填不通知保存
}

TEST(ShortcutEdit, SetShortcutNormalisesLegacyWinAlias) {
    Harness h;
    h.edit.setShortCut("Win+Ctrl+Shift+F22");
    EXPECT_EQ(h.edit.getShortCut(), QString("Ctrl+Shift+Meta+F22"));
}

TEST(ShortcutEdit, ModifierKeyPressedEarlierCountsEvenIfMainKeyEventOmitsIt) {
    // 回归：修饰键按下事件里 modifiers() 可能不含自己（实测 Alt），主键事件也可能漏掉它；
    // 录制要自己记住按下过的修饰键，否则 Ctrl+Alt+Y 会被录成 Ctrl+Y。
    Harness h;
    h.clickField();
    h.key(Qt::Key_Alt);                       // modifiers() 为空
    h.key(Qt::Key_Control, Qt::ControlModifier);
    h.key(Qt::Key_F23, Qt::ControlModifier);  // 主键事件里没有 Alt
    EXPECT_EQ(h.edit.getShortCut(), QString("Ctrl+Alt+F23"));
}

TEST(ShortcutEdit, NonClearableIgnoresBackspaceAndHidesClearButton) {
    Harness h;
    h.edit.setClearable(false);
    h.edit.setShortCut("Ctrl+Shift+Alt+F22");
    h.click(QPoint(h.edit.width() - 8 - 9, 15));   // 没有清除按钮：这一下只是点在输入框上，进入录制
    EXPECT_EQ(h.edit.getShortCut(), QString("Ctrl+Shift+Alt+F22"));
    ASSERT_TRUE(h.edit.isRecording());
    h.key(Qt::Key_Backspace);
    EXPECT_TRUE(h.edit.isRecording());
    h.key(Qt::Key_Escape);
    EXPECT_EQ(h.edit.getShortCut(), QString("Ctrl+Shift+Alt+F22"));
    EXPECT_TRUE(h.changes.isEmpty());
}

TEST(ShortcutEdit, RegistersWithTheOperatingSystem) {
    if (!osHotkeyAvailable()) GTEST_SKIP() << "no X11 connection for global hotkeys";
    Harness h;
    h.edit.setShortCut("Ctrl+Shift+Alt+F22");
    EXPECT_FALSE(h.edit.hasConflict());
}

TEST(ShortcutEdit, ComboHeldByAnotherRegistrantIsReportedAsConflict) {
#ifndef Q_OS_WIN
    GTEST_SKIP() << "uses the Win32 hotkey table";
#else
    // QHotkey 在同一进程内对相同组合只登记一次（不会冲突），所以拿系统接口占住 F22，模拟别的程序
    ASSERT_TRUE(RegisterHotKey(nullptr, 0x5151, MOD_CONTROL | MOD_SHIFT | MOD_ALT | MOD_NOREPEAT, VK_F22));
    Harness h;
    h.edit.setShortCut("Ctrl+Shift+Alt+F22");
    EXPECT_TRUE(h.edit.hasConflict());
    EXPECT_EQ(h.edit.getShortCut(), QString("Ctrl+Shift+Alt+F22"));   // 配置仍保留，只是标红
    UnregisterHotKey(nullptr, 0x5151);
    h.edit.setShortCut("Ctrl+Shift+Alt+F22");
    EXPECT_FALSE(h.edit.hasConflict());
#endif
}

TEST(ShortcutEdit, RecordingReleasesTheOldComboAndRegistersTheNewOne) {
#ifndef Q_OS_WIN
    GTEST_SKIP() << "real key injection is Windows-only";
#else
    if (!nativeDesktopTests()) GTEST_SKIP() << "SendInput 会真按全局键，仅 IMEAUDIO_TEST_NATIVE=1 时运行";
    Harness h;
    int activated = 0;
    QObject::connect(&h.edit, &ShortcutEdit::hotkeyActivated, &h.edit, [&]() { ++activated; });
    h.edit.setShortCut("Ctrl+Shift+Alt+F22");
    ASSERT_FALSE(h.edit.hasConflict());

    pressGlobally(VK_F22);
    pump(300);
    // SendInput 在锁屏/非交互桌面（远程断开、CI 服务账户）下不会投递；此时无法验证，跳过而不是误报失败
    if (activated == 0) GTEST_SKIP() << "SendInput not delivered (locked or non-interactive desktop)";
    EXPECT_EQ(activated, 1) << "OS-level key press must trigger the registered hotkey";

    h.clickField();
    pressGlobally(VK_F22);
    pump(300);
    EXPECT_EQ(activated, 1) << "while recording the old hotkey must not fire";
    h.key(Qt::Key_F23, kAll);
    ASSERT_EQ(h.edit.getShortCut(), QString("Ctrl+Shift+Alt+F23"));
    ASSERT_FALSE(h.edit.hasConflict());

    pressGlobally(VK_F22);
    pump(300);
    EXPECT_EQ(activated, 1) << "old combo must be released after re-recording";
    pressGlobally(VK_F23);
    pump(300);
    EXPECT_EQ(activated, 2) << "new combo must be live";
#endif
}

TEST(ShortcutEdit, EscapeWhileRecordingRestoresTheOldHotkey) {
#ifndef Q_OS_WIN
    GTEST_SKIP() << "real key injection is Windows-only";
#else
    if (!nativeDesktopTests()) GTEST_SKIP() << "SendInput 会真按全局键，仅 IMEAUDIO_TEST_NATIVE=1 时运行";
    Harness h;
    int activated = 0;
    QObject::connect(&h.edit, &ShortcutEdit::hotkeyActivated, &h.edit, [&]() { ++activated; });
    h.edit.setShortCut("Ctrl+Shift+Alt+F22");
    pressGlobally(VK_F22);
    pump(300);
    if (activated == 0) GTEST_SKIP() << "SendInput not delivered (locked or non-interactive desktop)";
    h.clickField();
    h.key(Qt::Key_Escape);
    pressGlobally(VK_F22);
    pump(300);
    EXPECT_EQ(activated, 2) << "Esc must restore the old hotkey";
#endif
}

TEST(ShortcutEdit, RecordedComboSurvivesSaveAndRestart) {
    QTemporaryDir dir;
    const QString oldPath = ConfigManager::configFilePath();
    ConfigManager::setConfigFilePath(dir.filePath("hotkey.ini"));
    {
        ConfigManager writer;
        writer.load();
        Harness h;
        QObject::connect(&h.edit, &ShortcutEdit::shortcutChanged, &h.edit, [&](const QString& hotkey) {
            if (hotkey.isEmpty()) return;
            writer.config().hotkey = hotkey;
            writer.save();
        });
        h.clickField();
        h.key(Qt::Key_F23, kAll);
        ASSERT_EQ(h.changes, QStringList{ "Ctrl+Shift+Alt+F23" });
    }
    ConfigManager reader;
    reader.load();
    EXPECT_EQ(reader.config().hotkey, QString("Ctrl+Shift+Alt+F23"));

    Harness restarted;
    restarted.edit.setShortCut(reader.config().hotkey);
    EXPECT_EQ(restarted.edit.getShortCut(), QString("Ctrl+Shift+Alt+F23"));
    if (osHotkeyAvailable()) EXPECT_FALSE(restarted.edit.hasConflict());
    EXPECT_TRUE(restarted.changes.isEmpty());
    ConfigManager::setConfigFilePath(oldPath);
}

TEST(ShortcutEdit, DefaultHotkeyRegistersOnAFreshConfig) {
    QTemporaryDir dir;
    const QString oldPath = ConfigManager::configFilePath();
    ConfigManager::setConfigFilePath(dir.filePath("fresh.ini"));
    {
        ConfigManager m;
        m.load();
        Harness h;
        h.edit.setShortCut(m.config().hotkey);
        EXPECT_EQ(h.edit.getShortCut(), m.config().hotkey);
        EXPECT_FALSE(h.edit.getShortCut().isEmpty());
    }
    ConfigManager::setConfigFilePath(oldPath);
}
