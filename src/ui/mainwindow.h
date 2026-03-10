#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QListWidget>
#include <QStackedWidget>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void registerBuiltInScenes(QListWidget* listWidget);

    QListWidget* m_listWidget;
    QStackedWidget* m_stackWidget;
    int m_lastValidRow = -1;
};
#endif // MAINWINDOW_H
