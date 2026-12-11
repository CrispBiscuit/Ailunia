#pragma once

#include "render/core/color.h"
#include "render/core/texture_manager.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include <mutex>

// CPU backing for one draw. A packed picture needs expansion only on an atlas miss.
struct ZuiPicture {
  std::string key;
  const std::uint8_t* pixels = nullptr;
  int width = 0;
  int height = 0;
  std::size_t packedBytes = 0;
  [[nodiscard]] const std::uint8_t* rgba(std::vector<std::uint8_t>& scratch) const;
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
  // Only the file decoder's worker packs large, fully opaque RGBA images.
  static std::vector<std::uint8_t> packOpaque(std::span<const std::uint8_t> rgba);
  [[nodiscard]] TextureHandle loadPackedOpaque(std::span<const std::uint8_t> packed, int width, int height);

private:
  struct Record {
    int width = 0;
    int height = 0;
    TextureDataFormat format = TextureDataFormat::Rgba;
    std::vector<std::uint8_t> data;
    bool packed = false;
    std::string baseKey;
    std::unordered_map<std::uint32_t, std::vector<std::uint8_t>> tinted;
  };

  [[nodiscard]] TextureHandle addRecord(Record record);
  [[nodiscard]] Record* recordFor(TextureId id);
  [[nodiscard]] const Record* recordFor(TextureId id) const;
  [[nodiscard]] std::uint32_t packTint(const Color& tint) const;
  [[nodiscard]] std::vector<std::uint8_t> buildTinted(const Record& record, const Color& tint) const;
  static void rebuildBaseKey(Record& record);
  static bool expand(Record& record);

  std::vector<Record> m_records;
  std::vector<std::uint32_t> m_free;
  std::uint64_t m_generation = 1;
  mutable std::recursive_mutex m_mutex;
};
