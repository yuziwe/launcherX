#include "timer.h"

LauncherXTimer::LauncherXTimer() : m_quit(false) {}

LauncherXTimer::LauncherXTimer(TimerCallback cb, void *arg, int64_t period)
    : m_quit(false) {
    AddTask(cb, arg, period);
}

LauncherXTimer::~LauncherXTimer() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_quit = true;
    }

    m_cond.notify_all();

    if (m_thread.joinable()) {
        m_thread.join();
    }
}

void LauncherXTimer::AddTask(TimerCallback &cb, void *arg, int64_t period) {
    if (!cb || period <= 0)
        return;

    LauncherXTask task;
    task.cb         = cb;
    task.arg        = arg;
    task.period     = MiliSeconds(period);
    task.nextActive = std::chrono::steady_clock::now() + task.period;

    {
        std::lock_guard lock(m_mutex);

        if (m_quit)
            return;

        m_tasks.push(task);
    }

    m_cond.notify_one();
}

void LauncherXTimer::Start() {
    if (m_thread.joinable())
        return;

    m_thread = std::thread([this]() {
        std::unique_lock<std::mutex> lock(m_mutex);

        while (!m_quit) {
            if (m_tasks.empty()) {
                m_cond.wait(lock,
                            [this]() { return m_quit || !m_tasks.empty(); });

                continue;
            }

            auto task = m_tasks.top();

            if (Clock::now() < task.nextActive) {
                m_cond.wait_until(lock, task.nextActive);
                continue;
            }

            m_tasks.pop();

            lock.unlock();

            if (task.cb) {
                task.cb(task.arg);
            }

            lock.lock();

            if (!m_quit && task.period.count() > 0) {
                task.nextActive += task.period;
                m_tasks.push(task);
            }
        }
    });
}
