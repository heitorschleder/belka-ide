#include "terminal/terminalwidget.h"

#include "terminal/pty.h"

#include <QClipboard>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QWheelEvent>

#include <vterm.h>

#include <algorithm>
#include <cstddef>
#include <deque>
#include <utility>
#include <vector>

namespace belka::terminal {

namespace {

using Scrollback = std::deque<std::vector<VTermScreenCell>>;
using Range = std::pair<QPoint, QPoint>;

constexpr std::size_t kMaxScrollback = 5000;
constexpr int kWheelUnitsPerLine = 40;

const QColor kBackground {QStringLiteral("#1E2127")};
const QColor kDefaultForeground {QStringLiteral("#C8CCD4")};
const QColor kSelection {0x35, 0x74, 0xF0, 110};

const QColor kAnsiPalette[16] {
    QColor(QStringLiteral("#1E2127")), QColor(QStringLiteral("#E06C75")),
    QColor(QStringLiteral("#98C379")), QColor(QStringLiteral("#D19A66")),
    QColor(QStringLiteral("#61AFEF")), QColor(QStringLiteral("#C678DD")),
    QColor(QStringLiteral("#56B6C2")), QColor(QStringLiteral("#ABB2BF")),
    QColor(QStringLiteral("#5C6370")), QColor(QStringLiteral("#E06C75")),
    QColor(QStringLiteral("#98C379")), QColor(QStringLiteral("#E5C07B")),
    QColor(QStringLiteral("#61AFEF")), QColor(QStringLiteral("#C678DD")),
    QColor(QStringLiteral("#56B6C2")), QColor(QStringLiteral("#FFFFFF")),
};

int modifiersOf(Qt::KeyboardModifiers mods)
{
    int mask = VTERM_MOD_NONE;
    if (mods & Qt::ShiftModifier) {
        mask |= VTERM_MOD_SHIFT;
    }
    if (mods & Qt::ControlModifier) {
        mask |= VTERM_MOD_CTRL;
    }
    if (mods & Qt::AltModifier) {
        mask |= VTERM_MOD_ALT;
    }
    return mask;
}

QColor toQColor(const VTermColor& color)
{
    return QColor(color.rgb.red, color.rgb.green, color.rgb.blue);
}

VTermColor toVTermColor(const QColor& color)
{
    VTermColor vcolor {};
    vterm_color_rgb(&vcolor, static_cast<uint8_t>(color.red()), static_cast<uint8_t>(color.green()),
                    static_cast<uint8_t>(color.blue()));
    return vcolor;
}

QString cellText(const VTermScreenCell& cell)
{
    if (cell.chars[0] == 0) {
        return QStringLiteral(" ");
    }
    QString text;
    for (uint32_t codepoint : cell.chars) {
        if (codepoint == 0) {
            break;
        }
        text += QString::fromUcs4(reinterpret_cast<const char32_t*>(&codepoint), 1);
    }
    return text;
}

VTermScreenCell blankCell()
{
    VTermScreenCell cell {};
    cell.width = 1;
    return cell;
}

VTermScreenCell displayedCell(const Scrollback& scrollback, int offset, VTermScreen* screen, int row, int col)
{
    VTermScreenCell cell = blankCell();
    const int history = std::min(offset, static_cast<int>(scrollback.size()));
    if (row < history) {
        const auto index = scrollback.size() - static_cast<std::size_t>(history) + static_cast<std::size_t>(row);
        const auto& line = scrollback[index];
        if (col < static_cast<int>(line.size())) {
            cell = line[static_cast<std::size_t>(col)];
        }
    } else {
        vterm_screen_get_cell(screen, VTermPos {row - history, col}, &cell);
    }
    return cell;
}

bool isWordCell(const VTermScreenCell& cell)
{
    const QString text = cellText(cell);
    if (text.isEmpty()) {
        return false;
    }
    const QChar ch = text.at(0);
    return ch.isLetterOrNumber() || ch == QLatin1Char('_') || ch == QLatin1Char('-') || ch == QLatin1Char('.')
        || ch == QLatin1Char('/');
}

Range orderedRange(QPoint a, QPoint b)
{
    if (b.y() < a.y() || (b.y() == a.y() && b.x() < a.x())) {
        std::swap(a, b);
    }
    return {a, b};
}

bool inRange(const Range& range, int row, int col)
{
    const auto& [from, to] = range;
    if (row < from.y() || row > to.y()) {
        return false;
    }
    if (row == from.y() && col < from.x()) {
        return false;
    }
    return !(row == to.y() && col > to.x());
}

QPoint cellUnder(const QPointF& pos, int cellW, int cellH, int cols, int rows)
{
    const int col = std::clamp(static_cast<int>(pos.x()) / cellW, 0, cols - 1);
    const int row = std::clamp(static_cast<int>(pos.y()) / cellH, 0, rows - 1);
    return {col, row};
}

void setSelectionClipboard(const QString& text)
{
    QClipboard* clipboard = QGuiApplication::clipboard();
    if (clipboard->supportsSelection()) {
        clipboard->setText(text, QClipboard::Selection);
    }
}

void sendPaste(VTerm* vt, const QString& text)
{
    vterm_keyboard_start_paste(vt);
    for (const auto codepoint : text.toUcs4()) {
        vterm_keyboard_unichar(vt, static_cast<uint32_t>(codepoint), VTERM_MOD_NONE);
    }
    vterm_keyboard_end_paste(vt);
}

}

struct TerminalWidget::Private {
    VTerm* vt = nullptr;
    VTermScreen* screen = nullptr;
    Pty* pty = nullptr;
    QFont font;
    int cellW = 1;
    int cellH = 1;
    VTermPos cursor {};
    bool cursorVisible = true;
    QString titleBuffer;
    int rows = 24;
    int cols = 80;
    Scrollback scrollback;
    int scrollOffset = 0;
    int wheelAccumulator = 0;
    QPoint anchor;
    QPoint focus;
    bool selecting = false;
    bool hasSelection = false;
};

TerminalWidget::TerminalWidget(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>())
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);

    QFont font(QStringLiteral("JetBrains Mono"), 10);
    if (!QFontDatabase::families().contains(font.family())) {
        font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        font.setPointSize(10);
    }
    d->font = font;
    const QFontMetrics metrics(font);
    d->cellW = metrics.horizontalAdvance(QLatin1Char('M'));
    d->cellH = metrics.height();

    static const VTermScreenCallbacks callbacks {
        .damage = [](VTermRect, void* user) -> int {
            static_cast<TerminalWidget*>(user)->update();
            return 1;
        },
        .moverect = [](VTermRect, VTermRect, void* user) -> int {
            static_cast<TerminalWidget*>(user)->update();
            return 1;
        },
        .movecursor = [](VTermPos pos, VTermPos, int, void* user) -> int {
            auto* widget = static_cast<TerminalWidget*>(user);
            widget->d->cursor = pos;
            widget->update();
            return 1;
        },
        .settermprop = [](VTermProp prop, VTermValue* val, void* user) -> int {
            if (prop == VTERM_PROP_TITLE) {
                auto* widget = static_cast<TerminalWidget*>(user);
                const VTermStringFragment& fragment = val->string;
                if (fragment.initial) {
                    widget->d->titleBuffer.clear();
                }
                widget->d->titleBuffer += QString::fromUtf8(fragment.str, static_cast<qsizetype>(fragment.len));
                if (fragment.final) {
                    emit widget->titleChanged(widget->d->titleBuffer);
                }
            } else if (prop == VTERM_PROP_CURSORVISIBLE) {
                auto* widget = static_cast<TerminalWidget*>(user);
                widget->d->cursorVisible = val->boolean;
                widget->update();
            }
            return 1;
        },
        .bell = nullptr,
        .resize = nullptr,
        .sb_pushline = [](int cols, const VTermScreenCell* cells, void* user) -> int {
            auto* widget = static_cast<TerminalWidget*>(user);
            auto& scrollback = widget->d->scrollback;
            scrollback.emplace_back(cells, cells + cols);
            if (scrollback.size() > kMaxScrollback) {
                scrollback.pop_front();
            }
            if (widget->d->scrollOffset > 0) {
                widget->d->scrollOffset = std::min(widget->d->scrollOffset + 1, static_cast<int>(scrollback.size()));
            }
            return 1;
        },
        .sb_popline = [](int cols, VTermScreenCell* cells, void* user) -> int {
            auto& scrollback = static_cast<TerminalWidget*>(user)->d->scrollback;
            if (scrollback.empty()) {
                return 0;
            }
            const auto& line = scrollback.back();
            const auto copied = std::min(line.size(), static_cast<std::size_t>(cols));
            std::copy_n(line.begin(), copied, cells);
            std::fill(cells + copied, cells + cols, blankCell());
            scrollback.pop_back();
            return 1;
        },
        .sb_clear = [](void* user) -> int {
            auto* widget = static_cast<TerminalWidget*>(user);
            widget->d->scrollback.clear();
            widget->d->scrollOffset = 0;
            return 1;
        },
    };

    d->vt = vterm_new(d->rows, d->cols);
    vterm_set_utf8(d->vt, 1);
    d->screen = vterm_obtain_screen(d->vt);
    vterm_screen_set_callbacks(d->screen, &callbacks, this);
    vterm_screen_reset(d->screen, 1);

    VTermState* state = vterm_obtain_state(d->vt);
    for (int index = 0; index < 16; ++index) {
        VTermColor color = toVTermColor(kAnsiPalette[index]);
        vterm_state_set_palette_color(state, index, &color);
    }
    VTermColor defaultFg = toVTermColor(kDefaultForeground);
    VTermColor defaultBg = toVTermColor(kBackground);
    vterm_state_set_default_colors(state, &defaultFg, &defaultBg);

    vterm_output_set_callback(d->vt, [](const char* s, size_t len, void* user) {
        auto* widget = static_cast<TerminalWidget*>(user);
        if (widget->d->pty && widget->d->pty->isRunning()) {
            widget->d->pty->write(QByteArray(s, static_cast<qsizetype>(len)));
        }
    }, this);
}

TerminalWidget::~TerminalWidget()
{
    delete d->pty;
    d->pty = nullptr;
    vterm_free(d->vt);
}

bool TerminalWidget::start(const QString& program, const QStringList& arguments, const QString& workingDirectory)
{
    delete d->pty;
    d->pty = new Pty(this);
    connect(d->pty, &Pty::dataReceived, this, &TerminalWidget::feed);
    connect(d->pty, &Pty::finished, this, &TerminalWidget::finished);
    return d->pty->start(program, arguments, workingDirectory, QSize(d->cols, d->rows));
}

void TerminalWidget::terminate()
{
    if (d->pty) {
        d->pty->terminate();
    }
}

QSize TerminalWidget::gridSize() const { return QSize(d->cols, d->rows); }

QString TerminalWidget::screenText() const
{
    QStringList lines;
    for (int row = 0; row < d->rows; ++row) {
        QString line;
        for (int col = 0; col < d->cols;) {
            VTermScreenCell cell {};
            vterm_screen_get_cell(d->screen, VTermPos {row, col}, &cell);
            line += cellText(cell);
            col += cell.width == 2 ? 2 : 1;
        }
        while (line.endsWith(QLatin1Char(' '))) {
            line.chop(1);
        }
        lines << line;
    }
    while (!lines.isEmpty() && lines.last().isEmpty()) {
        lines.removeLast();
    }
    return lines.join(QLatin1Char('\n'));
}

QString TerminalWidget::selectedText() const
{
    if (!d->hasSelection) {
        return {};
    }
    const auto [from, to] = orderedRange(d->anchor, d->focus);
    QStringList lines;
    for (int row = from.y(); row <= to.y(); ++row) {
        const int firstCol = row == from.y() ? from.x() : 0;
        const int lastCol = row == to.y() ? to.x() : d->cols - 1;
        QString line;
        for (int col = firstCol; col <= lastCol; ++col) {
            const VTermScreenCell cell = displayedCell(d->scrollback, d->scrollOffset, d->screen, row, col);
            if (cell.width != 0) {
                line += cellText(cell);
            }
        }
        while (line.endsWith(QLatin1Char(' '))) {
            line.chop(1);
        }
        lines << line;
    }
    return lines.join(QLatin1Char('\n'));
}

int TerminalWidget::scrollbackLines() const { return static_cast<int>(d->scrollback.size()); }

int TerminalWidget::scrollOffset() const { return d->scrollOffset; }

void TerminalWidget::feed(const QByteArray& bytes)
{
    vterm_input_write(d->vt, bytes.constData(), static_cast<size_t>(bytes.size()));
    update();
}

void TerminalWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), kBackground);

    QFont variants[2][2];
    for (int bold = 0; bold < 2; ++bold) {
        for (int italic = 0; italic < 2; ++italic) {
            variants[bold][italic] = d->font;
            variants[bold][italic].setBold(bold != 0);
            variants[bold][italic].setItalic(italic != 0);
        }
    }
    const int ascent = QFontMetrics(d->font).ascent();
    const Range selection = orderedRange(d->anchor, d->focus);

    for (int row = 0; row < d->rows; ++row) {
        for (int col = 0; col < d->cols; ++col) {
            const VTermScreenCell cell = displayedCell(d->scrollback, d->scrollOffset, d->screen, row, col);
            if (cell.width == 0) {
                continue;
            }
            const int span = cell.width == 2 ? 2 : 1;

            const bool defaultFg = VTERM_COLOR_IS_DEFAULT_FG(&cell.fg);
            const bool defaultBg = VTERM_COLOR_IS_DEFAULT_BG(&cell.bg);
            VTermColor fg = cell.fg;
            VTermColor bg = cell.bg;
            vterm_screen_convert_color_to_rgb(d->screen, &fg);
            vterm_screen_convert_color_to_rgb(d->screen, &bg);

            QColor fgColor = defaultFg ? kDefaultForeground : toQColor(fg);
            QColor bgColor = defaultBg ? kBackground : toQColor(bg);
            bool paintBg = !defaultBg;
            if (cell.attrs.reverse) {
                std::swap(fgColor, bgColor);
                paintBg = true;
            }

            const QRect cellRect(col * d->cellW, row * d->cellH, span * d->cellW, d->cellH);
            if (paintBg) {
                painter.fillRect(cellRect, bgColor);
            }
            if (d->hasSelection && inRange(selection, row, col)) {
                painter.fillRect(cellRect, kSelection);
            }
            if (cell.chars[0] != 0 && cell.chars[0] != ' ') {
                painter.setFont(variants[cell.attrs.bold ? 1 : 0][cell.attrs.italic ? 1 : 0]);
                painter.setPen(fgColor);
                painter.drawText(QPoint(cellRect.left(), cellRect.top() + ascent), cellText(cell));
            }
            if (cell.attrs.underline) {
                painter.fillRect(QRect(cellRect.left(), cellRect.bottom(), span * d->cellW, 1), fgColor);
            }
            col += span - 1;
        }
    }

    const bool cursorOnScreen = d->cursor.row < d->rows && d->cursor.col < d->cols;
    if (d->scrollOffset == 0 && d->cursorVisible && cursorOnScreen) {
        const QRect cursorRect(d->cursor.col * d->cellW, d->cursor.row * d->cellH, d->cellW, d->cellH);
        if (hasFocus()) {
            QColor fill = kDefaultForeground;
            fill.setAlpha(160);
            painter.fillRect(cursorRect, fill);
        } else {
            painter.setPen(kDefaultForeground);
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(cursorRect.adjusted(0, 0, -1, -1));
        }
    }
}

void TerminalWidget::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    const int cols = std::max(1, width() / d->cellW);
    const int rows = std::max(1, height() / d->cellH);
    d->scrollOffset = std::min(d->scrollOffset, static_cast<int>(d->scrollback.size()));
    if (cols == d->cols && rows == d->rows) {
        return;
    }
    d->cols = cols;
    d->rows = rows;
    vterm_set_size(d->vt, rows, cols);
    if (d->pty) {
        d->pty->resize(QSize(cols, rows));
    }
    update();
}

void TerminalWidget::keyPressEvent(QKeyEvent* event)
{
    const int key = event->key();
    const Qt::KeyboardModifiers modifiers = event->modifiers();
    const bool ctrlShift = (modifiers & Qt::ControlModifier) && (modifiers & Qt::ShiftModifier);

    if (ctrlShift && key == Qt::Key_C) {
        if (d->hasSelection) {
            QGuiApplication::clipboard()->setText(selectedText());
        }
        event->accept();
        return;
    }
    if ((ctrlShift && key == Qt::Key_V) || ((modifiers & Qt::ShiftModifier) && key == Qt::Key_Insert)) {
        d->scrollOffset = 0;
        sendPaste(d->vt, QGuiApplication::clipboard()->text());
        update();
        event->accept();
        return;
    }

    d->scrollOffset = 0;
    int mods = modifiersOf(modifiers);
    VTermKey special = VTERM_KEY_NONE;

    switch (key) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        special = VTERM_KEY_ENTER;
        break;
    case Qt::Key_Backspace:
        special = VTERM_KEY_BACKSPACE;
        break;
    case Qt::Key_Tab:
        special = VTERM_KEY_TAB;
        break;
    case Qt::Key_Backtab:
        special = VTERM_KEY_TAB;
        mods |= VTERM_MOD_SHIFT;
        break;
    case Qt::Key_Escape:
        special = VTERM_KEY_ESCAPE;
        break;
    case Qt::Key_Up:
        special = VTERM_KEY_UP;
        break;
    case Qt::Key_Down:
        special = VTERM_KEY_DOWN;
        break;
    case Qt::Key_Left:
        special = VTERM_KEY_LEFT;
        break;
    case Qt::Key_Right:
        special = VTERM_KEY_RIGHT;
        break;
    case Qt::Key_Home:
        special = VTERM_KEY_HOME;
        break;
    case Qt::Key_End:
        special = VTERM_KEY_END;
        break;
    case Qt::Key_PageUp:
        special = VTERM_KEY_PAGEUP;
        break;
    case Qt::Key_PageDown:
        special = VTERM_KEY_PAGEDOWN;
        break;
    case Qt::Key_Insert:
        special = VTERM_KEY_INS;
        break;
    case Qt::Key_Delete:
        special = VTERM_KEY_DEL;
        break;
    default:
        if (key >= Qt::Key_F1 && key <= Qt::Key_F12) {
            special = static_cast<VTermKey>(VTERM_KEY_FUNCTION(key - Qt::Key_F1 + 1));
        }
        break;
    }

    if (special != VTERM_KEY_NONE) {
        vterm_keyboard_key(d->vt, special, static_cast<VTermModifier>(mods));
    } else if ((modifiers & Qt::ControlModifier) && key >= Qt::Key_A && key <= Qt::Key_Z) {
        const uint32_t letter = static_cast<uint32_t>('a' + (key - Qt::Key_A));
        vterm_keyboard_unichar(d->vt, letter, static_cast<VTermModifier>(mods));
    } else {
        for (const auto codepoint : event->text().toUcs4()) {
            vterm_keyboard_unichar(d->vt, static_cast<uint32_t>(codepoint), static_cast<VTermModifier>(mods));
        }
    }
    update();
    event->accept();
}

void TerminalWidget::mousePressEvent(QMouseEvent* event)
{
    setFocus(Qt::MouseFocusReason);
    if (event->button() == Qt::MiddleButton) {
        QClipboard* clipboard = QGuiApplication::clipboard();
        if (clipboard->supportsSelection()) {
            d->scrollOffset = 0;
            sendPaste(d->vt, clipboard->text(QClipboard::Selection));
            update();
        }
        event->accept();
        return;
    }
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    d->anchor = cellUnder(event->position(), d->cellW, d->cellH, d->cols, d->rows);
    d->focus = d->anchor;
    d->selecting = true;
    d->hasSelection = false;
    update();
    event->accept();
}

void TerminalWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (!d->selecting) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    d->focus = cellUnder(event->position(), d->cellW, d->cellH, d->cols, d->rows);
    d->hasSelection = d->focus != d->anchor;
    update();
    event->accept();
}

void TerminalWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !d->selecting) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    d->selecting = false;
    if (d->hasSelection) {
        setSelectionClipboard(selectedText());
    }
    update();
    event->accept();
}

void TerminalWidget::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    const QPoint cell = cellUnder(event->position(), d->cellW, d->cellH, d->cols, d->rows);
    const int row = cell.y();
    const auto cellAt = [this, row](int col) {
        return displayedCell(d->scrollback, d->scrollOffset, d->screen, row, col);
    };
    if (!isWordCell(cellAt(cell.x()))) {
        d->hasSelection = false;
        update();
        event->accept();
        return;
    }
    int left = cell.x();
    int right = cell.x();
    while (left > 0 && isWordCell(cellAt(left - 1))) {
        --left;
    }
    while (right < d->cols - 1 && isWordCell(cellAt(right + 1))) {
        ++right;
    }
    d->anchor = QPoint(left, row);
    d->focus = QPoint(right, row);
    d->selecting = false;
    d->hasSelection = true;
    setSelectionClipboard(selectedText());
    update();
    event->accept();
}

void TerminalWidget::wheelEvent(QWheelEvent* event)
{
    d->wheelAccumulator += event->angleDelta().y();
    const int lines = d->wheelAccumulator / kWheelUnitsPerLine;
    d->wheelAccumulator -= lines * kWheelUnitsPerLine;
    const int maxOffset = static_cast<int>(d->scrollback.size());
    d->scrollOffset = std::clamp(d->scrollOffset + lines, 0, maxOffset);
    update();
    event->accept();
}

bool TerminalWidget::focusNextPrevChild(bool) { return false; }

}
