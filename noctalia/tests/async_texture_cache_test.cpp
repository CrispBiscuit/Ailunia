#include "render/backend/zui_texture_manager.h"
#include "render/core/async_texture_cache.h"
#include "render/core/image_decoder.h"
#include "tests/test_check.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <poll.h>
#include <string>
#include <utility>
#include <vector>

namespace {
  class Decoder final : public ImageDecoder {
  public:
    std::expected<DecodedRasterImage, std::string> decode(const std::uint8_t*, std::size_t, std::size_t) override {
      return std::unexpected("not a file");
    }

    std::expected<LoadedImageFile, std::string> loadFile(const std::string& path, int side, bool) override {
      if (path == "missing") return std::unexpected("no pixels");

      // Simulate a thumbnail. Only the decoded pixels count against the cache.
      std::vector<std::uint8_t> pixels(static_cast<std::size_t>(side) * side * 4, 255);
      pixels[0] = static_cast<std::uint8_t>(path.front());
      return LoadedImageFile{std::move(pixels), side, side, 1024, 1024};
    }
  };

  TextureHandle load(AsyncTextureCache& cache, const ImageDecodeRequest& request) {
    if (auto ready = cache.acquire(request); ready.valid()) return ready;

    std::vector<pollfd> fds;
    const auto start = cache.addPollFds(fds);
    TEST_CHECK(fds.size() == 1);
    TEST_CHECK(::poll(fds.data(), fds.size(), 5000) > 0);
    cache.dispatch(fds, start);
    TEST_CHECK(cache.failed(request) || cache.peek(request).valid());
    return cache.peek(request);
  }
} // namespace

int main() {
  using Clock = std::chrono::steady_clock;
  setImageDecoder(std::make_unique<Decoder>());
  ZuiTextureManager textures;
  AsyncTextureCache cache;
  cache.setTextureManager(&textures);
  const ImageDecodeRequest live{.path = "live", .targetSize = 4};
  const ImageDecodeRequest first{.path = "first", .targetSize = 2};
  const ImageDecodeRequest second{.path = "second", .targetSize = 2};
  const ImageDecodeRequest large{.path = "large", .targetSize = 8};
  const ImageDecodeRequest failed{.path = "missing", .targetSize = 2};

  const auto kept = load(cache, live);
  TEST_CHECK(kept.valid() && cache.acquire(live).id == kept.id);
  cache.release(live);
  const auto a = load(cache, first);
  const auto recorded = textures.picture(a.id, rgba(1, 1, 1, 1));
  TEST_CHECK(recorded && recorded->source->data[0] == 'f');
  cache.release(first);
  const auto b = load(cache, second);
  cache.release(second);
  TEST_CHECK(!load(cache, failed).valid());
  cache.release(failed);

  // A quick rebind is a cache hit. Releasing it again moves it to the front.
  cache.trimColdPixels(0, Clock::time_point::min());
  TEST_CHECK(cache.acquire(first).id == a.id);
  cache.release(first);
  const auto newest = load(cache, large);
  cache.release(large);
  cache.trimColdPixels(16, Clock::now());
  TEST_CHECK(cache.peek(live).id == kept.id);
  TEST_CHECK(cache.peek(first).id == a.id);
  TEST_CHECK(!cache.peek(second).valid() && !cache.peek(large).valid());
  TEST_CHECK(!textures.picture(b.id, rgba(1, 1, 1, 1)));
  TEST_CHECK(!textures.picture(newest.id, rgba(1, 1, 1, 1)));
  TEST_CHECK(cache.failed(failed));

  // A recorded layer owns its pixels independently of the cache entry.
  cache.trimColdPixels(0, Clock::now());
  TEST_CHECK(!cache.peek(first).valid() && recorded->source->data[0] == 'f');
  TEST_CHECK(cache.peek(live).id == kept.id);
  const auto rebound = load(cache, first);
  const auto picture = textures.picture(rebound.id, rgba(1, 1, 1, 1));
  TEST_CHECK(picture && picture->source->data == recorded->source->data);
  cache.release(live);
  cache.release(first);
  cache.trimUnused();
  TEST_CHECK(!cache.peek(live).valid() && !cache.failed(failed));

  // Detached caches can still receive an idle sweep and a decode completion.
  cache.setTextureManager(nullptr);
  cache.trimColdPixels(0, Clock::now());
  std::vector<TextureHandle> notifications;
  const auto subscription =
      cache.subscribeReady(first, [&](TextureHandle handle) { notifications.push_back(handle); });
  TEST_CHECK(!load(cache, first).valid());
  TEST_CHECK(cache.failed(first) && notifications.size() == 1 && !notifications.front().valid());
  cache.release(first);
  cache.trimUnused();

  // A fresh request can upload after rebinding. Leave the cache detached at exit.
  cache.setTextureManager(&textures);
  const auto restored = load(cache, first);
  TEST_CHECK(restored.valid() && !cache.failed(first));
  TEST_CHECK(notifications.size() == 2 && notifications.back().id == restored.id);
  cache.release(first);
  cache.trimColdPixels(0, Clock::now());
  TEST_CHECK(!cache.peek(first).valid() && notifications.size() == 2);
  cache.setTextureManager(nullptr);
  return 0;
}
