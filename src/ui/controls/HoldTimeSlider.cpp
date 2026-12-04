#include "HoldTimeSlider.h"

#include <QColor>
#include <QEvent>
#include <QPalette>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>
#include <algorithm>

#include "config/AppConfig.h"

HoldTimeSlider::HoldTimeSlider(QWidget* parent)
    : QWidget(parent)
{
    setupUi();
}

void HoldTimeSlider::setupUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(16);

    auto* sliderRow = new QHBoxLayout;
    sliderRow->setSpacing(10);
    m_valueLabel = new QLabel(this);
    m_valueLabel->setMinimumWidth(72);
    m_valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QFont bold = m_valueLabel->font();
    bold.setBold(true);
    m_valueLabel->setFont(bold);

    m_slider = new QSlider(Qt::Horizontal, this);
    m_slider->setRange(kMouseHoldMinMs, kMouseHoldMaxMs);
    m_slider->setSingleStep(100);
    m_slider->setPageStep(500);
    m_slider->setCursor(Qt::PointingHandCursor);
    m_slider->setFixedHeight(24);   // 留足高度，手柄上下不会被裁掉

    sliderRow->addWidget(m_slider, 1);
    sliderRow->addWidget(m_valueLabel);
    root->addLayout(sliderRow);

    auto* presetRow = new QHBoxLayout;
    presetRow->setSpacing(8);
    for (int ms : { 500, 1000, 2000, 3000 }) {
        auto* b = new QPushButton(this);
        b->setCheckable(true);
        b->setFocusPolicy(Qt::NoFocus);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, [this, ms]() { setValue(ms); });
        presetRow->addWidget(b);
        m_presets.append({ ms, b });
    }
    presetRow->addStretch(1);
    root->addLayout(presetRow);
    applyAccent();

    connect(m_slider, &QSlider::valueChanged, this, [this](int ms) {
        // 拖动时吸附到 100ms 的整数倍，读数不会出现 537 这类没意义的值
        const int snapped = (ms + 50) / 100 * 100;
        if (snapped != ms) { m_slider->setValue(snapped); return; }
        m_valueLabel->setText(tr("%1 ms").arg(ms));
        syncPresets(ms);
        emit valueChanged(ms);
    });

    retranslate();
    setValue(kMouseHoldDefaultMs);
    m_valueLabel->setText(tr("%1 ms").arg(m_slider->value()));
    syncPresets(m_slider->value());
}

int HoldTimeSlider::value() const
{
    return m_slider->value();
}

void HoldTimeSlider::setValue(int ms)
{
    m_slider->setValue(std::clamp(ms, kMouseHoldMinMs, kMouseHoldMaxMs));
}

void HoldTimeSlider::syncPresets(int ms)
{
    for (const Preset& p : m_presets) p.button->setChecked(p.ms == ms);
}

void HoldTimeSlider::retranslate()
{
    m_valueLabel->setText(tr("%1 ms").arg(m_slider->value()));
    for (const Preset& p : m_presets) p.button->setText(tr("%1 s").arg(p.ms / 1000.0, 0, 'g', 2));
}

void HoldTimeSlider::applyAccent()
{
    // 全部取自主题高亮色（与复选框、分段按钮同一蓝）：手柄和已走过的一段都是它的原色（与输入框选中描边同色），
    // 档位选中态用同色淡底 + 提亮文字，整张卡片只有一个强调色，不再出现孤立的紫色
    const QColor hi = palette().color(QPalette::Highlight);
    auto rgba = [](const QColor& c, int a) { return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(a); };
    const QColor light = hi.lighter(135);
    m_slider->setStyleSheet(QStringLiteral(
        "QSlider { background: transparent; }"
        "QSlider::groove:horizontal { height: 6px; border-radius: 3px; background: rgba(128,128,128,60); }"
        "QSlider::sub-page:horizontal { border-radius: 3px; background: %1; }"
        "QSlider::add-page:horizontal { border-radius: 3px; background: transparent; }"
        "QSlider::handle:horizontal { width: 16px; height: 16px; margin: -5px 0; border-radius: 8px; background: %2; }"
        "QSlider::handle:horizontal:hover { background: %3; }")
        .arg(hi.name(), hi.name(), light.name()));
    const QString qss = QStringLiteral(
        "QPushButton { border: 1px solid palette(mid); border-radius: 13px; padding: 3px 14px; min-height: 20px; }"
        "QPushButton:hover { background: rgba(128,128,128,45); }"
        "QPushButton:checked { background: %1; color: %2; border-color: %3; font-weight: bold; }")
        .arg(rgba(hi, 70), hi.name(), hi.name());
    for (const Preset& p : m_presets) p.button->setStyleSheet(qss);
}

void HoldTimeSlider::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) retranslate();
    if (event->type() == QEvent::PaletteChange) applyAccent();
    QWidget::changeEvent(event);
}
