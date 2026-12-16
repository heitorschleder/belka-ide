#pragma once

#include "protocol/protocol.h"

#include <QColor>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QWidget>

namespace belka::app {

QStringList noteColorNames();
QColor noteColorFor(const QString& name);

class NoteItem : public QWidget {
    Q_OBJECT

public:
    static constexpr int kWidth = protocol::kNoteWidth;
    static constexpr int kHeight = protocol::kNoteHeight;

    explicit NoteItem(const protocol::Note& note, QWidget* parent = nullptr);

    const protocol::Note& note() const { return m_note; }
    void setNote(const protocol::Note& note);
    void setOwner(const QString& text, const QColor& dot);
    void setSelected(bool selected);
    bool isDragging() const { return m_dragging; }

signals:
    void selected(const QString& noteId);
    void opened(const QString& noteId);
    void doneRequested(const QString& noteId);
    void dragStarted(const QString& noteId);
    void dragFinished(const QString& noteId, const QPoint& position);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    int leftShift() const;
    QRect checkRect() const;
    QRect checkHitRect() const;
    QPoint clampedTarget(const QPoint& target) const;

    protocol::Note m_note;
    QString m_ownerText;
    QColor m_ownerDot;
    bool m_selected = false;
    bool m_dragging = false;
    bool m_pressedOnBox = false;
    QPoint m_pressGlobal;
    QPoint m_startPos;
};

}
