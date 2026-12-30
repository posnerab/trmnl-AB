#pragma once
#include <stdint.h>
#include "almanac.h"

// Hold a clock across deep sleep only. A power cycle, a backwards jump or
// significant accumulated RTC drift needs a fresh sync before showing times.
namespace Reserve {
constexpr uint32_t maxAge = 72 * 3600;
constexpr unsigned count = sizeof(schedule) / sizeof(schedule[0]);
struct Selection { const Row *row; uint32_t sleep; };
inline Selection selectRow(uint32_t now, uint32_t synced) {
  if (!synced || now < synced || now - synced >= maxAge ||
      now < schedule[0].from || now >= expires) return {nullptr, 0};
  unsigned lo = 0, hi = count;
  while (hi - lo > 1) {
    const unsigned mid = (lo + hi) / 2;
    if (schedule[mid].from <= now) lo = mid; else hi = mid;
  }
  uint32_t until = hi == count ? expires : schedule[hi].from;
  if (until > synced + maxAge) until = synced + maxAge;
  const uint32_t wait = until - now + 2;
  return {&schedule[lo], wait < 60 ? 60u : wait > 900 ? 900u : wait};
}
}
