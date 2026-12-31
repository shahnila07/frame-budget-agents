/* timer.h - high resolution clock and sleep that work on Windows, Linux and macOS. */
#ifndef TIMER_H
#define TIMER_H

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static inline double now_ms(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER c;
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&c);
    return 1000.0 * (double)c.QuadPart / (double)freq.QuadPart;
}
static inline void sleep_ms(double ms)
{
    if (ms > 0)
        Sleep((DWORD)ms);
}
#else
#include <time.h>
static inline double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}
static inline void sleep_ms(double ms)
{
    struct timespec t;
    if (ms <= 0)
        return;
    t.tv_sec = (time_t)(ms / 1000);
    t.tv_nsec = (long)((ms - t.tv_sec * 1000) * 1e6);
    nanosleep(&t, NULL);
}
#endif

#endif
