#pragma once

#include <algorithm>
#include <chrono>
#include <thread>

namespace client_test {

  template <typename Predicate>
  [[nodiscard]] bool wait_until(Predicate predicate,
      std::chrono::milliseconds timeout = std::chrono::seconds(3)) {
    using Clock = std::chrono::steady_clock;
    constexpr Clock::duration poll_interval = std::chrono::milliseconds(2);

    const auto deadline = Clock::now() + timeout;
    while (!predicate()) {
      const auto remaining = deadline - Clock::now();
      if (remaining <= Clock::duration::zero())
        return false;
      std::this_thread::sleep_for(std::min(poll_interval, remaining));
    }
    return true;
  }

}
