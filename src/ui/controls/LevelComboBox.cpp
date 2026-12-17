#include "LevelComboBox.h"

#include <QAudioDevice>
#include <QAudioSource>
#include <QMediaDevices>
#include <QStylePainter>
#include <algorithm>
#include <cmath>

LevelComboBox::LevelComboBox(QWidget* parent) : QComboBox(parent)
{
    m_timer.setInterval(50);
    connect(&m_timer, &QTimer::timeout, this, &LevelComboBox::tick);
    // 同名设备重新出现时旧音源已经失效，要重开。打开音源本身也会触发这个信号，必须比对列表，否则无限重开
    connect(new QMediaDevices(this), &QMediaDevices::audioInputsChanged, this, [this]() {
        QByteArrayList ids;
        for (const QAudioDevice& d : QMediaDevices::audioInputs()) ids << d.id();
        std::sort(ids.begin(), ids.end());
        if (ids == m_deviceIds) return;
        m_deviceIds = ids;
        close();
    });
    for (const QAudioDevice& d : QMediaDevices::audioInputs()) m_deviceIds << d.id();
    std::sort(m_deviceIds.begin(), m_deviceIds.end());
}

LevelComboBox::~LevelComboBox() = default;

void LevelComboBox::showEvent(QShowEvent* event)
{
    QComboBox::showEvent(event);
    m_timer.start();
}

void LevelComboBox::hideEvent(QHideEvent* event)
{
    QComboBox::hideEvent(event);
    m_timer.stop();
    close();
}

void LevelComboBox::close()
{
    m_source.reset();
    m_io = nullptr;
    m_openedFor.clear();
    m_level = 0;
}

void LevelComboBox::tick()
{
    // 数据为空串的项是"请选择"占位，不监听
    const QVariant data = currentData();
    const QString name = data.isValid() ? data.toString() : currentText();
    if (name != m_openedFor) {
        close();
        m_openedFor = name;
        update();
        if (name.isEmpty()) return;
        QAudioDevice device = QMediaDevices::defaultAudioInput();
        for (const QAudioDevice& d : QMediaDevices::audioInputs()) {
            if (d.description() == name) device = d;
        }
        if (device.isNull()) return;
        m_source = std::make_unique<QAudioSource>(device, device.preferredFormat());
        m_io = m_source->start();
    }
    if (!m_io) return;

    float peak = 0;
    const QByteArray pcm = m_io->readAll();
    const QAudioFormat format = m_source->format();
    const int step = format.bytesPerSample();
    for (qsizetype i = 0; step > 0 && i + step <= pcm.size(); i += step)
        peak = std::max(peak, std::abs(format.normalizedSampleValue(pcm.constData() + i)));

    // 快升慢降：某一拍没读到数据时不会掉到 0 再弹回来。开方放大小音量，否则正常说话几乎看不出起伏
    const float level = std::max(std::sqrt(std::min(peak, 1.0f)), m_level * 0.85f);
    if (std::abs(level - m_level) < 0.005f) return;
    m_level = level;
    update();
}

void LevelComboBox::paintEvent(QPaintEvent* event)
{
    if (!m_io) {
        QComboBox::paintEvent(event);
        return;
    }

    constexpr qreal kBar = 3, kGap = 2;
    constexpr int kBars = 16;
    QStylePainter p(this);
    QStyleOptionComboBox opt;
    initStyleOption(&opt);
    p.drawComplexControl(QStyle::CC_ComboBox, opt);
    const QRect field = style()->subControlRect(QStyle::CC_ComboBox, &opt, QStyle::SC_ComboBoxEditField, this);
    opt.currentText = fontMetrics().elidedText(opt.currentText, Qt::ElideRight, field.width() - int(kBars * (kBar + kGap)) - 16);
    p.drawControl(QStyle::CE_ComboBoxLabel, opt);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    qreal x = width() - 34 - kBars * (kBar + kGap);
    const qreal maxH = height() - 12;
    p.setBrush(palette().color(QPalette::Highlight));
    for (int i = 0; i < kBars; ++i) {
        // 中间高两边低，整体随音量原地起伏
        const qreal shape = 0.35 + 0.65 * std::sin((i + 0.5) / kBars * 3.14159);
        const qreal h = std::max(kBar, m_level * shape * maxH);
        p.drawRoundedRect(QRectF(x, (height() - h) / 2, kBar, h), kBar / 2, kBar / 2);
        x += kBar + kGap;
    }
}
