/* Force-included into gpu_gl_renderer.c on MSVC, which lacks the GCC atomic
 * builtins it uses. x64 only: with /volatile:ms (the MSVC x64 default), an
 * aligned int volatile read is an acquire and a volatile write is a release. */
#pragma once
#if defined(_MSC_VER) && !defined(__clang__)
#if !defined(_M_X64)
#error "msvc_atomics.h covers x64 only"
#endif
#define __ATOMIC_ACQUIRE 2
#define __ATOMIC_RELEASE 3
#define __atomic_load_n(p, order) (*(volatile int *)(p))
#define __atomic_store_n(p, v, order) ((void)(*(volatile int *)(p) = (v)))
#endif
