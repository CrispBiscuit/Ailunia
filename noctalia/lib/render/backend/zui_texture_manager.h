#pragma once

#include "render/core/color.h"
#include "render/core/texture_manager.h"

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <mutex>

// A CPU-side picture ready to be uploaded to zui. `pixels` is premultiplied
// RGBA8 and only valid for the duration of the current draw call.
struct ZuiPicture {
  std::string key;
  const std::uint8_t* pixels = nullptr;
  int width = 0;
  int height = 0;
};

// Texture manager for the zui backend. It never talks to OpenGL: pixels stay
// on the CPU until a draw call uploads them through the C ABI. That is enough
// for the M1 path (text is still rasterized by Cairo, then submitted as a
// picture) and removes the GLES texture dependency from the renderer.
class ZuiTextureManager final : public TextureManager {
public:
  ZuiTextureManager();
  ~ZuiTextureManager() override;

  ZuiTextureManager(const ZuiTextureManager&) = delete;
  ZuiTextureManager& operator=(const ZuiTextureManager&) = delete;

  [[nodiscard]] TextureHandle
  loadFromRgba(const std::uint8_t* data, int width, int height, bool mipmap = false) override;
  [[nodiscard]] TextureHandle loadFromRaw(
      const std::uint8_t* data, std::size_t size, int width, int height, int stride, PixmapFormat format,
      bool mipmap = false
  ) override;
  [[nodiscard]] TextureHandle loadFromPixels(
      const std::uint8_t* data, int width, int height, TextureDataFormat format,
      TextureFilter filter = TextureFilter::Linear, bool mipmap = false
  ) override;
  [[nodiscard]] TextureHandle
  createEmpty(int width, int height, TextureDataFormat format, TextureFilter filter = TextureFilter::Linear) override;
  bool replace(
      TextureHandle& handle, const std::uint8_t* data, int width, int height, TextureDataFormat format,
      TextureFilter filter = TextureFilter::Linear, bool mipmap = false
  ) override;
  bool updateSubImage(
      TextureHandle& handle, const std::uint8_t* data, int x, int y, int width, int height, TextureDataFormat format
  ) override;
  void unload(TextureHandle& handle) override;
  void cleanup() override;
  void abandonGpuResources() noexcept override;
  void probeExtensions() override {}

  // Returns a picture for `id`, optionally multiplied by `tint` (straight
  // RGBA). Tinted variants are cached per texture revision.
  [[nodiscard]] std::optional<ZuiPicture> picture(TextureId id, const Color& tint);

private:
  struct Record {
    int width = 0;
    int height = 0;
    TextureDataFormat format = TextureDataFormat::Rgba;
    std::uint64_t revision = 0;
    std::vector<std::uint8_t> data;
    std::string baseKey;
    std::unordered_map<std::uint32_t, std::vector<std::uint8_t>> tinted;
  };

  [[nodiscard]] TextureHandle addRecord(Record record);
  [[nodiscard]] Record* recordFor(TextureId id);
  [[nodiscard]] const Record* recordFor(TextureId id) const;
  [[nodiscard]] std::uint32_t packTint(const Color& tint) const;
  [[nodiscard]] std::vector<std::uint8_t> buildTinted(const Record& record, const Color& tint) const;
  void rebuildBaseKey(Record& record, std::uint32_t index);

  std::vector<Record> m_records;
  std::vector<std::uint32_t> m_free;
  std::uint64_t m_generation = 1;
  std::uint64_t m_revision = 0;
  mutable std::recursive_mutex m_mutex;
};
