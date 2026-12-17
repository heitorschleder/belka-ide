#pragma once

#include <QString>

class QDialog;
class QWidget;

namespace belka::app {

inline constexpr int kDialogWidth = 640;
inline constexpr int kDialogHeight = 400;

enum class DialogSizing {
    Content,
    Resizable,
};

void applyDialogFrame(QDialog* dialog, DialogSizing sizing, const QString& settingsKey = {});
QWidget* dialogFooter(QDialog* dialog, const QString& confirmText);

}
