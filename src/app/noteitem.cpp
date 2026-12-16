#include "noteitem.h"

#include "theme.h"

#include <QFontMetrics>
#include <QHash>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>

#include <algorithm>
#include <array>

namespace belka::app {

namespace {

constexpr int kInset = 6;
constexpr int kBoxSize = 14;
constexpr int kPadding = 10;
constexpr int kBodyLines = 4;
constexpr int kDragThreshold = 4;
constexpr int kOwnerWidth = 96;

struct NamedColor {
    const char* name;
    QColor color;
};

const std::array<NamedColor, 5>& palette()
{
    static const std::array<NamedColor, 5> colors{{
        {"yellow", QColor(0xE8, 0xD2, 0x7A)},
        {"blue", QColor(0x8D, 0xB7, 0xF0)},
        {"green", QColor(0x9F, 0xD3, 0xA3)},
        {"pink", QColor(0xE9, 0xA6, 0xC0)},
        {"gray", QColor(0xB9, 0xBE, 0xC7)},
    }};
    return colors;
}

const QColor kInk{0x1E, 0x1F, 0x22};
const QColor kInkDim{0x4A, 0x4D, 0x55};

}

QStringList noteColorNames()
{
    QStringList names;
    for (const NamedColor& entry : palette())
        names.append(QString::fromLatin1(entry.name));
    return names;
}

QColor noteColorFor(const QString& name)
{
    for (const NamedColor& entry : palette()) {
        if (name == QLatin1String(entry.name))
            return entry.color;
    }
    return palette()[0].color;
}

NoteItem::NoteItem(const protocol::Note& note, QWidget* parent) : QWidget(parent), m_note(note)
{
    setFixedSize(kWidth, kHeight);
    setObjectName(QStringLiteral("note-%1").arg(note.id));
    setCursor(Qt::OpenHandCursor);
}

void NoteItem::setNote(const protocol::Note& note)
{
    m_note = note;
    update();
}

void NoteItem::setOwner(const QString& text, const QColor& dot)
{
    m_ownerText = text;
    m_ownerDot = dot;
    update();
}

void NoteItem::setSelected(bool selected)
{
    m_selected = selected;
    update();
}

QRect NoteItem::checkRect() const
{
    return QRect(kInset + kPadding, kInset + kPadding, kBoxSize, kBoxSize);
}

void NoteItem::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    const qreal bodyWidth = kWidth - 2 * kInset;
    const qreal bodyHeight = kHeight - 2 * kInset;
    const int seed = static_cast<int>(qHash(m_note.id) % 31) - 15;

    painter.translate(width() / 2.0, height() / 2.0);
    painter.rotate(seed / 10.0);
    painter.translate(-bodyWidth / 2.0, -bodyHeight / 2.0);

    const QRectF body(0, 0, bodyWidth, bodyHeight);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 70));
    painter.drawRoundedRect(body.translated(2, 3), 4, 4);

    painter.setBrush(noteColorFor(m_note.color));
    painter.drawRoundedRect(body, 4, 4);

    if (m_selected) {
        QPen ring(theme::accent);
        ring.setWidth(2);
        painter.setPen(ring);
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(body.adjusted(-1, -1, 1, 1), 5, 5);
        painter.setPen(Qt::NoPen);
    }

    const QRectF box(kPadding, kPadding, kBoxSize, kBoxSize);
    painter.setPen(QPen(kInkDim, 1.4));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(box, 2, 2);

    const qreal textLeft = box.right() + kPadding;
    const qreal textWidth = bodyWidth - textLeft - kPadding;

    QFont titleFont = theme::uiFont(10);
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.setPen(kInk);
    const QFontMetrics titleMetrics(titleFont);
    const QString title = titleMetrics.elidedText(m_note.title, Qt::ElideRight, qRound(textWidth));
    painter.drawText(QRectF(textLeft, kPadding, textWidth, titleMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter, title);

    QFont bodyFont = theme::uiFont(9);
    painter.setFont(bodyFont);
    painter.setPen(kInkDim);
    const QFontMetrics bodyMetrics(bodyFont);
    const QStringList lines = m_note.body.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    qreal y = kPadding + titleMetrics.height() + 6;
    for (int i = 0; i < lines.size() && i < kBodyLines; ++i) {
        const QString line = bodyMetrics.elidedText(lines.at(i), Qt::ElideRight, qRound(bodyWidth - 2 * kPadding));
        painter.drawText(QRectF(kPadding, y, bodyWidth - 2 * kPadding, bodyMetrics.height()),
                         Qt::AlignLeft | Qt::AlignVCenter, line);
        y += bodyMetrics.height();
    }

    QFont tagFont = theme::uiFont(8);
    painter.setFont(tagFont);
    const QFontMetrics tagMetrics(tagFont);
    const QString tags = m_note.tags.isEmpty() ? QString()
                                               : QStringLiteral("#") + m_note.tags.join(QStringLiteral("  #"));
    const qreal footerY = bodyHeight - kPadding - tagMetrics.height();
    const qreal halfWidth = bodyWidth / 2.0 - kPadding;
    painter.drawText(QRectF(kPadding, footerY, halfWidth, tagMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
                     tagMetrics.elidedText(tags, Qt::ElideRight, qRound(halfWidth)));

    if (!m_ownerText.isEmpty()) {
        const qreal ownerRight = bodyWidth - kPadding;
        const QString owner = tagMetrics.elidedText(m_ownerText, Qt::ElideRight, kOwnerWidth);
        const qreal ownerLeft = ownerRight - tagMetrics.horizontalAdvance(owner);
        painter.drawText(QRectF(ownerLeft, footerY, ownerRight - ownerLeft, tagMetrics.height()),
                         Qt::AlignRight | Qt::AlignVCenter, owner);
        if (m_ownerDot.isValid()) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(m_ownerDot);
            painter.drawEllipse(QPointF(ownerLeft - 6, footerY + tagMetrics.height() / 2.0), 3.5, 3.5);
        }
    }
}

QPoint NoteItem::clampedTarget(const QPoint& target) const
{
    const QWidget* area = parentWidget();
    if (!area)
        return target;
    const int maxX = std::max(0, area->width() - width());
    const int maxY = std::max(0, area->height() - height());
    return QPoint(std::clamp(target.x(), 0, maxX), std::clamp(target.y(), 0, maxY));
}

void NoteItem::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    m_pressedOnBox = checkRect().contains(event->pos());
    m_pressGlobal = event->globalPosition().toPoint();
    m_startPos = pos();
    m_dragging = false;
    event->accept();
}

void NoteItem::mouseMoveEvent(QMouseEvent* event)
{
    if (!(event->buttons() & Qt::LeftButton) || m_pressedOnBox)
        return;
    const QPoint delta = event->globalPosition().toPoint() - m_pressGlobal;
    if (!m_dragging && delta.manhattanLength() < kDragThreshold)
        return;
    m_dragging = true;
    setCursor(Qt::ClosedHandCursor);
    raise();
    move(clampedTarget(m_startPos + delta));
    event->accept();
}

void NoteItem::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    setCursor(Qt::OpenHandCursor);
    if (m_pressedOnBox) {
        if (checkRect().contains(event->pos()))
            emit doneRequested(m_note.id);
    } else if (m_dragging) {
        emit dragFinished(m_note.id, pos());
    } else {
        emit selected(m_note.id);
    }
    m_pressedOnBox = false;
    m_dragging = false;
    event->accept();
}

void NoteItem::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && !checkRect().contains(event->pos()))
        emit opened(m_note.id);
    event->accept();
}

}
