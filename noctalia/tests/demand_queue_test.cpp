#include "core/demand_queue.h"
#include "tests/test_check.h"

#include <atomic>
#include <chrono>
#include <semaphore>
#include <thread>

using namespace std::chrono_literals;

int main() {
  DemandQueue queue("test-demand", 2, DemandQueue::Shutdown::Drain, 1, 25ms);
  TEST_CHECK(queue.workerCount() == 0);
  TEST_CHECK(!queue.post({}));
  std::counting_semaphore<2> started(0), resume(0);
  std::binary_semaphore done(0);
  auto blocked = [&] {
    started.release();
    resume.acquire();
  };

  for (int i = 0; i < 2; ++i) {
    TEST_CHECK(queue.post(blocked));
    TEST_CHECK(started.try_acquire_for(2s));
  }
  TEST_CHECK(queue.workerCount() == 2);
  TEST_CHECK(queue.post([&] { done.release(); }));
  TEST_CHECK(!queue.post([] {}));
  resume.release(2);
  TEST_CHECK(done.try_acquire_for(2s));
  const auto deadline = std::chrono::steady_clock::now() + 2s;
  while (queue.workerCount() && std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(2ms);
  }
  TEST_CHECK(queue.workerCount() == 0);
  TEST_CHECK(queue.post([&] {
    TEST_CHECK(queue.post([&] { done.release(); }));
  }));
  TEST_CHECK(done.try_acquire_for(2s));
  queue.stop();
  TEST_CHECK(queue.workerCount() == 0 && !queue.post([] {}));

  // A task in progress must finish in both cases. Only the script event
  // queue must also drain its pending tasks.
  for (const auto mode : {DemandQueue::Shutdown::Drain, DemandQueue::Shutdown::CancelPending}) {
    DemandQueue serial("test-shutdown", 1, mode);
    std::atomic<int> completed = 0;
    TEST_CHECK(serial.post([&] {
      blocked();
      ++completed;
    }));
    TEST_CHECK(started.try_acquire_for(2s));
    TEST_CHECK(serial.post([&] { ++completed; }));
    std::thread stop([&] { serial.stop(); });
    const auto stopDeadline = std::chrono::steady_clock::now() + 2s;
    while (serial.post([] {})) {
      TEST_CHECK(std::chrono::steady_clock::now() < stopDeadline);
      std::this_thread::sleep_for(1ms);
    }
    resume.release();
    stop.join();
    TEST_CHECK(completed == (mode == DemandQueue::Shutdown::Drain ? 2 : 1));
  }
}
