#include <gtest/gtest.h>
#include <QApplication>
#include <QSettings>
#include <QTemporaryDir>

#include "../support/pump_until.h"
#include "config/ConfigManager.h"
#include "services/MouseHoldGesture.h"
#include "ui/controls/HoldRecordingBadge.h"

namespace {
constexpr int kLeft = MouseHoldGesture::kButtonLeft;
constexpr int kOther = MouseHoldGesture::kButtonLeft + 1;   // 右键：手势只认左键，其它键必须被忽略

struct Probe {
    int started = 0;
    int ended = 0;
    explicit Probe(MouseHoldGesture& g) {
        QObject::connect(&g, &MouseHoldGesture::holdStarted, &g, [this]() { ++started; });
        QObject::connect(&g, &MouseHoldGesture::holdEnded, &g, [this]() { ++ended; });
    }
};
}

// 阈值前松开 = 普通点击，不能开始录音
TEST(MouseHoldGesture, ReleaseBeforeThresholdDoesNothing) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kLeft, 80);
    g.setEnabled(true);
    g.onButtonPressed(kLeft);
    g.onButtonReleased(kLeft);
    pumpUntil([&] { return false; }, 200, 0);   // 过了阈值也不应触发
    EXPECT_EQ(p.started, 0);
    EXPECT_EQ(p.ended, 0);
}

TEST(MouseHoldGesture, HoldPastThresholdStartsThenReleaseEnds) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kLeft, 50);
    g.setEnabled(true);
    g.onButtonPressed(kLeft);
    ASSERT_TRUE(pumpUntil([&] { return p.started == 1; }, 1000, 0));
    EXPECT_TRUE(g.isHolding());
    EXPECT_EQ(p.ended, 0);
    g.onButtonReleased(kLeft);
    EXPECT_EQ(p.ended, 1);
    EXPECT_FALSE(g.isHolding());
}

// 按住左键拖选文字、拖动窗口也是"按住超过阈值"：光标离开按下位置就是拖动，不是长按录音
TEST(MouseHoldGesture, DraggingWhileHeldDoesNotStartRecording) {
    MouseHoldGesture g;
    Probe p(g);
    QPoint cursor(100, 100);
    g.setCursorProvider([&] { return cursor; });
    g.configure(kLeft, 50);
    g.setEnabled(true);
    g.onButtonPressed(kLeft);
    cursor = QPoint(260, 108);   // 拖出去一段
    pumpUntil([&] { return false; }, 200, 0);
    g.onButtonReleased(kLeft);
    EXPECT_EQ(p.started, 0);
    EXPECT_EQ(p.ended, 0);
}

// 手按着不动时光标也会有几像素的抖动，不能因此判成拖动
TEST(MouseHoldGesture, SmallJitterStillCountsAsAHold) {
    MouseHoldGesture g;
    Probe p(g);
    QPoint cursor(100, 100);
    g.setCursorProvider([&] { return cursor; });
    g.configure(kLeft, 50);
    g.setEnabled(true);
    g.onButtonPressed(kLeft);
    cursor = QPoint(103, 101);
    ASSERT_TRUE(pumpUntil([&] { return p.started == 1; }, 1000, 0));
    g.onButtonReleased(kLeft);
    EXPECT_EQ(p.ended, 1);
}

// 上一次是拖动，不能影响下一次：松开后重新按住不动照常触发
TEST(MouseHoldGesture, AfterADragTheNextStationaryHoldStillWorks) {
    MouseHoldGesture g;
    Probe p(g);
    QPoint cursor(100, 100);
    g.setCursorProvider([&] { return cursor; });
    g.configure(kLeft, 50);
    g.setEnabled(true);
    g.onButtonPressed(kLeft);
    cursor = QPoint(300, 300);
    pumpUntil([&] { return false; }, 150, 0);
    g.onButtonReleased(kLeft);
    ASSERT_EQ(p.started, 0);

    g.onButtonPressed(kLeft);   // 光标停在 (300,300) 不动
    ASSERT_TRUE(pumpUntil([&] { return p.started == 1; }, 1000, 0));
    g.onButtonReleased(kLeft);
    EXPECT_EQ(p.ended, 1);
}

TEST(MouseHoldGesture, OtherButtonsAreIgnored) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kLeft, 40);
    g.setEnabled(true);
    g.onButtonPressed(kOther);
    pumpUntil([&] { return false; }, 150, 0);
    g.onButtonReleased(kOther);
    EXPECT_EQ(p.started, 0);
    EXPECT_EQ(p.ended, 0);
}

TEST(MouseHoldGesture, DisabledIgnoresPress) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kLeft, 40);
    g.onButtonPressed(kLeft);
    pumpUntil([&] { return false; }, 150, 0);
    EXPECT_EQ(p.started, 0);
}

// 录音中把开关关掉：必须补一个 holdEnded，否则录音没人停
TEST(MouseHoldGesture, DisablingWhileHoldingEmitsEnd) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kLeft, 40);
    g.setEnabled(true);
    g.onButtonPressed(kLeft);
    ASSERT_TRUE(pumpUntil([&] { return p.started == 1; }, 1000, 0));
    g.setEnabled(false);
    EXPECT_EQ(p.ended, 1);
    g.onButtonReleased(kLeft);   // 之后的松开不能再算一次
    EXPECT_EQ(p.ended, 1);
}

// 没越过阈值就改了时长：这次按键作废，不能按旧时长触发
TEST(MouseHoldGesture, ReconfigureCancelsPendingPress) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kLeft, 60);
    g.setEnabled(true);
    g.onButtonPressed(kLeft);
    g.configure(kLeft, 60);
    pumpUntil([&] { return false; }, 200, 0);
    EXPECT_EQ(p.started, 0);
}

TEST(MouseHoldConfig, DefaultsOffAndRoundTrips) {
    QTemporaryDir dir;
    const QString oldPath = ConfigManager::configFilePath();
    ConfigManager::setConfigFilePath(dir.filePath("hold.ini"));
    {
        ConfigManager fresh;
        fresh.load();
        EXPECT_FALSE(fresh.config().mouseHold.enabled);
        EXPECT_EQ(fresh.config().mouseHold.holdMs, kMouseHoldDefaultMs);
    }
    {
        ConfigManager w;
        w.config().mouseHold = { true, 2000 };
        ASSERT_TRUE(w.save());
    }
    ConfigManager r;
    r.load();
    EXPECT_TRUE(r.config().mouseHold.enabled);
    EXPECT_EQ(r.config().mouseHold.holdMs, 2000);
    ConfigManager::setConfigFilePath(oldPath);
}

// 手改配置文件写出范围外的值：夹回合法区间，否则滑块与实际时长对不上
TEST(MouseHoldConfig, OutOfRangeValuesAreClamped) {
    QTemporaryDir dir;
    const QString oldPath = ConfigManager::configFilePath();
    const QString path = dir.filePath("clamp.ini");
    ConfigManager::setConfigFilePath(path);
    {
        QSettings s(path, QSettings::IniFormat);
        s.setValue("mouseHoldMs", 10);
    }
    ConfigManager m;
    m.load();
    EXPECT_EQ(m.config().mouseHold.holdMs, kMouseHoldMinMs);
    ConfigManager::setConfigFilePath(oldPath);
}

TEST(HoldRecordingBadge, TimerTextFormatsMinutesAndSeconds) {
    HoldRecordingBadge b;
    b.begin(QPoint(400, 400));
    EXPECT_TRUE(b.isVisible());
    EXPECT_TRUE(b.timerText().endsWith(QStringLiteral("00:00")));
    b.end();
    // 结束时先淡出再隐藏：淡出期间仍可见，淡出结束后才真正消失
    EXPECT_TRUE(b.isVisible());
    pumpUntil([&] { return !b.isVisible(); }, 2000);
    EXPECT_FALSE(b.isVisible());
}
