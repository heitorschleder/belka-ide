#pragma once

#include <QMainWindow>

class QLabel;
class QStackedWidget;
class QToolButton;

namespace belka::app {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    enum class Tool { Console, Git, Channel };

    explicit MainWindow(QWidget* parent = nullptr);

    void showTool(Tool tool);

private:
    QWidget* buildTopBar();
    QWidget* buildToolRail();
    QWidget* buildPlaceholder(const QString& title, const QString& subtitle);
    void buildStatusBar();

    QStackedWidget* m_tools = nullptr;
    QList<QToolButton*> m_toolButtons;
    QLabel* m_spaceLabel = nullptr;
    QLabel* m_branchLabel = nullptr;
    QLabel* m_connectionLabel = nullptr;
};

}
