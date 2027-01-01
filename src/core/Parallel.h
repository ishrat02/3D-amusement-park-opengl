// =============================================================================
//  Parallel.h  -  Spreads independent jobs over the processor cores
// =============================================================================
#pragma once
#include <functional>

// Calls job(0) .. job(count - 1) on several threads and waits until all are done.
// The jobs must not use OpenGL (the context belongs to the main thread).
// background: the threads leave the processor to the picture on the screen.
void parallelFor(int count, const std::function<void(int)>& job, bool background = false);
