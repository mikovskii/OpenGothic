#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>

/// Even frame pacing. Whole milliseconds are not enough: 1000/60 gives 62.5 frames per second.
class FrameLimiter final {
  public:
    using Clock = std::chrono::steady_clock;

    void setLimit(int fps) { limit = std::max(fps,0); }

    /// @param cap additional limit, 0 if there is none
    /// @return when the next frame may start; not later than one period from now
    Clock::time_point next(Clock::time_point now, int cap = 0) {
      int fps = limit;
      if(cap>0)
        fps = fps>0 ? std::min(fps,cap) : cap;
      if(fps<=0) {
        slot = now;
        return now;
        }
      const auto period = Clock::duration(std::chrono::nanoseconds(std::chrono::seconds(1))/fps);
      slot += period;
      // a small delay is caught up with the next frame, a long one is forgotten
      if(slot+period<now || now+period<slot)
        slot = now;
      return slot;
      }

  private:
    int               limit = 0;
    Clock::time_point slot;
  };
