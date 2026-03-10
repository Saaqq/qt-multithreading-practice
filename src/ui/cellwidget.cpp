#include "cellwidget.h"
#include <QHBoxLayout>

CellWidget::CellWidget(const QString &text, QWidget *parent) : QWidget(parent)
{
    m_textLabel = new QLabel(text);
    QHBoxLayout *layout =new QHBoxLayout(this);
    layout->addWidget(m_textLabel);

}

CellWidget::~CellWidget(){

}
