#include "UTaskListWidget.h"
#include "cellwidget.h"

#include <QHBoxLayout>
#include <QVBoxLayout>



UTaskListWidget::UTaskListWidget(QWidget *parent) : QWidget(parent)
{

    m_listWidget = new QListWidget;
    QVBoxLayout *mainHboxLayout = new QVBoxLayout(this);
    mainHboxLayout->addWidget(m_listWidget);
}

UTaskListWidget::~UTaskListWidget()
{
}


void UTaskListWidget::addItem(const QString &text)
{
    QListWidgetItem *item = new QListWidgetItem(m_listWidget);
    item->setSizeHint(QSize(120, 80));

    CellWidget *cellWidget = new CellWidget(text);
    m_listWidget->setItemWidget(item, cellWidget);
}

void UTaskListWidget::setHorizontal(bool horizontal)
{
    m_listWidget->setFlow(horizontal ? QListWidget::LeftToRight : QListWidget::TopToBottom);
    // 如果是水平排列，可以设置网格大小固定，使得每个项宽度一致
    if (horizontal) {
        m_listWidget->setGridSize(QSize(120, 80)); // 可根据实际内容调整
        m_listWidget->setViewMode(QListWidget::IconMode); // 让项可自由移动？通常用ListMode
    } else {
        m_listWidget->setGridSize(QSize()); // 恢复默认
    }
}

void UTaskListWidget::removeCurrentItem(int itemIndex)
{
    if (!m_listWidget) {
        return;
    }
    QListWidgetItem *item = m_listWidget->takeItem(itemIndex);
    delete item;
}

void UTaskListWidget::clearItems()
{
    if (!m_listWidget) {
        return;
    }
    m_listWidget->clear();
}



