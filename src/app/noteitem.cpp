#include "noteitem.h"

#include "theme/theme.h"

#include <QFontMetrics>
#include <QTextLayout>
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
constexpr int kTitleLines = 2;
constexpr int kBodyGap = 6;
constexpr int kFooterGap = 4;
constexpr int kQueueShift = 24;
constexpr int kBadgeSize = 16;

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

QStringList wrapText(const QString& text, const QFont& font, qreal width, int maxLines)
{
    if (maxLines <= 0 || width <= 0)
        return {};
    QStringList wrapped;
    for (const QString& paragraph : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        QTextLayout layout(paragraph, font);
        layout.beginLayout();
        for (;;) {
            QTextLine line = layout.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(width);
            wrapped.append(paragraph.mid(line.textStart(), line.textLength()));
        }
        layout.endLayout();
    }
    if (wrapped.size() <= maxLines)
        return wrapped;
    QStringList visible = wrapped.mid(0, maxLines - 1);
    QStringList rest;
    for (const QString& line : wrapped.mid(maxLines - 1))
        rest.append(line.trimmed());
    visible.append(QFontMetricsF(font).elidedText(rest.join(QLatin1Char(' ')), Qt::ElideRight, width));
    return visible;
}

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
    setMouseTracking(true);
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

int NoteItem::leftShift() const
{
    return m_note.queuePosition > 0 ? kQueueShift : 0;
}

QRect NoteItem::checkRect() const
{
    return QRect(kInset + kPadding + leftShift(), kInset + kPadding, kBoxSize, kBoxSize);
}

QRect NoteItem::checkHitRect() const
{
    return checkRect().adjusted(-6, -6, 6, 6);
}

void NoteItem::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    const qreal bodyWidth = kWidth - 2 * kInset;
    const qreal bodyHeight = kHeight - 2 * kInset;
    const int seed = static_cast<int>(qHash(m_note.id) % 31) - 15;
    const qreal tilt = m_note.queuePosition > 0 ? 0.0 : seed / 10.0;

    painter.translate(width() / 2.0, height() / 2.0);
    painter.rotate(tilt);
    painter.translate(-bodyWidth / 2.0, -bodyHeight / 2.0);

    const QRectF body(0, 0, bodyWidth, bodyHeight);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 70));
    painter.drawRoundedRect(body.translated(2, 3), 4, 4);

    painter.setBrush(noteColorFor(m_note.color));
    painter.drawRoundedRect(body, 4, 4);

    if (m_selected) {
        QPen ring(theme::accent());
        ring.setWidth(2);
        painter.setPen(ring);
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(body.adjusted(-1, -1, 1, 1), 5, 5);
        painter.setPen(Qt::NoPen);
    }

    if (m_note.queuePosition > 0) {
        painter.save();
        painter.resetTransform();
        const QRectF badge(0, 0, kBadgeSize, kBadgeSize);
        painter.setPen(Qt::NoPen);
        painter.setBrush(theme::accent());
        painter.drawEllipse(badge);
        QFont badgeFont = theme::uiFont(9);
        badgeFont.setBold(true);
        painter.setFont(badgeFont);
        painter.setPen(Qt::white);
        painter.drawText(badge, Qt::AlignCenter, QString::number(m_note.queuePosition));
        painter.restore();
    }

    const QRectF box(kPadding + leftShift(), kPadding, kBoxSize, kBoxSize);
    painter.setPen(QPen(kInkDim, 1.4));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(box, 2, 2);

    const qreal textLeft = box.right() + kPadding;
    const qreal textWidth = bodyWidth - textLeft - kPadding;

    QFont titleFont = theme::uiFont(10);
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.setPen(kInk);
    const QFontMetricsF titleMetrics(titleFont);
    qreal y = kPadding;
    for (const QString& line : wrapText(m_note.title, titleFont, textWidth, kTitleLines)) {
        painter.drawText(QRectF(textLeft, y, textWidth, titleMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter, line);
        y += titleMetrics.lineSpacing();
    }

    QFont tagFont = theme::uiFont(8);
    const QFontMetrics tagMetrics(tagFont);
    const qreal footerY = bodyHeight - kPadding - tagMetrics.height();

    QFont bodyFont = theme::uiFont(9);
    painter.setFont(bodyFont);
    painter.setPen(kInkDim);
    const QFontMetricsF bodyMetrics(bodyFont);
    const qreal bodyTop = y + kBodyGap;
    const int bodyCapacity = static_cast<int>((footerY - kFooterGap - bodyTop) / bodyMetrics.lineSpacing());
    const qreal bodyTextWidth = bodyWidth - 2 * kPadding;
    qreal lineY = bodyTop;
    for (const QString& line : wrapText(m_note.body, bodyFont, bodyTextWidth, bodyCapacity)) {
        painter.drawText(QRectF(kPadding, lineY, bodyTextWidth, bodyMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter, line);
        lineY += bodyMetrics.lineSpacing();
    }

    painter.setFont(tagFont);
    const QString tags = m_note.tags.isEmpty() ? QString()
                                               : QStringLiteral("#") + m_note.tags.join(QStringLiteral("  #"));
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
    m_pressedOnBox = checkHitRect().contains(event->pos());
    m_pressGlobal = event->globalPosition().toPoint();
    m_startPos = pos();
    m_dragging = false;
    event->accept();
}

void NoteItem::mouseMoveEvent(QMouseEvent* event)
{
    if (!(event->buttons() & Qt::LeftButton)) {
        setCursor(checkHitRect().contains(event->pos()) ? Qt::PointingHandCursor : Qt::OpenHandCursor);
        return;
    }
    if (m_pressedOnBox)
        return;
    if (!m_dragging) {
        if ((event->globalPosition().toPoint() - m_pressGlobal).manhattanLength() < kDragThreshold)
            return;
        m_dragging = true;
        setCursor(Qt::ClosedHandCursor);
        emit dragStarted(m_note.id);
        m_startPos = pos();
    }
    raise();
    move(clampedTarget(m_startPos + event->globalPosition().toPoint() - m_pressGlobal));
    event->accept();
}

void NoteItem::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    setCursor(checkHitRect().contains(event->pos()) ? Qt::PointingHandCursor : Qt::OpenHandCursor);
    const bool wasDragging = m_dragging;
    const bool pressedOnBox = m_pressedOnBox;
    m_pressedOnBox = false;
    m_dragging = false;
    if (pressedOnBox) {
        if (checkHitRect().contains(event->pos()))
            emit doneRequested(m_note.id);
    } else if (wasDragging) {
        emit dragFinished(m_note.id, pos());
    } else {
        emit selected(m_note.id);
    }
    event->accept();
}

void NoteItem::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && !checkHitRect().contains(event->pos()))
        emit opened(m_note.id);
    event->accept();
}

}
