#include "app/dialogframe.h"

#include "theme/theme.h"

#include <QDialog>
#include <QLayout>
#include <QPoint>
#include <QRect>
#include <QSettings>
#include <QSize>
#include <QWidget>
#include <QtGlobal>

namespace belka::app {

namespace {

QString frameStyleSheet()
{
    return QStringLiteral(
        "QDialog { background: #2B2D30; }"
        "QLabel, QCheckBox, QRadioButton { color: #C8CCD4; background: transparent; }"
        "QLabel[dim=\"true\"] { color: #7F8691; }"
        "QPushButton { color: #C8CCD4; background: #3C3F41; border: none; border-radius: 4px; padding: 5px 14px; }"
        "QPushButton:hover { background: #4A4E55; }"
        "QPushButton:disabled { color: #7F8691; background: #35383D; }"
        "QPushButton#primary { color: %1; background: %2; }"
        "QPushButton#primary:hover { background: %3; }"
        "QPushButton#primary:disabled { color: #7F8691; background: #3C3E42; }")
        .arg(theme::accentText().name(), theme::accent().name(), theme::accentHover().name());
}

QString sizeSettingsKey(const QString& key)
{
    return QStringLiteral("dialogs/%1/size").arg(key);
}

QSize storedSize(const QString& key)
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    const QSize size = settings.value(sizeSettingsKey(key)).toSize();
    if (size.width() < kDialogWidth || size.height() < kDialogHeight)
        return QSize(kDialogWidth, kDialogHeight);
    return size;
}

void storeSize(const QString& key, const QSize& size)
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.setValue(sizeSettingsKey(key), size);
}

void centerOnParent(QDialog* dialog)
{
    const QWidget* parent = dialog->parentWidget();
    if (!parent)
        return;
    const QRect anchor = parent->window()->geometry();
    dialog->move(anchor.center() - QPoint(dialog->width() / 2, dialog->height() / 2));
}

}

void applyDialogFrame(QDialog* dialog, DialogSizing sizing, const QString& settingsKey)
{
    dialog->setStyleSheet(frameStyleSheet() + dialog->styleSheet());

    if (sizing == DialogSizing::Content) {
        dialog->layout()->activate();
        const int height = qMax(kDialogMinimumContentHeight, dialog->sizeHint().height());
        dialog->setFixedSize(kDialogWidth, height);
        centerOnParent(dialog);
        return;
    }

    dialog->setMinimumSize(kDialogWidth, kDialogHeight);
    dialog->resize(settingsKey.isEmpty() ? QSize(kDialogWidth, kDialogHeight) : storedSize(settingsKey));
    centerOnParent(dialog);
    if (!settingsKey.isEmpty()) {
        QObject::connect(dialog, &QDialog::finished, dialog, [dialog, settingsKey] {
            storeSize(settingsKey, dialog->size());
        });
    }
}

}
