//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2026 SuperTuxKart-Team
//  SPDX-License-Identifier: GPL-3.0-or-later
//
//  std::thread, std::mutex, std::recursive_mutex and std::condition_variable
//  for the PS3.
//
//  The PSL1GHT GCC is built with the "single" thread model (GCC is built
//  before PSL1GHT and its pthreads exist), so libstdc++ leaves these classes
//  out. This header rebuilds the parts STK uses on top of the PSL1GHT
//  pthreads library (PTE, pthreads-embedded).
//
//  It switches itself off when libstdc++ has real thread support
//  (_GLIBCXX_HAS_GTHREADS), so a GCC rebuilt with --enable-threads=posix
//  needs no code change, the wrappers just fall through to the real headers.
//
//  Known limits compared to real libstdc++ threads
//  - std::mutex is not constexpr constructible, so a global mutex is set up
//    during static initialisation like any other global object
//  - thread arguments are stored with std::bind, they reach the thread
//    function as lvalues
//  - shared_ptr reference counts and function-local statics still use the
//    single thread code inside libstdc++, a rebuilt GCC fixes that

#ifndef HEADER_STK_PS3_THREADS_HPP
#define HEADER_STK_PS3_THREADS_HPP

#include <bits/c++config.h>

#if defined(__PPU__) && !defined(_GLIBCXX_HAS_GTHREADS)

#ifdef _GLIBCXX_THREAD_H
#error "libstdc++ bits/std_thread.h was included before the PS3 thread shim"
#endif
// Keep the placeholder std::thread and this_thread from libstdc++ out, this
// file defines the working ones
#define _GLIBCXX_THREAD_H 1
#define _GLIBCXX_THIS_THREAD_SLEEP_H 1

#include <system_error>
#include <bits/std_mutex.h>
#include <bits/unique_lock.h>
#include <chrono>
#include <cerrno>
#include <ctime>
#include <exception>
#include <functional>
#include <memory>
#include <system_error>
#include <type_traits>
#include <utility>

#include <pthread.h>

namespace std
{
namespace stk_ps3_detail
{
    // PTE needs pthread_init() once before the first thread, calling it
    // again only returns early
    inline void initPthreads()
    {
        static bool done = (pthread_init(), true);
        (void)done;
    }   // initPthreads

    inline void check(int err)
    {
        if (err != 0)
            __throw_system_error(err);
    }   // check

    // Type erased thread start routine, owns the function and its arguments
    struct StartBase
    {
        virtual ~StartBase() {}
        virtual void run() = 0;
    };

    template<typename Bound>
    struct Start : public StartBase
    {
        Bound m_call;
        explicit Start(Bound&& call) : m_call(std::move(call)) {}
        virtual void run() { m_call(); }
    };

    template<typename F, typename... Args>
    StartBase* makeStart(F&& f, Args&&... args)
    {
        typedef decltype(std::bind(std::forward<F>(f),
                                   std::forward<Args>(args)...)) Bound;
        return new Start<Bound>(std::bind(std::forward<F>(f),
                                          std::forward<Args>(args)...));
    }   // makeStart
}   // namespace stk_ps3_detail

// ----------------------------------------------------------------------------
class mutex
{
private:
    pthread_mutex_t m_mutex;

public:
    typedef pthread_mutex_t* native_handle_type;

    mutex()
    {
        stk_ps3_detail::initPthreads();
        stk_ps3_detail::check(pthread_mutex_init(&m_mutex, NULL));
    }
    ~mutex()                       { pthread_mutex_destroy(&m_mutex); }
    mutex(const mutex&)            = delete;
    mutex& operator=(const mutex&) = delete;

    void lock()       { stk_ps3_detail::check(pthread_mutex_lock(&m_mutex)); }
    bool try_lock()   { return pthread_mutex_trylock(&m_mutex) == 0; }
    void unlock()     { pthread_mutex_unlock(&m_mutex); }
    native_handle_type native_handle() { return &m_mutex; }
};   // mutex

// ----------------------------------------------------------------------------
class recursive_mutex
{
private:
    pthread_mutex_t m_mutex;

public:
    typedef pthread_mutex_t* native_handle_type;

    recursive_mutex()
    {
        stk_ps3_detail::initPthreads();
        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        int err = pthread_mutex_init(&m_mutex, &attr);
        pthread_mutexattr_destroy(&attr);
        stk_ps3_detail::check(err);
    }
    ~recursive_mutex() { pthread_mutex_destroy(&m_mutex); }
    recursive_mutex(const recursive_mutex&)            = delete;
    recursive_mutex& operator=(const recursive_mutex&) = delete;

    void lock()       { stk_ps3_detail::check(pthread_mutex_lock(&m_mutex)); }
    bool try_lock()   { return pthread_mutex_trylock(&m_mutex) == 0; }
    void unlock()     { pthread_mutex_unlock(&m_mutex); }
    native_handle_type native_handle() { return &m_mutex; }
};   // recursive_mutex

// ----------------------------------------------------------------------------
class condition_variable
{
private:
    pthread_cond_t m_cond;

public:
    typedef pthread_cond_t* native_handle_type;

    condition_variable()
    {
        stk_ps3_detail::initPthreads();
        stk_ps3_detail::check(pthread_cond_init(&m_cond, NULL));
    }
    ~condition_variable() { pthread_cond_destroy(&m_cond); }
    condition_variable(const condition_variable&)            = delete;
    condition_variable& operator=(const condition_variable&) = delete;

    void notify_one() noexcept { pthread_cond_signal(&m_cond); }
    void notify_all() noexcept { pthread_cond_broadcast(&m_cond); }

    // Unlocks the mutex, sleeps until notified, locks the mutex again
    void wait(unique_lock<mutex>& lock)
    {
        stk_ps3_detail::check(
            pthread_cond_wait(&m_cond, lock.mutex()->native_handle()));
    }   // wait

    template<typename Predicate>
    void wait(unique_lock<mutex>& lock, Predicate pred)
    {
        while (!pred())
            wait(lock);
    }   // wait

    native_handle_type native_handle() { return &m_cond; }
};   // condition_variable

// ----------------------------------------------------------------------------
class thread
{
public:
    class id
    {
    private:
        void*        m_ptr;
        unsigned int m_reuse;

    public:
        id() noexcept : m_ptr(NULL), m_reuse(0) {}
        explicit id(const pthread_t& t) noexcept : m_ptr(t.p), m_reuse(t.x) {}

        friend bool operator==(id a, id b) noexcept
        {
            return a.m_ptr == b.m_ptr && a.m_reuse == b.m_reuse;
        }
        friend bool operator!=(id a, id b) noexcept { return !(a == b); }
        friend bool operator<(id a, id b) noexcept
        {
            return a.m_ptr < b.m_ptr ||
                   (a.m_ptr == b.m_ptr && a.m_reuse < b.m_reuse);
        }
        friend struct hash<thread::id>;
    };   // id

    typedef pthread_t native_handle_type;

private:
    pthread_t m_handle;
    bool      m_joinable;

    // 1 MB per thread, PTE's default is too small for script compiling and
    // XML parsing, and the PS3 has 256 MB in total
    static const size_t STACK_SIZE = 1024 * 1024;

    static void* run(void* arg)
    {
        unique_ptr<stk_ps3_detail::StartBase>
            start(static_cast<stk_ps3_detail::StartBase*>(arg));
        // An exception must not leave a pthread start routine, same rule
        // as std::thread
        try
        {
            start->run();
        }
        catch (...)
        {
            std::terminate();
        }
        return NULL;
    }   // run

public:
    thread() noexcept : m_handle(), m_joinable(false) {}

    template<typename F, typename... Args,
             typename = typename enable_if<!is_same<
                 typename decay<F>::type, thread>::value>::type>
    explicit thread(F&& f, Args&&... args) : m_handle(), m_joinable(false)
    {
        stk_ps3_detail::initPthreads();
        unique_ptr<stk_ps3_detail::StartBase> start(
            stk_ps3_detail::makeStart(std::forward<F>(f),
                                      std::forward<Args>(args)...));
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, STACK_SIZE);
        int err = pthread_create(&m_handle, &attr, &thread::run, start.get());
        pthread_attr_destroy(&attr);
        stk_ps3_detail::check(err);
        // The new thread owns it now
        start.release();
        m_joinable = true;
    }

    thread(const thread&)            = delete;
    thread& operator=(const thread&) = delete;

    thread(thread&& other) noexcept
        : m_handle(other.m_handle), m_joinable(other.m_joinable)
    {
        other.m_joinable = false;
    }

    thread& operator=(thread&& other) noexcept
    {
        if (m_joinable)
            std::terminate();
        m_handle         = other.m_handle;
        m_joinable       = other.m_joinable;
        other.m_joinable = false;
        return *this;
    }

    ~thread()
    {
        if (m_joinable)
            std::terminate();
    }

    bool joinable() const noexcept { return m_joinable; }

    void join()
    {
        if (!m_joinable)
            __throw_system_error(EINVAL);
        stk_ps3_detail::check(pthread_join(m_handle, NULL));
        m_joinable = false;
    }   // join

    void detach()
    {
        if (!m_joinable)
            __throw_system_error(EINVAL);
        stk_ps3_detail::check(pthread_detach(m_handle));
        m_joinable = false;
    }   // detach

    void swap(thread& other) noexcept
    {
        std::swap(m_handle, other.m_handle);
        std::swap(m_joinable, other.m_joinable);
    }   // swap

    id get_id() const noexcept { return m_joinable ? id(m_handle) : id(); }
    native_handle_type native_handle() { return m_handle; }

    // The Cell PPU is one core with two hardware threads
    static unsigned int hardware_concurrency() noexcept { return 2; }
};   // thread

inline void swap(thread& a, thread& b) noexcept { a.swap(b); }

template<>
struct hash<thread::id>
{
    size_t operator()(const thread::id& t) const noexcept
    {
        return hash<void*>()(t.m_ptr) ^ t.m_reuse;
    }
};

// ----------------------------------------------------------------------------
namespace this_thread
{
    inline thread::id get_id() noexcept { return thread::id(pthread_self()); }
    inline void yield() noexcept { sched_yield(); }

    template<typename Rep, typename Period>
    inline void sleep_for(const chrono::duration<Rep, Period>& d)
    {
        if (d <= d.zero())
            return;
        chrono::seconds s = chrono::duration_cast<chrono::seconds>(d);
        chrono::nanoseconds ns =
            chrono::duration_cast<chrono::nanoseconds>(d - s);
        struct timespec ts;
        ts.tv_sec  = static_cast<time_t>(s.count());
        ts.tv_nsec = static_cast<long>(ns.count());
        pthread_delay_np(&ts);
    }   // sleep_for

    template<typename Clock, typename Duration>
    inline void sleep_until(const chrono::time_point<Clock, Duration>& t)
    {
        sleep_for(t - Clock::now());
    }   // sleep_until
}   // namespace this_thread

}   // namespace std

#endif   // __PPU__ without gthreads

#endif   // HEADER_STK_PS3_THREADS_HPP
