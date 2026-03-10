#include "utils/calctimer.h"
#include <QDebug>
#include <QElapsedTimer> // 替换QDateTime，精度更高、性能更好

// 命名空间隔离，避免全局符号冲突
namespace Utils {

CalcTimer::CalcTimer(QObject *parent, int refreshInterval)
    : QObject(parent)
    , m_refreshInterval(qMax(1, refreshInterval)) // 确保间隔≥1ms，避免无效值
    , m_timer(this)
    , m_accumulatedMs(0)
    , m_isRunning(false)
    , m_isPaused(false)
{
    // 初始化定时器
    m_timer.setInterval(m_refreshInterval);
    connect(&m_timer, &QTimer::timeout, this, &CalcTimer::onTimerTimeout);

    // 显式初始化QElapsedTimer（相比QDateTime，专为耗时计算设计，精度更高）
    m_elapsedTimer = QElapsedTimer();
}

qint64 CalcTimer::elapsedMs() const
{
    if (!m_isRunning || m_isPaused) {
        return m_accumulatedMs;
    }

    // QElapsedTimer::elapsed() 是高精度耗时计算，比msecsTo更高效
    const qint64 currentElapsed = m_elapsedTimer.elapsed();
    const qint64 totalElapsed = m_accumulatedMs + currentElapsed;

    return totalElapsed;
}

bool CalcTimer::isRunning() const
{
    return m_isRunning;
}

bool CalcTimer::isPaused() const
{
    return m_isPaused;
}

void CalcTimer::start()
{
    if (m_isRunning && !m_isPaused) {
        qWarning() << "[CalcTimer] Ignore start: Timer is already running";
        return;
    }

    // 暂停状态恢复：无需重置累计值，仅重启计时器
    if (m_isPaused) {
        m_elapsedTimer.restart();
        m_isPaused = false;
    }
    // 全新启动：重置计时器和状态
    else {
        m_accumulatedMs = 0;
        m_elapsedTimer.start();
        m_isRunning = true;
    }

    m_timer.start();
    emit stateChanged(m_isRunning, m_isPaused);
    emit elapsedUpdated(elapsedMs()); // 立即更新UI，避免延迟
}

void CalcTimer::pause()
{
    if (!m_isRunning || m_isPaused) {
        qWarning() << "[CalcTimer] Ignore pause: Timer is not running or already paused";
        return;
    }

    m_timer.stop();

    // 累加当前耗时到累计值（使用const保证线程安全，避免意外修改）
    const qint64 currentElapsed = elapsedMs();
    m_accumulatedMs = currentElapsed;
    m_isPaused = true;

    emit stateChanged(m_isRunning, m_isPaused);
    emit elapsedUpdated(elapsedMs());
}

void CalcTimer::resume()
{
    // 语义封装：恢复等价于start，但增加前置校验
    if (!m_isRunning || !m_isPaused) {
        qWarning() << "[CalcTimer] Ignore resume: Timer is not paused";
        return;
    }
    start();
}

void CalcTimer::stop()
{
    if (!m_isRunning) {
        qWarning() << "[CalcTimer] Ignore stop: Timer is not running";
        return;
    }

    m_timer.stop();

    // 最终累加耗时，确保数据一致性
    m_accumulatedMs = elapsedMs();
    m_isRunning = false;
    m_isPaused = false;

    emit stateChanged(m_isRunning, m_isPaused);
    emit elapsedUpdated(elapsedMs());
}

void CalcTimer::reset()
{
    m_timer.stop();

    // 原子化重置所有状态，避免部分变量未重置导致的异常
    m_isRunning = false;
    m_isPaused = false;
    m_accumulatedMs = 0;
    m_elapsedTimer.invalidate(); // 显式失效计时器，而非赋值空QDateTime

    emit stateChanged(m_isRunning, m_isPaused);
    emit elapsedUpdated(0); // 明确发送重置后的0值
}

void CalcTimer::onTimerTimeout()
{
    // 双重校验：避免定时器在状态变更期间触发无效回调
    if (!m_isRunning || m_isPaused) {
        m_timer.stop();
        return;
    }

    emit elapsedUpdated(elapsedMs());
}

} // namespace Utils
