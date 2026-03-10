#ifndef CELLWIDGET_H
#define CELLWIDGET_H
#include<QLabel>

class CellWidget : public QWidget
{
    Q_OBJECT
public:
    explicit CellWidget(const QString &text, QWidget *parent = nullptr);
    ~CellWidget();


private:
    QLabel *m_textLabel;

};

#endif // CELLWIDGET_H
