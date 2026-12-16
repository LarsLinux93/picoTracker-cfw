/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Minimal stand-in for upstream picoTracker's System/Console/Trace so the
 * vendored drivers (SDIO) build without the full tracker framework.
 *
 * Upstream calls look like either
 *   Trace::Log("TAG", "printf %d style", 1);
 * or
 *   Trace::Log("TAG", "concat ", 1, " style");
 * We just print every argument in order, which reads fine for both forms.
 * Output goes to stdio (debug UART). Define HAL_TRACE_DEBUG=1 to also see
 * Trace::Debug() output.
 */
#ifndef HAL_TRACE_H_
#define HAL_TRACE_H_

#ifdef __cplusplus
#include <stdint.h>
#include <stdio.h>

#ifndef HAL_TRACE_DEBUG
#define HAL_TRACE_DEBUG 0
#endif

namespace Trace {
namespace detail {
inline void put(const char *s) { fputs(s ? s : "(null)", stdout); }
inline void put(char *s) { put((const char *)s); }
inline void put(int v) { printf("%d", v); }
inline void put(unsigned v) { printf("%u", v); }
inline void put(long v) { printf("%ld", v); }
inline void put(unsigned long v) { printf("%lu", v); }
inline void put(long long v) { printf("%lld", v); }
inline void put(unsigned long long v) { printf("%llu", v); }
inline void put(double v) { printf("%f", v); }
inline void put(const void *p) { printf("%p", p); }
inline void putAll() {}
template <typename T, typename... R> void putAll(T first, R... rest) {
  put(first);
  putAll(rest...);
}
} // namespace detail

template <typename... A> void Log(const char *tag, A... args) {
  printf("[%s] ", tag);
  detail::putAll(args...);
  putchar('\n');
}

template <typename... A> void Debug(A... args) {
  if (HAL_TRACE_DEBUG) {
    fputs("[DBG] ", stdout);
    detail::putAll(args...);
    putchar('\n');
  }
}
} // namespace Trace
#endif // __cplusplus

#endif
