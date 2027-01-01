#include "core/Parallel.h"
#include <windows.h>

namespace {
struct Work {
    const std::function<void(int)>* job;
    volatile LONG next;
    int count;
};

DWORD WINAPI worker(LPVOID data) {
    Work& w = *static_cast<Work*>(data);
    for (;;) {
        int i = (int)InterlockedIncrement(&w.next) - 1;    // every thread takes the next free job
        if (i >= w.count) return 0;
        (*w.job)(i);
    }
}
}

void parallelFor(int count, const std::function<void(int)>& job, bool background) {
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    int extra = (int)info.dwNumberOfProcessors - 1;
    if (extra > count - 1) extra = count - 1;
    if (extra > 15) extra = 15;

    Work w = {&job, 0, count};
    HANDLE threads[15];
    int started = 0;
    for (int i = 0; i < extra; ++i) {
        HANDLE t = CreateThread(nullptr, 0, worker, &w, 0, nullptr);
        if (t && background) SetThreadPriority(t, THREAD_PRIORITY_LOWEST);
        if (t) threads[started++] = t;
    }
    worker(&w);                                            // this thread helps, too
    if (started > 0) WaitForMultipleObjects((DWORD)started, threads, TRUE, INFINITE);
    for (int i = 0; i < started; ++i) CloseHandle(threads[i]);
}
