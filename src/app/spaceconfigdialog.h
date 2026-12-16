#pragma once

#include <QDialog>
#include <QStringList>

#include <memory>

namespace belka::app {

class SpaceConfigDialog : public QDialog {
    Q_OBJECT

public:
    SpaceConfigDialog(const QString& spaceCwd, const QStringList& patterns, const QStringList& agentCwds,
                      QWidget* parent = nullptr);
    ~SpaceConfigDialog() override;

    QStringList patterns() const;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
