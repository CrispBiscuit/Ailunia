#pragma once

#include <chrono>
#include <cstdint>

// Idle memory reclaim.
//
// `trimFilePages()` gives the clean file-backed pages of the process back to the
// page cache: executable code, read-only data and font files. The pages stay in
// the page cache and come back on the next use, so a quiet session does not hold
// code it will never run again (greeter, PAM, calendar, image decoders, plugins
// that were opened once).
//
// Safety rule: a page is only released when /proc/self/pagemap reports it as
// present and file-backed. A copy-on-write page of a private file mapping looks
// identical in /proc/self/smaps, but madvise(MADV_DONTNEED) on it would restore
// the unrelocated file contents (relocated .data.rel.ro, .fini_array) and the
// next indirect call would crash.
namespace memory_trim {

  struct Result {
    std::uint32_t mappings = 0;
    std::uint64_t releasedKiB = 0;
  };

  // Return unused heap pages to the OS: jemalloc arena purge when built with
  // jemalloc, malloc_trim otherwise.
  void purgeAllocator();

  // Release clean file pages. Cheap enough to run on a timer.
  Result trimFilePages();

  // A shell redraws its bar clock continuously, so there is no reliable "quiet"
  // window; reclaim on a plain interval instead.
  constexpr auto kMinInterval = std::chrono::seconds(30);

  // Milliseconds until the next run, clamped for a poll() timeout. 0 means due.
  int nextWakeMs(std::chrono::steady_clock::time_point lastRun);

  // Purge the allocator and trim file pages when kMinInterval has passed.
  void maybeRun(std::chrono::steady_clock::time_point& lastRun);

} // namespace memory_trim
