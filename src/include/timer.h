#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>

class LauncherXTimer {
  public:
    using TimerCallback = std::function<int(void *)>;

    LauncherXTimer();

    LauncherXTimer(TimerCallback cb, void *arg, int64_t period);

    ~LauncherXTimer();

  public:
    void AddTask(TimerCallback &cb, void *arg, int64_t period);

    void Start();

  private:
    using Clock       = std::chrono::steady_clock;
    using MiliSeconds = std::chrono::milliseconds;

    typedef struct _LauncherXTask {
        void             *arg;
        TimerCallback     cb;
        Clock::duration   period;
        Clock::time_point nextActive;
    } LauncherXTask;

    struct EarlierTaskFirst {
        bool operator()(const LauncherXTask &a,
                        const LauncherXTask &b) const noexcept {
            return a.nextActive > b.nextActive;
        }
    };

    using TaskQueue =
        std::priority_queue<LauncherXTask, std::vector<LauncherXTask>,
                            EarlierTaskFirst>;

  private:
    bool                    m_quit;
    TaskQueue               m_tasks;
    std::thread             m_thread;
    std::mutex              m_mutex;
    std::condition_variable m_cond;
};
