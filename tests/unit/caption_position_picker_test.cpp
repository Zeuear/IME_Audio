#include <gtest/gtest.h>
#include <cstdlib>
#include <QApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScreen>
#include <QThread>

#include "../support/pump_until.h"
#include "ui/controls/CaptionPositionPicker.h"
#include "ui/controls/CaptionPreview.h"
#include "ui/controls/LiveOverlay.h"
#include "ui/format/CaptionPlacement.h"
#include "ui/models/LiveCaptionModel.h"

// 字幕位置：比例坐标的几何（纯函数）、设置页里可拖动的缩略屏幕、以及悬浮窗按比例坐标真正落位。

namespace {

using namespace CaptionPlacement;

const QRect kGeo(0, 0, 1920, 1040);   // 1080p 去掉任务栏后的可用区域
const QSize kCard(300, 80);

// 悬浮窗的卡片是否已经落在比例坐标 p 对应的位置（误差 1px 内）
bool cardAt(LiveOverlay& o, const QRect& geo, const QPointF& p) {
    const QRect real = o.cardRect().toAlignedRect().translated(o.pos());
    const QRect want = CaptionPlacement::cardRect(geo, o.targetCardSize().toSize(), p);
    return o.isSettled() && std::abs(real.x() - want.x()) <= 1 && std::abs(real.y() - want.y()) <= 1;
}

void pump(int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
}

struct Harness {
    CaptionPositionPicker picker;
    int chosen = 0, previews = 0, ended = 0;
    QPointF lastChosen, lastPreview;
    Harness() {
        picker.setScreenGeometry(kGeo);
        picker.resize(300, picker.idealHeight(300));
        QObject::connect(&picker, &CaptionPositionPicker::placementChosen, &picker, [this](const QPointF& p) { ++chosen; lastChosen = p; });
        QObject::connect(&picker, &CaptionPositionPicker::previewRequested, &picker, [this](const QPointF& p) { ++previews; lastPreview = p; });
        QObject::connect(&picker, &CaptionPositionPicker::previewEnded, &picker, [this]() { ++ended; });
    }
    void mouse(QEvent::Type type, const QPointF& pos, Qt::MouseButtons buttons, Qt::KeyboardModifiers mods = {}) {
        const Qt::MouseButton b = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
        QMouseEvent e(type, pos, picker.mapToGlobal(pos.toPoint()), b, buttons, mods);
        QApplication::sendEvent(&picker, &e);
    }
    void press(const QPointF& pos, Qt::KeyboardModifiers m = {}) { mouse(QEvent::MouseButtonPress, pos, Qt::LeftButton, m); }
    void move(const QPointF& pos, Qt::KeyboardModifiers m = {}) { mouse(QEvent::MouseMove, pos, Qt::LeftButton, m); }
    void release(const QPointF& pos, Qt::KeyboardModifiers m = {}) { mouse(QEvent::MouseButtonRelease, pos, Qt::NoButton, m); }
    void key(int k) {
        QKeyEvent e(QEvent::KeyPress, k, Qt::NoModifier);
        QApplication::sendEvent(&picker, &e);
    }
    // 把字幕条中心放到缩略图里的某点：先按在条上，再拖过去
    void dragBarCenterTo(const QPointF& target, Qt::KeyboardModifiers m = {}) {
        const QPointF from = picker.barRect().center();
        press(from, m);
        move(target, m);
        release(target, m);
    }
};

}  // namespace

// ---------- 比例坐标的几何 ----------

TEST(CaptionPlacementGeometry, PresetsLandWhereTheOldSixSlotsDid) {
    for (const bool top : { false, true }) {
        for (int align = 0; align < 3; ++align) {
            const QRect r = cardRect(kGeo, kCard, fromPreset(top, align));
            if (align == 0) EXPECT_EQ(r.left(), kGeo.left() + kSideMargin);
            if (align == 2) EXPECT_EQ(r.right() + 1, kGeo.right() + 1 - kSideMargin);
            if (align == 1) EXPECT_NEAR(r.center().x() + 0.5, kGeo.center().x() + 0.5, 1.5);
            if (top) EXPECT_EQ(r.top(), kGeo.top() + kEdgeMargin);
            else EXPECT_EQ(r.bottom() + 1, kGeo.bottom() + 1 - kEdgeMargin);
            EXPECT_EQ(r.size(), kCard);
        }
    }
    EXPECT_EQ(defaultPlacement(), QPointF(0.5, 1.0));
}

TEST(CaptionPlacementGeometry, CardAlwaysStaysOnScreen) {
    for (double x = -0.5; x <= 1.5; x += 0.25) {
        for (double y = -0.5; y <= 1.5; y += 0.25) {
            const QRect r = cardRect(kGeo, kCard, QPointF(x, y));
            EXPECT_GE(r.left(), kGeo.left() + kSideMargin) << x << "," << y;
            EXPECT_LE(r.right() + 1, kGeo.right() + 1 - kSideMargin) << x << "," << y;
            EXPECT_GE(r.top(), kGeo.top() + kEdgeMargin) << x << "," << y;
            EXPECT_LE(r.bottom() + 1, kGeo.bottom() + 1 - kEdgeMargin) << x << "," << y;
        }
    }
    // 卡片比屏幕还大也不崩，贴着左上角
    const QRect big = cardRect(QRect(0, 0, 200, 100), QSize(500, 300), QPointF(0.5, 0.5));
    EXPECT_EQ(big.topLeft(), QPoint(kSideMargin, kEdgeMargin));
}

TEST(CaptionPlacementGeometry, EdgeLineStaysPutWhenTheCardGrowsAtTheTwoEnds) {
    // 贴上沿/下沿时，字幕逐字变长贴边的那条线不能动，否则卡片会抖
    const QPointF upper(0.5, 0.0), lower(0.5, 1.0);
    EXPECT_TRUE(atTop(upper));
    EXPECT_FALSE(atTop(lower));
    EXPECT_EQ(cardRect(kGeo, QSize(300, 60), upper).top(), cardRect(kGeo, QSize(300, 140), upper).top());
    EXPECT_EQ(cardRect(kGeo, QSize(300, 60), lower).bottom(), cardRect(kGeo, QSize(300, 140), lower).bottom());
}

TEST(CaptionPlacementGeometry, YIsTheShareOfTheTravelRangeSoMiddleIsCenteredForAnyCardHeight) {
    // 缩略图把手比真实字幕高得多：y=0.5 必须在任何卡片高度下都落在屏幕正中，不能偏高半个高度差
    const double midY = kGeo.top() + kGeo.height() / 2.0;
    for (const int hgt : { 40, 120, 290, 600 }) {
        const QRect r = cardRect(kGeo, QSize(400, hgt), QPointF(0.5, 0.5));
        EXPECT_NEAR(r.center().y() + 0.5, midY, 1.5) << hgt;
        for (double y = 0.0; y <= 1.0; y += 0.1) {
            const QRect q = cardRect(kGeo, QSize(400, hgt), QPointF(0.5, y));
            EXPECT_NEAR(fromCardCenter(kGeo, QSize(400, hgt), QPointF(960, q.center().y() + 0.5)).y(), y, 0.01) << hgt << " " << y;
        }
    }
    // 把手和真实字幕在同一个比例下，中心落点只差一个高度差的（非线性）插值，居中时完全一致
    const QRect handle = cardRect(kGeo, QSize(700, 290), QPointF(0.5, 0.5));
    const QRect real = cardRect(kGeo, QSize(440, 120), QPointF(0.5, 0.5));
    EXPECT_NEAR(handle.center().y(), real.center().y(), 1.5);
    EXPECT_NEAR(handle.center().x(), real.center().x(), 1.5);
}

TEST(CaptionPlacementGeometry, FromCardCenterRoundTrips) {
    for (const QPointF c : { QPointF(960, 520), QPointF(700, 300), QPointF(1300, 800), QPointF(500, 700) }) {
        const QRect r = cardRect(kGeo, kCard, fromCardCenter(kGeo, kCard, c));
        EXPECT_NEAR(r.center().x() + 0.5, c.x(), 1.5) << c.x() << "," << c.y();
        EXPECT_NEAR(r.center().y() + 0.5, c.y(), 1.5) << c.x() << "," << c.y();
    }
}

TEST(CaptionPlacementGeometry, CardCenterIsContinuousAcrossTheMidline) {
    // 过了屏幕中线，贴边的线从「上沿」换成「下沿」，但卡片位置不能跳
    const double mid = kGeo.top() + kGeo.height() / 2.0;
    const QRect above = cardRect(kGeo, kCard, fromCardCenter(kGeo, kCard, QPointF(900, mid - 4)));
    const QRect below = cardRect(kGeo, kCard, fromCardCenter(kGeo, kCard, QPointF(900, mid + 4)));
    EXPECT_NEAR(below.center().y() - above.center().y(), 8, 2);
}

TEST(CaptionPlacementGeometry, XIsTheShareOfTheTravelRangeSoItIsIndependentOfCardWidth) {
    // 缩略图里的把手比真实卡片大：x 必须是「在可移动范围里的比例」，两边的左/中/右才一一对应
    for (const QSize card : { QSize(220, 60), QSize(440, 120), QSize(700, 200) }) {
        EXPECT_EQ(cardRect(kGeo, card, QPointF(0, 1)).left(), kGeo.left() + kSideMargin);
        EXPECT_EQ(cardRect(kGeo, card, QPointF(1, 1)).right() + 1, kGeo.right() + 1 - kSideMargin);
        EXPECT_NEAR(cardRect(kGeo, card, QPointF(0.5, 1)).center().x() + 0.5, kGeo.center().x() + 0.5, 1.5);
        // 范围里任意一点都能拖到：没有死区
        for (double x = 0.0; x <= 1.0; x += 0.1)
            EXPECT_NEAR(fromCardCenter(kGeo, card, QPointF(cardRect(kGeo, card, QPointF(x, 0.2)).center().x() + 0.5, 300)).x(), x, 0.01) << card.width() << " " << x;
    }
}

TEST(CaptionPlacementGeometry, SnapPullsTowardCenterAndEdgesButNotFromFarAway) {
    const QPointF mid(kGeo.center().x() + 3, kGeo.bottom() - kEdgeMargin - kCard.height() / 2.0 - 4);
    const auto near = snap(kGeo, kCard, fromCardCenter(kGeo, kCard, mid), 12);
    EXPECT_EQ(near.x, SnapX::Center);
    EXPECT_EQ(near.y, SnapY::Bottom);
    EXPECT_DOUBLE_EQ(near.placement.x(), 0.5);
    EXPECT_DOUBLE_EQ(near.placement.y(), 1.0);

    // 靠近左下角：吸到 (0, 1)
    const QPointF corner(kGeo.left() + kSideMargin + kCard.width() / 2.0 + 5, kGeo.bottom() - kEdgeMargin - kCard.height() / 2.0 - 4);
    const auto c = snap(kGeo, kCard, fromCardCenter(kGeo, kCard, corner), 12);
    EXPECT_EQ(c.x, SnapX::Left);
    EXPECT_EQ(c.y, SnapY::Bottom);
    EXPECT_EQ(c.placement, QPointF(0.0, 1.0));

    // 离得远不吸，位置原样
    const QPointF p = fromCardCenter(kGeo, kCard, QPointF(700, 300));
    const auto far = snap(kGeo, kCard, p, 12);
    EXPECT_EQ(far.x, SnapX::None);
    EXPECT_EQ(far.y, SnapY::None);
    EXPECT_EQ(far.placement, p);
}

TEST(CaptionPlacementGeometry, SnapsToTheVerticalMiddleOfTheScreen) {
    const double midY = kGeo.top() + kGeo.height() / 2.0;
    for (const double dy : { -6.0, -2.0, 3.0, 6.0 }) {
        const auto r = snap(kGeo, kCard, fromCardCenter(kGeo, kCard, QPointF(500, midY + dy)), 12);
        EXPECT_EQ(r.y, SnapY::Middle) << dy;
        const QRect card = cardRect(kGeo, kCard, r.placement);
        EXPECT_NEAR(card.center().y() + 0.5, midY, 1.5) << dy;
    }
    // 横向没靠近任何位置时，只吸竖向
    const auto r = snap(kGeo, kCard, fromCardCenter(kGeo, kCard, QPointF(700, midY + 4)), 12);
    EXPECT_EQ(r.x, SnapX::None);
    EXPECT_EQ(r.y, SnapY::Middle);
}

TEST(CaptionPlacementGeometry, LegacyAnchorKeepsTheCardWhereItWas) {
    // 老版本的拖动位置：锚点是卡片中线 × 贴边那条线
    const QSize nominal(220, 60);
    const QRect bottom = cardRect(kGeo, nominal, fromLegacyAnchor(kGeo, false, QPoint(800, 900)));
    EXPECT_NEAR(bottom.bottom() + 1, 900, 2);
    EXPECT_NEAR(bottom.center().x() + 0.5, 800, 2);
    const QRect top = cardRect(kGeo, nominal, fromLegacyAnchor(kGeo, true, QPoint(1200, 150)));
    EXPECT_NEAR(top.top(), 150, 2);
    EXPECT_NEAR(top.center().x() + 0.5, 1200, 2);
}

// ---------- 设置页里的可拖动缩略屏幕 ----------

TEST(CaptionPositionPicker, HeightFollowsTheScreenAspectAndIsCapped) {
    Harness h;
    // 控件外围有黑边，所以比较的是里面那块屏幕的宽高比，而不是整个控件
    h.picker.resize(300, h.picker.idealHeight(300));
    const QRectF screen = h.picker.screenRect();
    EXPECT_NEAR(screen.height() / screen.width(), double(kGeo.height()) / kGeo.width(), 0.01);
    h.picker.setScreenGeometry(QRect(0, 0, 1080, 1920));   // 竖屏：缩略屏幕不无限长高
    EXPECT_LE(h.picker.idealHeight(300), 220);
}

TEST(CaptionPositionPicker, FixesItsOwnHeightWhenTheWidthChanges) {
    // 设置页在 QTabWidget 里，布局不会替它按宽度算高度，所以得自己跟着宽度走
    CaptionPositionPicker picker;
    picker.setScreenGeometry(kGeo);
    picker.show();   // 没显示出来的控件不会收到 resizeEvent
    picker.resize(400, 50);
    EXPECT_EQ(picker.minimumHeight(), picker.idealHeight(400));
    EXPECT_EQ(picker.maximumHeight(), picker.idealHeight(400));
    picker.resize(200, 50);
    EXPECT_EQ(picker.height(), picker.idealHeight(200));
    picker.setScreenGeometry(QRect(0, 0, 1600, 1000));   // 换了比例的屏幕
    EXPECT_EQ(picker.height(), picker.idealHeight(200));
}

TEST(CaptionPositionPicker, ThumbnailKeepsTheRealScreenAspect) {
    Harness h;
    const QRectF s = h.picker.screenRect();
    EXPECT_NEAR(s.width() / s.height(), double(kGeo.width()) / kGeo.height(), 0.02);
    h.picker.setScreenGeometry(QRect(0, 0, 1600, 1000));
    h.picker.resize(300, h.picker.idealHeight(300));
    const QRectF s2 = h.picker.screenRect();
    EXPECT_NEAR(s2.width() / s2.height(), 1.6, 0.02);
}

TEST(CaptionPositionPicker, DraggingTheBarMovesItAndCommitsOnRelease) {
    Harness h;
    h.picker.setPlacement(QPointF(0.5, 0.5));
    const QPointF from = h.picker.barRect().center();
    h.press(from, Qt::AltModifier);
    h.move(from + QPointF(-60, -25), Qt::AltModifier);
    EXPECT_TRUE(h.picker.isDragging());
    EXPECT_EQ(h.chosen, 0) << "还在拖的时候不能写配置";
    EXPECT_GE(h.previews, 2);
    EXPECT_LT(h.picker.placement().x(), 0.5);
    EXPECT_LT(h.picker.placement().y(), 0.5);
    EXPECT_NEAR(h.picker.barRect().center().x(), from.x() - 60, 1.5);   // 抓在哪就跟着哪，不会跳
    h.release(from + QPointF(-60, -25), Qt::AltModifier);
    EXPECT_FALSE(h.picker.isDragging());
    EXPECT_EQ(h.chosen, 1);
    EXPECT_EQ(h.ended, 1);
    EXPECT_EQ(h.lastChosen, h.picker.placement());
}

TEST(CaptionPositionPicker, PressingEmptySpaceJumpsTheBarThereAndKeepsDragging) {
    Harness h;
    h.picker.setPlacement(QPointF(1.0, 1.0));   // 远离按下的位置，按下处才是空白
    const QRectF s = h.picker.screenRect();
    const QPointF target(s.left() + s.width() * 0.3, s.top() + s.height() * 0.25);
    h.press(target, Qt::AltModifier);
    EXPECT_NEAR(h.picker.barRect().center().x(), target.x(), 1.5);
    EXPECT_NEAR(h.picker.barRect().center().y(), target.y(), 1.5);
    h.move(target + QPointF(30, 0), Qt::AltModifier);
    EXPECT_NEAR(h.picker.barRect().center().x(), target.x() + 30, 1.5);
    h.release(target + QPointF(30, 0), Qt::AltModifier);
    EXPECT_EQ(h.chosen, 1);
}

TEST(CaptionPositionPicker, ClickingOutsideTheThumbnailDoesNothing) {
    Harness h;
    h.picker.resize(300, h.picker.idealHeight(300) + 40);
    const QPointF below(10, h.picker.screenRect().bottom() + 20);
    h.press(below);
    EXPECT_FALSE(h.picker.isDragging());
    EXPECT_EQ(h.previews, 0);
}

TEST(CaptionPositionPicker, DraggingNearTheBottomCenterSnapsToTheDefault) {
    Harness h;
    h.picker.setPlacement(QPointF(0.2, 0.3));
    const QRectF s = h.picker.screenRect();
    const double k = s.width() / kGeo.width();
    const QRectF bar = h.picker.barRectFor(QPointF(0.5, 1.0));
    // 离正中、离下边各差几个像素：该吸过去
    h.dragBarCenterTo(QPointF(s.center().x() + 3, bar.center().y() - 3 - 0 * k));
    EXPECT_EQ(h.lastChosen, QPointF(0.5, 1.0));
}

TEST(CaptionPositionPicker, DraggingIntoTheTopLeftCornerSnapsThere) {
    Harness h;
    const QRectF s = h.picker.screenRect();
    const QRectF corner = h.picker.barRectFor(QPointF(0.0, 0.0));
    h.dragBarCenterTo(corner.center() + QPointF(3, 2));
    EXPECT_EQ(h.lastChosen, QPointF(0.0, 0.0));
    EXPECT_TRUE(s.contains(h.picker.barRect()));
}

TEST(CaptionPositionPicker, DraggingNearTheVerticalMiddleSnapsAndShowsAGuideLine) {
    Harness h;
    h.picker.show();
    h.picker.setPlacement(QPointF(0.2, 0.2));
    const QRectF s = h.picker.screenRect();
    const QPointF from = h.picker.barRect().center();
    h.press(from);
    h.move(QPointF(s.left() + s.width() * 0.3, s.center().y() + 2));
    ASSERT_TRUE(h.picker.isDragging());
    EXPECT_EQ(h.picker.snapGuides().y, CaptionPlacement::SnapY::Middle);
    EXPECT_NEAR(h.picker.barRect().center().y(), s.center().y(), 1.5);
    h.release(QPointF(s.left() + s.width() * 0.3, s.center().y() + 2));
    EXPECT_EQ(h.picker.snapGuides().y, CaptionPlacement::SnapY::None);   // 松手后对齐线消失
}

TEST(CaptionPositionPicker, HoldingAltTurnsSnappingOff) {
    Harness h;
    h.picker.setPlacement(QPointF(0.2, 0.3));
    const QRectF s = h.picker.screenRect();
    const QRectF bar = h.picker.barRectFor(QPointF(0.5, 1.0));
    h.dragBarCenterTo(QPointF(s.center().x() + 3, bar.center().y() - 3), Qt::AltModifier);
    EXPECT_NE(h.lastChosen.x(), 0.5);
    EXPECT_NE(h.lastChosen, QPointF(0.5, 1.0));
}

TEST(CaptionPositionPicker, EscapeCancelsTheDragAndRestoresThePosition) {
    Harness h;
    h.picker.setPlacement(QPointF(0.2, 0.3));
    const QPointF from = h.picker.barRect().center();
    h.press(from, Qt::AltModifier);
    h.move(from + QPointF(100, 40), Qt::AltModifier);
    EXPECT_NE(h.picker.placement(), QPointF(0.2, 0.3));
    h.key(Qt::Key_Escape);
    EXPECT_FALSE(h.picker.isDragging());
    EXPECT_EQ(h.picker.placement(), QPointF(0.2, 0.3));
    EXPECT_EQ(h.chosen, 0);
    EXPECT_EQ(h.ended, 1);
    h.release(from);   // 取消之后再松手不能再提交
    EXPECT_EQ(h.chosen, 0);
}

TEST(CaptionPositionPicker, ArrowKeysMoveTheVisibleBarAndHomeResets) {
    Harness h;
    h.picker.setPlacement(QPointF(0.5, 0.5));
    h.key(Qt::Key_Right);
    EXPECT_GT(h.picker.placement().x(), 0.5);
    EXPECT_EQ(h.chosen, 1);
    h.key(Qt::Key_Left); h.key(Qt::Key_Left);
    EXPECT_LT(h.picker.placement().x(), 0.5);
    h.key(Qt::Key_Home);
    EXPECT_EQ(h.picker.placement(), defaultPlacement());
    EXPECT_EQ(h.lastChosen, defaultPlacement());
}

TEST(CaptionPositionPicker, ArrowKeysStillMoveWhenTheBarIsPushedAgainstAnEdge) {
    // 默认位置贴着下沿：按上要真的往上走，不能因为比例坐标已经在边界上而没反应
    Harness h;
    const QRectF before = h.picker.barRect();
    h.key(Qt::Key_Up);
    EXPECT_LT(h.picker.barRect().center().y(), before.center().y());
    EXPECT_NEAR(h.picker.barRect().center().x(), before.center().x(), 1.0);
}

TEST(CaptionPositionPicker, DisablingOrHidingWhileDraggingEndsThePreview) {
    Harness h;
    h.picker.show();
    const QPointF from = h.picker.barRect().center();
    h.press(from);
    h.picker.setEnabled(false);
    EXPECT_EQ(h.ended, 1);
    EXPECT_FALSE(h.picker.isDragging());
    h.picker.setEnabled(true);

    h.press(from);
    h.picker.hide();
    EXPECT_EQ(h.ended, 2);
    EXPECT_EQ(h.chosen, 0);
}

TEST(CaptionPositionPicker, SetPlacementIsSilentAndClamps) {
    Harness h;
    h.picker.setPlacement(QPointF(-3, 9));
    EXPECT_EQ(h.picker.placement(), QPointF(0, 1));
    EXPECT_EQ(h.chosen, 0);
    EXPECT_EQ(h.previews, 0);
}

TEST(CaptionPositionPicker, BarStaysInsideTheThumbnailAtEveryCorner) {
    Harness h;
    const QRectF s = h.picker.screenRect();
    for (const QPointF p : { QPointF(0, 0), QPointF(1, 0), QPointF(0, 1), QPointF(1, 1), QPointF(0.5, 0.5) })
        EXPECT_TRUE(s.contains(h.picker.barRectFor(p))) << p.x() << "," << p.y();
}

TEST(CaptionPositionPicker, HandleIsBigEnoughToGrabAndLooksLikeTheCaptionCard) {
    // 把手要占缩略屏幕相当一部分宽度（太小会显得剩余空间很空），宽高比接近悬浮窗字幕卡片
    for (const int w : { 115, 224, 400 }) {
        Harness h;
        h.picker.resize(w, h.picker.idealHeight(w));
        const QRectF bar = h.picker.barRectFor(QPointF(0.5, 0.5));
        const double share = bar.width() / h.picker.screenRect().width();
        EXPECT_GE(share, 0.35) << w;
        EXPECT_LE(share, 0.5) << w;
        EXPECT_NEAR(bar.width() / bar.height(), 2.7, 0.2) << w;
        EXPECT_GE(bar.width(), std::min(60.0, h.picker.screenRect().width() * 0.5) - 1) << w;
    }
}

TEST(CaptionPositionPicker, HandleSizeDoesNotDependOnTheRealCaptionSize) {
    // 只改把手大小，真实屏幕上的示例大小另由 CaptionPreview 决定
    Harness h;
    const QRectF a = h.picker.barRectFor(QPointF(0.5, 1.0));
    h.picker.resize(300, h.picker.idealHeight(300));
    EXPECT_EQ(h.picker.barRectFor(QPointF(0.5, 1.0)), a);
}

TEST(CaptionPositionPicker, HandleReachesEveryHorizontalPositionWhenDragged) {
    // 把手变大后，拖到缩略图中间任意位置，位置都应该连续变化，不能卡在边上
    Harness h;
    const QRectF s = h.picker.screenRect();
    double prev = -1;
    for (const double fx : { 0.3, 0.4, 0.5, 0.6, 0.7 }) {
        h.picker.setPlacement(QPointF(0.5, 1.0));   // 每次都从远处出发，按在空白处让把手跳过去
        const QPointF target(s.left() + s.width() * fx, s.top() + s.height() * 0.3);
        h.press(target, Qt::AltModifier);
        h.release(target, Qt::AltModifier);
        EXPECT_GT(h.picker.placement().x(), prev) << fx;
        prev = h.picker.placement().x();
    }
}

TEST(CaptionPositionPicker, StretchesHorizontallyAndMinimumWidthStaysSmall) {
    CaptionPositionPicker picker;
    EXPECT_EQ(picker.sizePolicy().horizontalPolicy(), QSizePolicy::Expanding);
    // 它在网格里和旁边的 SpinBox 同列，最小宽度一大就会把这一列撑宽
    EXPECT_LE(picker.minimumSizeHint().width(), 80);
}

// ---------- 悬浮窗和屏幕预览按比例坐标落位 ----------

TEST(LiveOverlayPlacement, CardFollowsThePlacementWithinTheScreen) {
    LiveOverlay o;
    o.showOnScreen();
    pumpUntil([&] { return o.isVisible() && o.isSettled(); }, 2000);
    ASSERT_NE(o.screen(), nullptr);
    const QRect geo = o.screen()->availableGeometry();
    for (const QPointF p : { QPointF(0, 1), QPointF(0.5, 1), QPointF(1, 1), QPointF(0, 0), QPointF(0.5, 0), QPointF(1, 0),
                             QPointF(0.3, 0.6), QPointF(0.7, 0.35) }) {
        o.setPlacement(p);
        // 不睡固定时长：窗口挪到位是动画，机器忙时 30ms 不够；等到位置收敛（或超时由下面的断言报真实偏差）
        pumpUntil([&] { return cardAt(o, geo, p); }, 1500);
        const QRect real = o.cardRect().toAlignedRect().translated(o.pos());
        const QRect expected = CaptionPlacement::cardRect(geo, o.targetCardSize().toSize(), p);
        EXPECT_NEAR(real.x(), expected.x(), 3) << p.x() << "," << p.y();
        EXPECT_NEAR(real.y(), expected.y(), 3) << p.x() << "," << p.y();
        EXPECT_EQ(o.atTop(), CaptionPlacement::atTop(p));
    }
    o.hideOverlay();
}

// 字幕缩回胶囊时窗口不能跟着变小：落定那一刻整扇窗口突然收缩，原生窗口改尺寸和重绘不同步，会错位抖一帧
TEST(LiveOverlayPlacement, WindowDoesNotShrinkWhileVisibleWhenTheCaptionGoesAway) {
    LiveOverlay o;
    LiveCaptionModel model;
    o.setCaptionModel(&model);
    o.showOnScreen();
    pumpUntil([&] { return o.isVisible() && o.isSettled(); }, 2000);

    model.setSpeaking(true);
    model.setPartial(model.epoch(), QStringLiteral("this is a fairly long caption sentence that makes the card grow wide enough to matter"));
    ASSERT_TRUE(o.hasCaption());
    pumpUntil([&] { return o.isSettled(); }, 3000);
    const QRect grown = o.geometry();

    model.clear();
    ASSERT_FALSE(o.hasCaption());
    QRect smallest = grown;
    pumpUntil([&] {
        smallest = smallest.intersected(o.geometry());
        return o.isSettled();
    }, 3000);
    EXPECT_EQ(o.geometry(), grown);
    EXPECT_EQ(smallest, grown);

    o.hideOverlay();
    o.showOnScreen();
    pumpUntil([&] { return o.isSettled(); }, 2000);
    EXPECT_LT(o.geometry().width(), grown.width());   // 隐藏再显示后按实际大小重算
    o.hideOverlay();
}

TEST(LiveOverlayPlacement, PresetPlacementsHugTheScreenEdges) {
    LiveOverlay o;
    o.showOnScreen();
    pumpUntil([&] { return o.isVisible() && o.isSettled(); }, 2000);
    const QRect geo = o.screen()->availableGeometry();
    auto cardLeft = [&]() { return o.x() + (o.width() - o.targetCardSize().width()) / 2.0; };
    o.setPlacement(QPointF(0, 1));
    EXPECT_NEAR(cardLeft() - geo.left(), 48, 3);
    o.setPlacement(QPointF(1, 1));
    EXPECT_NEAR(geo.right() + 1 - (cardLeft() + o.targetCardSize().width()), 48, 3);
    o.setPlacement(QPointF(0.5, 1));
    EXPECT_NEAR(cardLeft() + o.targetCardSize().width() / 2.0, geo.center().x(), 3);
    o.hideOverlay();
}

TEST(CaptionPreview, SitsExactlyWhereTheRealCaptionCardWillBe) {
    // 预览和真实悬浮窗必须落在同一点，否则「所见即所得」就是假的
    LiveOverlay o;
    o.showOnScreen();
    pumpUntil([&] { return o.isVisible() && o.isSettled(); }, 2000);
    const QRect geo = o.screen()->availableGeometry();
    for (const QPointF p : { QPointF(0.5, 1), QPointF(0, 0), QPointF(1, 1), QPointF(0.35, 0.55) }) {
        o.setPlacement(p);
        pumpUntil([&] { return cardAt(o, geo, p); }, 1500);
        const QRect real = o.cardRect().toAlignedRect().translated(o.pos());
        const QRect preview = CaptionPlacement::cardRect(geo, o.targetCardSize().toSize(), p);
        EXPECT_NEAR(preview.x(), real.x(), 3) << p.x() << "," << p.y();
        EXPECT_NEAR(preview.y(), real.y(), 3) << p.x() << "," << p.y();
    }
    o.hideOverlay();
}

TEST(CaptionPreview, ShowsAtThePlacementAndGrowsWithFontSize) {
    QScreen* screen = QGuiApplication::primaryScreen();
    ASSERT_NE(screen, nullptr);
    const QRect geo = screen->availableGeometry();
    CaptionPreview p;
    p.setFontSize(12);
    p.showAt(geo, QPointF(1, 1));
    const QSize small = p.cardSize();
    EXPECT_TRUE(p.isVisible());
    EXPECT_EQ(p.geometry(), CaptionPlacement::cardRect(geo, small, QPointF(1, 1)));
    p.setFontSize(28);
    p.showAt(geo, QPointF(0.3, 0.2));
    EXPECT_GT(p.cardSize().height(), small.height());
    EXPECT_EQ(p.geometry(), CaptionPlacement::cardRect(geo, p.cardSize(), QPointF(0.3, 0.2)));
    p.hide();
}
