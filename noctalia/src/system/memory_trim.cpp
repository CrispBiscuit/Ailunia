#include "system/memory_trim.h"

#include "core/log.h"

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <malloc.h>
#include <string>
#include <string_view>
#include <sys/mman.h>
#include <unistd.h>

#ifdef NOCTALIA_USE_JEMALLOC
#include <jemalloc/jemalloc.h>

// MALLCTL_ARENAS_ALL is the number -1, so it must be stringified before it can
// be concatenated into a mallctl name.
#define MEMORY_TRIM_STRINGIFY_HELPER(x) #x
#define MEMORY_TRIM_STRINGIFY(x) MEMORY_TRIM_STRINGIFY_HELPER(x)
#define MEMORY_TRIM_PURGE_NAME "arena." MEMORY_TRIM_STRINGIFY(MALLCTL_ARENAS_ALL) ".purge"
#endif

namespace {

  constexpr Logger kLog("memory");

  // /proc/self/pagemap: bit 63 = present, bit 61 = file-backed. A copy-on-write
  // page is anonymous, so bit 61 is clear for it.
  constexpr std::uint64_t kPresentBit = 1ULL << 63;
  constexpr std::uint64_t kFileBackedBit = 1ULL << 61;

  std::size_t pageSize() {
    static const std::size_t value = static_cast<std::size_t>(::sysconf(_SC_PAGESIZE));
    return value > 0 ? value : 4096;
  }

  struct Mapping {
    std::uintptr_t start = 0;
    std::uintptr_t end = 0;
    std::uint64_t rssKiB = 0;
    std::uint64_t anonymousKiB = 0;
    std::uint64_t swapKiB = 0;
    bool candidate = false;
    bool executable = false;
  };

  bool endsWith(std::string_view text, std::string_view suffix) {
    return text.size() >= suffix.size() && text.substr(text.size() - suffix.size()) == suffix;
  }

  // Paths that must never be trimmed: devices, anonymous memfds, replaced files.
  bool isSkippedPath(std::string_view path) {
    return path.substr(0, 5) == "/dev/" || path.substr(0, 7) == "/memfd:" || endsWith(path, "(deleted)");
  }

  bool isFontFile(std::string_view path) {
    return endsWith(path, ".ttf") || endsWith(path, ".ttc") || endsWith(path, ".otf");
  }

  // A /proc/self/smaps header line starts with a hex address range.
  bool isHeaderLine(const std::string& line) {
    const std::size_t dash = line.find('-');
    return dash > 0 && dash < 24 && std::isxdigit(static_cast<unsigned char>(line[0])) != 0;
  }

  // Parse one /proc/self/smaps header line ("start-end perms offset dev inode path").
  bool parseHeader(const std::string& line, Mapping& out) {
    const std::size_t dash = line.find('-');
    if (dash == std::string::npos || dash < 2) {
      return false;
    }
    const std::size_t space = line.find(' ', dash);
    if (space == std::string::npos || space + 5 > line.size()) {
      return false;
    }
    std::uintptr_t start = 0;
    std::uintptr_t end = 0;
    if (std::sscanf(line.substr(0, dash).c_str(), "%lx", &start) != 1
        || std::sscanf(line.substr(dash + 1, space - dash - 1).c_str(), "%lx", &end) != 1) {
      return false;
    }
    const std::string_view perms(line.data() + space + 1, 4);
    if (perms.size() != 4) {
      return false;
    }

    // Everything after the fifth field on the header line is the path.
    std::string_view rest(line);
    std::size_t pathStart = space + 1;
    for (int field = 0; field < 4; ++field) {
      const std::size_t next = rest.find(' ', pathStart);
      if (next == std::string_view::npos) {
        pathStart = std::string_view::npos;
        break;
      }
      pathStart = rest.find_first_not_of(' ', next);
    }
    const std::string_view path =
        pathStart == std::string_view::npos ? std::string_view{} : rest.substr(std::min(pathStart, rest.size()));

    const bool fileBacked = !path.empty() && path.front() == '/' && !isSkippedPath(path);
    out = Mapping{};
    out.start = start;
    out.end = end;
    out.executable = perms.substr(0, 4) == "r-xp";
    // Code never holds private data; a read-only mapping is only safe to touch
    // when it is a plain font file (fontconfig caches and .data.rel.ro are not).
    out.candidate = fileBacked && (out.executable || (perms.substr(0, 4) == "r--p" && isFontFile(path)));
    return true;
  }

  std::uint64_t parseKiB(const std::string& line) {
    const std::size_t colon = line.find(':');
    if (colon == std::string::npos) {
      return 0;
    }
    return std::strtoull(line.c_str() + colon + 1, nullptr, 10);
  }

  // Release the clean file pages of one mapping. Pages that are not present or
  // not file-backed (copy-on-write) stay.
  std::uint64_t trimMapping(int pagemap, const Mapping& mapping) {
    const std::size_t page = pageSize();
    if ((mapping.end - mapping.start) / page > (std::size_t{1} << 20)) {
      return 0; // >4 GiB mapping: not something a shell should hold
    }
    std::uint64_t released = 0;
    std::uint64_t entries[512] = {};
    std::uintptr_t at = mapping.start;
    while (at < mapping.end) {
      const std::size_t count = std::min<std::size_t>(std::size(entries), (mapping.end - at) / page);
      if (count == 0) {
        break;
      }
      const off_t offset = static_cast<off_t>((at / page) * sizeof(std::uint64_t));
      const ssize_t got = ::pread(pagemap, entries, count * sizeof(std::uint64_t), offset);
      if (got != static_cast<ssize_t>(count * sizeof(std::uint64_t))) {
        return released;
      }
      std::size_t run = 0;
      for (std::size_t i = 0; i < count; ++i) {
        const bool cleanFilePage = (entries[i] & kPresentBit) != 0 && (entries[i] & kFileBackedBit) != 0;
        if (cleanFilePage) {
          ++run;
          if (i + 1 < count) {
            continue;
          }
        }
        const std::size_t last = cleanFilePage ? i + 1 : i;
        if (run > 0) {
          const std::uintptr_t from = at + (last - run) * page;
          if (::madvise(reinterpret_cast<void*>(from), run * page, MADV_DONTNEED) == 0) {
            released += static_cast<std::uint64_t>(run) * page / 1024;
          }
        }
        run = 0;
      }
      at += count * page;
    }
    return released;
  }

} // namespace

namespace memory_trim {

  void purgeAllocator() {
#ifdef NOCTALIA_USE_JEMALLOC
    // jemalloc exports no malloc_trim; purge unused pages in every arena.
    if (mallctl(MEMORY_TRIM_PURGE_NAME, nullptr, nullptr, nullptr, 0) != 0) {
      kLog.debug("jemalloc arena purge failed: {}", std::strerror(errno));
    }
#else
    malloc_trim(0);
#endif
  }

  Result trimFilePages() {
    Result result;
    std::ifstream smaps("/proc/self/smaps");
    if (!smaps) {
      return result;
    }

    const int pagemap = ::open("/proc/self/pagemap", O_RDONLY | O_CLOEXEC);
    std::string line;
    Mapping mapping;
    bool inMapping = false;

    const auto flush = [&] {
      if (!inMapping) {
        return;
      }
      inMapping = false;
      // Any anonymous or swapped page means the mapping holds private data that
      // madvise would reset to the file contents; leave the whole mapping alone.
      if (!mapping.candidate || mapping.anonymousKiB != 0 || mapping.swapKiB != 0 || mapping.rssKiB == 0) {
        return;
      }
      if (pagemap < 0) {
        // Without pagemap the per-page distinction is unavailable. Executable
        // pages are still safe to drop; read-only data is not.
        if (mapping.executable
            && ::madvise(reinterpret_cast<void*>(mapping.start), mapping.end - mapping.start, MADV_DONTNEED) == 0) {
          ++result.mappings;
          result.releasedKiB += mapping.rssKiB;
        }
        return;
      }
      const std::uint64_t released = trimMapping(pagemap, mapping);
      if (released > 0) {
        ++result.mappings;
        result.releasedKiB += released;
      }
    };

    while (std::getline(smaps, line)) {
      if (isHeaderLine(line)) {
        flush();
        inMapping = parseHeader(line, mapping);
        continue;
      }
      if (!inMapping) {
        continue;
      }
      if (line.starts_with("Rss:")) {
        mapping.rssKiB = parseKiB(line);
      } else if (line.starts_with("Anonymous:")) {
        mapping.anonymousKiB = parseKiB(line);
      } else if (line.starts_with("Swap:")) {
        mapping.swapKiB = parseKiB(line);
      } else if (line.starts_with("VmFlags:")) {
        flush();
      }
    }
    flush();
    if (pagemap >= 0) {
      ::close(pagemap);
    }
    return result;
  }

  int nextWakeMs(std::chrono::steady_clock::time_point lastRun) {
    const auto due = lastRun + kMinInterval;
    const auto now = std::chrono::steady_clock::now();
    if (now >= due) {
      return 0;
    }
    const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(due - now).count();
    return static_cast<int>(std::min<std::int64_t>(remaining, std::numeric_limits<int>::max()));
  }

  void maybeRun(std::chrono::steady_clock::time_point& lastRun) {
    const auto now = std::chrono::steady_clock::now();
    if (now - lastRun < kMinInterval) {
      return;
    }
    lastRun = now;
    purgeAllocator();
    const Result released = trimFilePages();
    if (released.releasedKiB > 0) {
      kLog.debug("reclaim: {} mappings, {} KiB returned", released.mappings, released.releasedKiB);
    }
  }

} // namespace memory_trim
