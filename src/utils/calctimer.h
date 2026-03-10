#ifndef CALCTIMER_H
#define CALCTIMER_H

#include <QObject>
#include <QElapsedTimer>
#include <QTimer>

namespace Utils {

class CalcTimer : public QObject
{
    Q_OBJECT
public:
    explicit CalcTimer(QObject *parent = nullptr, int refreshInterval = 1000);

    // 获取当前累计耗时（ms）
    qint64 elapsedMs() const;
    // 状态查询
    bool isRunning() const;
    bool isPaused() const;

public slots:
    void start();    // 启动/恢复计时
    void pause();    // 暂停计时
    void resume();   // 恢复计时（语义封装）
    void stop();     // 停止计时（保留累计值）
    void reset();    // 重置所有状态（累计值清零）

signals:
    // 状态变更信号：是否运行、是否暂停
    void stateChanged(bool isRunning, bool isPaused);
    // 耗时更新信号：携带当前累计耗时（ms）
    void elapsedUpdated(qint64 elapsedMs);

private slots:
    void onTimerTimeout(); // 定时器超时回调

private:
    int m_refreshInterval;    // 定时器刷新间隔（ms）
    QTimer m_timer;           // 刷新定时器
    QElapsedTimer m_elapsedTimer; // 高精度耗时计算器（替代QDateTime）
    qint64 m_accumulatedMs;   // 累计耗时（ms）
    bool m_isRunning;         // 是否正在运行
    bool m_isPaused;          // 是否暂停
};

} // namespace Utils

#endif // CALCTIMER_H
