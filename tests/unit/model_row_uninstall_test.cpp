#include <gtest/gtest.h>
#include <QPalette>
#include <QPoint>
#include <QRect>

#include "ui/delegates/ModelInfoDelegate.h"
#include "ui/models/ModelDownloadTracker.h"

using Action = ModelInfoDelegate::Action;
using State = ModelDownloadTracker::State;

namespace {
const QRect kRow(0, 100, 700, 58);
QPoint insideAction() { return ModelInfoDelegate::actionRect(kRow).center(); }
QPoint onModelName() { return ModelInfoDelegate::columns(kRow).name.center(); }
}

TEST(ModelRowUninstall, InstalledIdleRowOffersUninstallInTheFeatureColumn) {
    EXPECT_EQ(ModelInfoDelegate::actionAt(kRow, insideAction(), State::None, true), Action::Uninstall);
}

TEST(ModelRowUninstall, NotInstalledRowHasNoButton) {
    EXPECT_EQ(ModelInfoDelegate::actionAt(kRow, insideAction(), State::None, false), Action::None);
}

TEST(ModelRowUninstall, DownloadStatesKeepTheirOwnActionsEvenIfInstalled) {
    // GPU 版下载中时 CPU 版可能已装好：这一格仍是取消/重试，不能变成卸载
    EXPECT_EQ(ModelInfoDelegate::actionAt(kRow, insideAction(), State::Downloading, true), Action::Cancel);
    EXPECT_EQ(ModelInfoDelegate::actionAt(kRow, insideAction(), State::Failed, true), Action::Retry);
    EXPECT_EQ(ModelInfoDelegate::actionAt(kRow, insideAction(), State::Extracting, true), Action::None);
}

TEST(ModelRowUninstall, ClickingElsewhereOnTheRowIsNotUninstall) {
    EXPECT_EQ(ModelInfoDelegate::actionAt(kRow, onModelName(), State::None, true), Action::None);
}

TEST(ModelRowUninstall, OldCallersWithoutInstalledFlagStillGetNoUninstall) {
    EXPECT_EQ(ModelInfoDelegate::actionAt(kRow, insideAction(), State::None), Action::None);
}

TEST(ModelRowUninstall, SlideOffsetRunsFromNothingToTheWholeColumn) {
    constexpr int w = 96;
    EXPECT_EQ(ModelInfoDelegate::slideOffset(w, 0.0), 0);
    EXPECT_EQ(ModelInfoDelegate::slideOffset(w, 1.0), w);
    int prev = 0;
    for (int i = 0; i <= 20; ++i) {
        const int off = ModelInfoDelegate::slideOffset(w, i / 20.0);
        EXPECT_GE(off, prev);
        prev = off;
    }
}

TEST(ModelRowUninstall, SlideOffsetIsClampedOutsideZeroToOne) {
    EXPECT_EQ(ModelInfoDelegate::slideOffset(96, -0.5), 0);
    EXPECT_EQ(ModelInfoDelegate::slideOffset(96, 3.0), 96);
}

TEST(ModelRowUninstall, IconTurnsRedOnlyWhileHovered) {
    const QPalette pal;
    const QColor idle = ModelInfoDelegate::uninstallIconColor(pal, false);
    const QColor hot = ModelInfoDelegate::uninstallIconColor(pal, true);
    EXPECT_NE(idle, hot);
    EXPECT_GT(hot.red(), hot.green());
    EXPECT_GT(hot.red(), hot.blue());
}
