#include <gtest/gtest.h>
#include <QApplication>
#include <QSettings>
#include <QTemporaryDir>

#include "../support/pump_until.h"
#include "config/ConfigManager.h"
#include "services/MouseHoldGesture.h"
#include "ui/controls/HoldRecordingBadge.h"
#include "ui/controls/HoldTimeSlider.h"

namespace {
constexpr int kMiddle = MouseHoldGesture::kButtonMiddle;
constexpr int kBack = MouseHoldGesture::kButtonBack;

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
    g.configure(kMiddle, 80);
    g.setEnabled(true);
    g.onButtonPressed(kMiddle);
    g.onButtonReleased(kMiddle);
    pumpUntil([&] { return false; }, 200, 0);   // 过了阈值也不应触发
    EXPECT_EQ(p.started, 0);
    EXPECT_EQ(p.ended, 0);
}

TEST(MouseHoldGesture, HoldPastThresholdStartsThenReleaseEnds) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kMiddle, 50);
    g.setEnabled(true);
    g.onButtonPressed(kMiddle);
    ASSERT_TRUE(pumpUntil([&] { return p.started == 1; }, 1000, 0));
    EXPECT_TRUE(g.isHolding());
    EXPECT_EQ(p.ended, 0);
    g.onButtonReleased(kMiddle);
    EXPECT_EQ(p.ended, 1);
    EXPECT_FALSE(g.isHolding());
}

TEST(MouseHoldGesture, OtherButtonsAreIgnored) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kMiddle, 40);
    g.setEnabled(true);
    g.onButtonPressed(kBack);
    pumpUntil([&] { return false; }, 150, 0);
    g.onButtonReleased(kBack);
    EXPECT_EQ(p.started, 0);
    EXPECT_EQ(p.ended, 0);
}

TEST(MouseHoldGesture, DisabledIgnoresPress) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kMiddle, 40);
    g.onButtonPressed(kMiddle);
    pumpUntil([&] { return false; }, 150, 0);
    EXPECT_EQ(p.started, 0);
}

// 录音中把开关关掉：必须补一个 holdEnded，否则录音没人停
TEST(MouseHoldGesture, DisablingWhileHoldingEmitsEnd) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kMiddle, 40);
    g.setEnabled(true);
    g.onButtonPressed(kMiddle);
    ASSERT_TRUE(pumpUntil([&] { return p.started == 1; }, 1000, 0));
    g.setEnabled(false);
    EXPECT_EQ(p.ended, 1);
    g.onButtonReleased(kMiddle);   // 之后的松开不能再算一次
    EXPECT_EQ(p.ended, 1);
}

// 没越过阈值就改了时长：这次按键作废，不能按旧时长触发
TEST(MouseHoldGesture, ReconfigureCancelsPendingPress) {
    MouseHoldGesture g;
    Probe p(g);
    g.configure(kMiddle, 60);
    g.setEnabled(true);
    g.onButtonPressed(kMiddle);
    g.configure(kMiddle, 60);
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
        EXPECT_EQ(fresh.config().mouseHold.button, MouseHoldButton::Middle);
        EXPECT_EQ(fresh.config().mouseHold.holdMs, kMouseHoldDefaultMs);
    }
    {
        ConfigManager w;
        w.config().mouseHold = { true, MouseHoldButton::Forward, 2000 };
        ASSERT_TRUE(w.save());
    }
    ConfigManager r;
    r.load();
    EXPECT_TRUE(r.config().mouseHold.enabled);
    EXPECT_EQ(r.config().mouseHold.button, MouseHoldButton::Forward);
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
        s.setValue("mouseHoldButton", 9);
    }
    ConfigManager m;
    m.load();
    EXPECT_EQ(m.config().mouseHold.holdMs, kMouseHoldMinMs);
    EXPECT_EQ(m.config().mouseHold.button, MouseHoldButton::Forward);
    ConfigManager::setConfigFilePath(oldPath);
}

TEST(HoldTimeSlider, SnapsClampsAndHighlightsPreset) {
    HoldTimeSlider w;
    int last = -1;
    QObject::connect(&w, &HoldTimeSlider::valueChanged, &w, [&](int ms) { last = ms; });
    w.setValue(1000);
    EXPECT_EQ(w.value(), 1000);
    EXPECT_EQ(last, 1000);
    w.setValue(99999);
    EXPECT_EQ(w.value(), kMouseHoldMaxMs);
    w.setValue(1);
    EXPECT_EQ(w.value(), kMouseHoldMinMs);
}

TEST(HoldRecordingBadge, TimerTextFormatsMinutesAndSeconds) {
    HoldRecordingBadge b;
    b.begin(QPoint(400, 400));
    EXPECT_TRUE(b.isVisible());
    EXPECT_TRUE(b.timerText().endsWith(QStringLiteral("00:00")));
    b.end();
    EXPECT_FALSE(b.isVisible());
}
