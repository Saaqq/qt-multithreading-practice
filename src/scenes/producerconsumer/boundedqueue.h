#ifndef BOUNDEDQUEUE_H
#define BOUNDEDQUEUE_H

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <vector>

template <typename T>
class BoundedQueue
{
public:
    explicit BoundedQueue(size_t capacity = 1)
        : m_capacity(capacity > 0 ? capacity : 1)
    {
    }

    bool push(const T &item, bool *waited = nullptr)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        bool localWaited = false;
        // 队列满时阻塞生产者，直到有消费释放容量或队列被关闭。
        while (!m_closed && m_queue.size() >= m_capacity) {
            localWaited = true;
            m_notFull.wait(lock);
        }

        if (waited) {
            *waited = localWaited;
        }

        if (m_closed) {
            return false;
        }

        m_queue.push_back(item);
        if (m_queue.size() > m_peakSize) {
            m_peakSize = m_queue.size();
        }
        m_notEmpty.notify_one();
        return true;
    }

    bool pop(T &item, bool *waited = nullptr)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        bool localWaited = false;
        // 队列空时阻塞消费者，直到有新任务入队或队列被关闭。
        while (!m_closed && m_queue.empty()) {
            localWaited = true;
            m_notEmpty.wait(lock);
        }

        if (waited) {
            *waited = localWaited;
        }

        if (m_queue.empty()) {
            return false;
        }

        item = m_queue.front();
        m_queue.pop_front();
        m_notFull.notify_one();
        return true;
    }

    void close()
    {
        // 关闭后唤醒所有等待线程，确保 push/pop 能及时退出。
        std::lock_guard<std::mutex> lock(m_mutex);
        m_closed = true;
        m_notFull.notify_all();
        m_notEmpty.notify_all();
    }

    void reset()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.clear();
        m_closed = false;
        m_peakSize = 0;
    }

    size_t size() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_queue.size();
    }

    size_t peakSize() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_peakSize;
    }

    bool isClosed() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_closed;
    }

    std::vector<T> snapshot() const
    {
        // 用于 UI 侧只读展示，不改变真实队列状态。
        std::lock_guard<std::mutex> lock(m_mutex);
        return std::vector<T>(m_queue.begin(), m_queue.end());
    }

private:
    const size_t m_capacity;
    mutable std::mutex m_mutex;
    std::condition_variable m_notFull;
    std::condition_variable m_notEmpty;
    std::deque<T> m_queue;
    bool m_closed = false;
    size_t m_peakSize = 0;
};

#endif // BOUNDEDQUEUE_H
