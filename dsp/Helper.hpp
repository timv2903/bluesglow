// Bluesglow – a helper thread for the audio thread
//
// Runs one job (the second amp of Dual Amp) next to the audio thread on another
// CPU core. post() hands the job over, finish() returns when it is done. If the
// helper has not started by then, because the system did not wake it up in time,
// the audio thread takes the job back and does it itself: it never waits for a
// thread that is not running, and the result is the same either way.
//
// The helper asks for the priority of the audio thread. Whether it gets a
// real-time priority depends on the system's limits; without it, it still helps
// whenever a core is free.
//
// post() and finish() are called by the audio thread and neither lock nor
// allocate. start() and stop() are not real-time safe.
#pragma once

#include <atomic>
#include <thread>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#endif
#if defined(__SSE2__)
#include <xmmintrin.h>
#endif

namespace bf {

class Helper {
public:
    using Job = void (*)(void*);

    Helper() = default;
    ~Helper() { stop(); }
    Helper(const Helper&) = delete;
    Helper& operator=(const Helper&) = delete;

    // false if there is only one core or no thread to be had: finish() does the jobs then
    bool start() noexcept
    {
        if (thread_.joinable()) return true;
        if (std::thread::hardware_concurrency() < 2) return false;
        quit_.store(false);
        state_.store(Idle);
        try {
            thread_ = std::thread([this] { run(); });
        } catch (...) {
            return false;
        }
        return true;
    }
    void stop() noexcept
    {
        if (!thread_.joinable()) return;
        quit_.store(true);
        wake_.post();
        thread_.join();
    }
    bool running() const noexcept { return thread_.joinable(); }

    void post(Job job, void* arg) noexcept
    {
        job_ = job;
        arg_ = arg;
        if (!running()) return;
        fpu_ = fpuMode();
        priority_.store(callerPriority(), std::memory_order_relaxed);
        state_.store(Posted);
        // still awake from the job before? Then no system call is needed
        if (asleep_.load()) wake_.post();
    }

    // true if the helper did the job
    bool finish() noexcept
    {
        int s = Posted;
        if (!running() || state_.compare_exchange_strong(s, Idle)) {
            job_(arg_);
            return false;
        }
        for (int k = 0; k < kSpin && s != Done; ++k) {
            pause();
            s = state_.load(std::memory_order_acquire);
        }
        // takes longer: sleep, in case the helper needs this very core
        if (s != Done) {
            s = Running;
            if (state_.compare_exchange_strong(s, Awaited)) done_.wait();
        }
        state_.store(Idle);
        return true;
    }

private:
    // Awaited: running, and the audio thread sleeps until it is done
    enum { Idle, Posted, Running, Awaited, Done };
    static constexpr int kSpin = 4000;   // pauses, some 50-150 us

#ifdef _WIN32
    struct Semaphore {
        HANDLE h = CreateSemaphoreW(nullptr, 0, 1 << 20, nullptr);
        ~Semaphore() { CloseHandle(h); }
        void post() noexcept { ReleaseSemaphore(h, 1, nullptr); }
        void wait() noexcept { WaitForSingleObject(h, INFINITE); }
    };
    // hosts raise their audio thread through MMCSS, which cannot be asked for: always the highest one
    static int callerPriority() noexcept { return THREAD_PRIORITY_TIME_CRITICAL; }
    static void setPriority(int p) noexcept { SetThreadPriority(GetCurrentThread(), p); }
#else
    struct Semaphore {
        sem_t s;
        Semaphore() { sem_init(&s, 0, 0); }
        ~Semaphore() { sem_destroy(&s); }
        void post() noexcept { sem_post(&s); }
        void wait() noexcept { while (sem_wait(&s) != 0 && errno == EINTR) {} }
    };
    static int callerPriority() noexcept
    {
        int policy = SCHED_OTHER;
        sched_param sp {};
        pthread_getschedparam(pthread_self(), &policy, &sp);
        return policy == SCHED_FIFO || policy == SCHED_RR ? sp.sched_priority : 0;
    }
    static void setPriority(int p) noexcept
    {
        sched_param sp {};
        sp.sched_priority = p;
        pthread_setschedparam(pthread_self(), p > 0 ? SCHED_FIFO : SCHED_OTHER, &sp);   // refused: stays as it is
    }
#endif
    static inline void pause() noexcept
    {
#if defined(__SSE2__)
        _mm_pause();
#elif defined(__aarch64__)
        asm volatile("yield");
#endif
    }
    // rounding and denormal mode: the same as on the audio thread, or the results differ
    static unsigned long long fpuMode() noexcept
    {
#if defined(__SSE2__)
        return _mm_getcsr();
#elif defined(__aarch64__)
        unsigned long long m;
        asm volatile("mrs %0, fpcr" : "=r"(m));
        return m;
#else
        return 0;
#endif
    }
    static void setFpuMode(unsigned long long m) noexcept
    {
#if defined(__SSE2__)
        _mm_setcsr(static_cast<unsigned>(m));
#elif defined(__aarch64__)
        asm volatile("msr fpcr, %0" : : "r"(m));
#else
        (void)m;
#endif
    }

    void run() noexcept
    {
        int priority = -1;   // not set yet
        for (;;) {
            // the next job of the same buffer follows within microseconds
            bool posted = false;
            for (int k = 0; k < kSpin && !posted; ++k) {
                posted = state_.load(std::memory_order_relaxed) == Posted;
                if (!posted) pause();
            }
            if (!posted) {
                asleep_.store(true);
                if (state_.load() != Posted && !quit_.load()) wake_.wait();
                asleep_.store(false);
            }
            if (quit_.load()) return;
            int s = Posted;
            if (!state_.compare_exchange_strong(s, Running)) continue;   // taken back, or woken for nothing
            const int p = priority_.load(std::memory_order_relaxed);
            setFpuMode(fpu_);
            job_(arg_);
            if (state_.exchange(Done) == Awaited) done_.post();
            if (p != priority) setPriority(priority = p);
        }
    }

    std::thread thread_;
    Semaphore wake_, done_;
    std::atomic<int> state_ { Idle }, priority_ { 0 };
    std::atomic<bool> quit_ { false }, asleep_ { false };
    Job job_ = nullptr;
    void* arg_ = nullptr;
    unsigned long long fpu_ = 0;
};

} // namespace bf
