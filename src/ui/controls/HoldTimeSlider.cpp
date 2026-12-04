#include "HoldTimeSlider.h"

#include <QEvent>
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
    root->setSpacing(6);

    auto* sliderRow = new QHBoxLayout;
    sliderRow->setSpacing(10);
    m_minLabel = new QLabel(this);
    m_maxLabel = new QLabel(this);
    m_valueLabel = new QLabel(this);
    m_valueLabel->setMinimumWidth(64);
    m_valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QFont bold = m_valueLabel->font();
    bold.setBold(true);
    m_valueLabel->setFont(bold);

    m_slider = new QSlider(Qt::Horizontal, this);
    m_slider->setRange(kMouseHoldMinMs, kMouseHoldMaxMs);
    m_slider->setSingleStep(100);
    m_slider->setPageStep(500);
    m_slider->setCursor(Qt::PointingHandCursor);

    sliderRow->addWidget(m_minLabel);
    sliderRow->addWidget(m_slider, 1);
    sliderRow->addWidget(m_maxLabel);
    sliderRow->addWidget(m_valueLabel);
    root->addLayout(sliderRow);

    auto* presetRow = new QHBoxLayout;
    presetRow->setSpacing(8);
    // 选中态用固定的粉色：与录音浮标同色，浅色/灰/深色主题下都清楚
    const QString qss = QStringLiteral(
        "QPushButton { border: 1px solid palette(mid); border-radius: 13px; padding: 3px 14px; min-height: 20px; }"
        "QPushButton:hover { background: rgba(128, 128, 128, 45); }"
        "QPushButton:checked { background: rgba(244, 114, 168, 50); color: #f472a8; border-color: #f472a8; font-weight: bold; }");
    for (int ms : { 500, 1000, 2000, 3000 }) {
        auto* b = new QPushButton(this);
        b->setCheckable(true);
        b->setFocusPolicy(Qt::NoFocus);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(qss);
        connect(b, &QPushButton::clicked, this, [this, ms]() { setValue(ms); });
        presetRow->addWidget(b);
        m_presets.append({ ms, b });
    }
    presetRow->addStretch(1);
    root->addLayout(presetRow);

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
    m_minLabel->setText(tr("%1 ms").arg(kMouseHoldMinMs));
    m_maxLabel->setText(tr("%1 ms").arg(kMouseHoldMaxMs));
    m_valueLabel->setText(tr("%1 ms").arg(m_slider->value()));
    for (const Preset& p : m_presets) p.button->setText(tr("%1 s").arg(p.ms / 1000.0, 0, 'g', 2));
}

void HoldTimeSlider::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) retranslate();
    QWidget::changeEvent(event);
}
