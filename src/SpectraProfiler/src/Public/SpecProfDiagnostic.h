#pragma once
#include "SpectraProfiler.h"
#include "SpecProfCompiler.h"

// SPEC_PROF_DEBUG_CHECKS (0/1) comes from SPEC_PROF_ENABLE_DEBUG_CHECKS=ON/OFF; unset (AUTO) follows _DEBUG.
#if defined(SPEC_PROF_DEBUG_CHECKS)
#define SPEC_PROF_BUILD_DEBUG SPEC_PROF_DEBUG_CHECKS
#elif defined(_DEBUG)
#define SPEC_PROF_BUILD_DEBUG 1
#else
#define SPEC_PROF_BUILD_DEBUG 0
#endif
#define SPEC_PROF_BUILD_RELEASE (!SPEC_PROF_BUILD_DEBUG)

#if SPEC_PROF_BUILD_DEBUG

#define SPEC_PROF_ASSERT(expr)                                     \
        do {                                                   \
            if (!(expr)) {                                    \
                SPEC_PROF_DEBUG_BREAK();                              \
                SPEC_PROF_TRAP();                                     \
            }                                                  \
        } while (0)

#else

#define SPEC_PROF_ASSERT(expr) do { (void)sizeof(expr); } while (0)

#endif

#if SPEC_PROF_BUILD_DEBUG
#define SPEC_PROF_ASSUME(expr) SPEC_PROF_ASSERT(expr)
#else
#if SPEC_PROF_COMPILER_MSVC
#define SPEC_PROF_ASSUME(expr) __assume(expr)
#elif SPEC_PROF_COMPILER_CLANG || SPEC_PROF_COMPILER_GCC
#define SPEC_PROF_ASSUME(expr) do { if (!(expr)) __builtin_unreachable(); } while (0)
#else
#define SPEC_PROF_ASSUME(expr) do { } while (0)
#endif
#endif

#if SPEC_PROF_BUILD_DEBUG
#define SPEC_PROF_DEBUG_ASSERT(expr) SPEC_PROF_ASSERT(expr)
#define SPEC_PROF_DEBUG_ASSUME(expr) SPEC_PROF_ASSUME(expr)
#else
#define SPEC_PROF_DEBUG_ASSERT(expr) do {} while (0)
#define SPEC_PROF_DEBUG_ASSUME(expr) do {} while (0)
#endif

#define SPEC_PROF_STATIC_ASSERT(expr, msg) static_assert(expr, msg)

#define SPEC_PROF_UNUSED(x) (void)(x)
