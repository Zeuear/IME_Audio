#include "ModelComboBox.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QStylePainter>

#include "services/ollama/OllamaCatalog.h"
#include "services/ollama/OllamaClient.h"

namespace {
using Badge = ModelComboBox::Badge;
using State = Badge::State;

constexpr int kIcon = 20;
constexpr int kPad = 8;
constexpr int kTextGap = 6;

QString nameOf(const QVariant& data, const QString& text)
{
    return data.typeId() == QMetaType::QString ? data.toString() : text;
}

int badgeSpace(const QFontMetrics& fm, const Badge& badge)
{
    if (badge.state == State::None) return 0;
    const int text = badge.text.isEmpty() ? 0 : fm.horizontalAdvance(badge.text) + kTextGap;
    return text + kIcon + kPad * 2;
}

QRect iconRect(const QRect& row)
{
    return QRect(row.right() - kPad - kIcon + 1, row.top() + (row.height() - kIcon) / 2, kIcon, kIcon);
}

QColor withAlpha(QColor c, qreal alpha)
{
    c.setAlphaF(alpha);
    return c;
}

void drawBadge(QPainter* p, const QRect& row, const Badge& badge, const QColor& color)
{
    if (badge.state == State::None) return;
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    const QRectF icon = iconRect(row);
    if (!badge.text.isEmpty()) {
        p->setPen(withAlpha(color, 0.6));
        p->drawText(QRect(row.left(), row.top(), int(icon.left()) - kTextGap - row.left(), row.height()),
                    Qt::AlignRight | Qt::AlignVCenter, badge.text);
    }

    QPen pen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    const QPointF c = icon.center();
    switch (badge.state) {
    case State::Installed: {
        const QColor ok(0x3f, 0xb9, 0x50);
        p->setPen(Qt::NoPen);
        p->setBrush(withAlpha(ok, 0.18));
        p->drawEllipse(icon);
        pen.setColor(ok);
        p->setPen(pen);
        p->drawPolyline(QPolygonF({ c + QPointF(-4.2, 0.2), c + QPointF(-1.3, 3.1), c + QPointF(4.4, -2.8) }));
        break;
    }
    case State::Missing:
        p->setPen(Qt::NoPen);
        p->setBrush(withAlpha(color, 0.12));
        p->drawEllipse(icon);
        p->setBrush(Qt::NoBrush);
        p->setPen(pen);
        p->drawLine(c + QPointF(0, -5), c + QPointF(0, 2));
        p->drawPolyline(QPolygonF({ c + QPointF(-3.2, -1.2), c + QPointF(0, 2), c + QPointF(3.2, -1.2) }));
        p->drawLine(c + QPointF(-4, 5.2), c + QPointF(4, 5.2));
        break;
    case State::Busy: {
        const QRectF ring = icon.adjusted(2, 2, -2, -2);
        pen.setWidthF(2);
        pen.setColor(withAlpha(color, 0.2));
        p->setPen(pen);
        p->drawEllipse(ring);
        bool ok = false;
        const int percent = QString(badge.text).remove(QLatin1Char('%')).toInt(&ok);
        pen.setColor(color);
        p->setPen(pen);
        p->drawArc(ring, 90 * 16, -int((ok ? qMax(percent, 3) : 25) * 3.6 * 16));
        break;
    }
    case State::None:
        break;
    }
    p->restore();
}

class BadgeDelegate : public QStyledItemDelegate
{
public:
    explicit BadgeDelegate(ModelComboBox* combo) : QStyledItemDelegate(combo), m_combo(combo) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const Badge badge = badgeOf(index);
        QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();
        const QRect textRect = style->subElementRect(QStyle::SE_ItemViewItemText, &opt, opt.widget)
                                   .adjusted(3, 0, -badgeSpace(opt.fontMetrics, badge) - 3, 0);
        const QString text = opt.text;
        // 文字自己画：交给样式表画的话，未下载项的灰色会被 QSS 的 color 盖掉
        opt.text.clear();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);

        const bool selected = opt.state & QStyle::State_Selected;
        const QColor color = opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
        painter->save();
        painter->setFont(opt.font);
        painter->setPen(badge.state == State::Missing ? withAlpha(color, 0.45) : color);
        painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter,
                          opt.fontMetrics.elidedText(text, Qt::ElideMiddle, textRect.width()));
        painter->restore();
        drawBadge(painter, opt.rect, badge, color);
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        size.rwidth() += badgeSpace(option.fontMetrics, badgeOf(index));
        size.setHeight(qMax(size.height(), kIcon + 6));
        return size;
    }

private:
    Badge badgeOf(const QModelIndex& index) const
    {
        return m_combo->badgeFor(nameOf(index.data(Qt::UserRole), index.data(Qt::DisplayRole).toString()));
    }

    ModelComboBox* m_combo;
};
}

ModelComboBox::ModelComboBox(QWidget* parent) : QComboBox(parent)
{
    setItemDelegate(new BadgeDelegate(this));
    view()->viewport()->installEventFilter(this);
}

void ModelComboBox::setClient(OllamaClient* client)
{
    m_client = client;
    if (!m_client) return;

    connect(m_client, &OllamaClient::serviceChecked, this, [this](bool running, const QString&) {
        m_running = running;
        refreshBadges();
    });
    connect(m_client, &OllamaClient::pullProgress, this,
            [this](const QString& name, qint64 done, qint64 total, const QString&) {
        int& percent = m_pulling.insert(name, m_pulling.value(name, -1)).value();
        if (total > 0 && done >= 0) percent = int(done * 100 / total);
        refreshBadges();
    });
    connect(m_client, &OllamaClient::pullFinished, this,
            [this](const QString& name, bool ok, bool cancelled, const QString& error) {
        // 请求时的写法可能与回报的不同（foo 与 foo:latest），按字面删会让进度环卡住
        const auto same = [&name](const QString& m) { return OllamaClient::sameModel(m, name); };
        m_pulling.removeIf([&same](QHash<QString, int>::iterator it) { return same(it.key()); });
        if (ok) m_installed << name;
        const bool own = m_ownPulls.removeIf(same) > 0;
        refreshBadges();
        if (own && ok) emit modelInstalled(name);
        if (own && !ok && !cancelled) emit errorOccurred(QStringLiteral("Ollama 模型下载失败"), error);
    });
}

void ModelComboBox::setActive(bool active)
{
    m_active = active;
    refreshBadges();
}

void ModelComboBox::setInstalled(const QStringList& models)
{
    m_installed = models;
    m_running = true;
    refreshBadges();
}

void ModelComboBox::setBadgeProvider(std::function<Badge(const QString&)> provider)
{
    m_provider = std::move(provider);
    refreshBadges();
}

ModelComboBox::Badge ModelComboBox::badgeFor(const QString& model) const
{
    if (m_provider) return m_provider(model);
    if (!m_active || !m_running || model.isEmpty()) return {};
    for (auto it = m_pulling.cbegin(); it != m_pulling.cend(); ++it) {
        if (OllamaClient::sameModel(it.key(), model))
            return { State::Busy, it.value() >= 0 ? QStringLiteral("%1%").arg(it.value()) : QString() };
    }
    for (const QString& m : m_installed) {
        if (OllamaClient::sameModel(m, model)) return { State::Installed, {} };
    }
    return { State::Missing, ollamaCatalogSize(model) };
}

void ModelComboBox::requestDownload(const QString& model)
{
    if (badgeFor(model).state != State::Missing) return;
    emit downloadRequested(model);
    if (m_provider || !m_client) return;
    m_pulling.insert(model, -1);
    m_ownPulls.insert(model);
    refreshBadges();
    if (!m_client->isPulling(model)) m_client->pull(model);
}

bool ModelComboBox::handleIconClick(const QString& model)
{
    switch (badgeFor(model).state) {
    case State::Missing:
        requestDownload(model);
        return true;
    case State::Busy:
        if (m_provider || !m_client) return false;
        m_client->cancelPull(model);
        return true;
    default:
        return false;
    }
}

void ModelComboBox::refreshBadges()
{
    update();
    view()->viewport()->update();
}

void ModelComboBox::showPopup()
{
    view()->setMinimumWidth(view()->sizeHintForColumn(0) + kPad * 2);
    QComboBox::showPopup();
}

QRect ModelComboBox::editField() const
{
    QStyleOptionComboBox opt;
    initStyleOption(&opt);
    return style()->subControlRect(QStyle::CC_ComboBox, &opt, QStyle::SC_ComboBoxEditField, this);
}

bool ModelComboBox::eventFilter(QObject* watched, QEvent* event)
{
    const QEvent::Type type = event->type();
    if (watched == view()->viewport()
        && (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease)) {
        auto* me = static_cast<QMouseEvent*>(event);
        // 按下时状态已变成下载中，对应的松开也要吞掉，否则会选中该项并收起列表
        if (type == QEvent::MouseButtonRelease && m_swallowRelease) {
            m_swallowRelease = false;
            return true;
        }
        const QPoint pos = me->position().toPoint();
        const QModelIndex index = view()->indexAt(pos);
        if (type == QEvent::MouseButtonPress && me->button() == Qt::LeftButton && index.isValid()
            && iconRect(view()->visualRect(index)).contains(pos)) {
            const QString model = nameOf(index.data(Qt::UserRole), index.data(Qt::DisplayRole).toString());
            if (handleIconClick(model)) {
                m_swallowRelease = true;
                return true;
            }
        }
    }
    return QComboBox::eventFilter(watched, event);
}

void ModelComboBox::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && !isEditable() && currentIndex() >= 0
        && iconRect(editField()).contains(event->position().toPoint())) {
        if (handleIconClick(nameOf(currentData(), currentText()))) {
            event->accept();
            return;
        }
    }
    QComboBox::mousePressEvent(event);
}

void ModelComboBox::paintEvent(QPaintEvent* event)
{
    const Badge badge = isEditable() || currentIndex() < 0 ? Badge{} : badgeFor(nameOf(currentData(), currentText()));
    if (badge.state == State::None) {
        QComboBox::paintEvent(event);
        return;
    }

    QStylePainter painter(this);
    QStyleOptionComboBox opt;
    initStyleOption(&opt);
    painter.drawComplexControl(QStyle::CC_ComboBox, opt);
    const QRect field = editField();
    opt.currentText = fontMetrics().elidedText(opt.currentText, Qt::ElideMiddle, field.width() - badgeSpace(fontMetrics(), badge));
    painter.drawControl(QStyle::CE_ComboBoxLabel, opt);
    drawBadge(&painter, field, badge, opt.palette.color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::Text));
}
