#pragma once

#include <QString>

class QDialog;

namespace belka::app {

inline constexpr int kDialogWidth = 640;
inline constexpr int kDialogHeight = 400;

enum class DialogSizing {
    Content,
    Resizable,
};

void applyDialogFrame(QDialog* dialog, DialogSizing sizing, const QString& settingsKey = {});

}
