#ifndef UTASKLISTWIDGET_H
#define UTASKLISTWIDGET_H

#include <QWidget>
#include <QListWidget>

class UTaskListWidget : public QWidget
{
    Q_OBJECT
public:
    UTaskListWidget(QWidget *parent = nullptr);
    ~UTaskListWidget();

    void setHorizontal(bool horizontal);
    // 添加一个项
    void addItem(const QString &text);
    // 删除当前选中项
    void removeCurrentItem(int itemIndex);
    // 删除所有项
    void clearItems();

private:
    QListWidget *m_listWidget;
};


#endif // UTASKLISTWIDGET_H
