#include "render/backend/zui_texture_manager.h"

#include "core/log.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <format>
#include <utility>
#ifdef AILUNIA_HAVE_LZ4
#include <lz4.h>
#endif

namespace {

  constexpr Logger kLog("zui-tex");

  std::uint8_t toByte(float value) {
    const float scaled = std::clamp(value, 0.0F, 1.0F) * 255.0F;
    return static_cast<std::uint8_t>(std::lround(scaled));
  }

  void premultiplyInPlace(std::vector<std::uint8_t>& rgba) {
    for (std::size_t i = 0; i + 3 < rgba.size(); i += 4) {
      const auto alpha = static_cast<std::uint32_t>(rgba[i + 3]);
      rgba[i] = static_cast<std::uint8_t>((static_cast<std::uint32_t>(rgba[i]) * alpha + 127U) / 255U);
      rgba[i + 1] = static_cast<std::uint8_t>((static_cast<std::uint32_t>(rgba[i + 1]) * alpha + 127U) / 255U);
      rgba[i + 2] = static_cast<std::uint8_t>((static_cast<std::uint32_t>(rgba[i + 2]) * alpha + 127U) / 255U);
    }
  }

} // namespace

ZuiTextureManager::ZuiTextureManager() = default;

std::vector<std::uint8_t> ZuiTextureManager::packOpaque(std::span<const std::uint8_t> rgba) {
#ifdef AILUNIA_HAVE_LZ4
  // The decoder still has the original pixels. Use them as-is if packing
  // would save less than half the space, or for small icons.
  if (rgba.size() >= (1U << 20) && rgba.size() <= LZ4_MAX_INPUT_SIZE) {
    std::vector<std::uint8_t> packed(rgba.size() / 2);
    const int used = LZ4_compress_default(reinterpret_cast<const char*>(rgba.data()),
        reinterpret_cast<char*>(packed.data()), static_cast<int>(rgba.size()), static_cast<int>(packed.size()));
    if (used > 0) {
      packed.resize(used);
      return packed;
    }
  }
#else
  (void)rgba;
#endif
  return {};
}

const std::uint8_t* ZuiPicture::rgba(std::vector<std::uint8_t>& scratch) const {
  if (!packedBytes) return pixels;
#ifdef AILUNIA_HAVE_LZ4
  const auto bytes = static_cast<std::uint64_t>(width) * height * 4U;
  if (!pixels || width <= 0 || height <= 0 || bytes > LZ4_MAX_INPUT_SIZE || packedBytes > LZ4_MAX_INPUT_SIZE) {
    return nullptr;
  }
  scratch.resize(bytes);
  const auto size = static_cast<int>(bytes);
  if (LZ4_decompress_safe(reinterpret_cast<const char*>(pixels), reinterpret_cast<char*>(scratch.data()),
                          static_cast<int>(packedBytes), size) == size) {
    return scratch.data();
  }
#else
  (void)scratch;
#endif
  return nullptr;
}

TextureHandle ZuiTextureManager::loadPackedOpaque(std::span<const std::uint8_t> packed, int width, int height) {
  const std::scoped_lock lock(m_mutex);
  if (packed.empty() || width <= 0 || height <= 0) return {};
  Record record;
  record.width = width;
  record.height = height;
  record.data.assign(packed.begin(), packed.end());
  record.packed = true;
  return addRecord(std::move(record));
}

bool ZuiTextureManager::expand(Record& record) {
  if (!record.packed) return true;
  ZuiPicture picture{.key = {}, .pixels = record.data.data(), .width = record.width, .height = record.height,
                     .packedBytes = record.data.size()};
  std::vector<std::uint8_t> rgba;
  if (!picture.rgba(rgba)) return false;
  record.data = std::move(rgba);
  record.packed = false;
  return true;
}

ZuiTextureManager::~ZuiTextureManager() { cleanup(); }

TextureHandle ZuiTextureManager::addRecord(Record record) {
  std::uint32_t index = 0;
  if (!m_free.empty()) {
    index = m_free.back();
    m_free.pop_back();
    m_records[index] = std::move(record);
  } else {
    index = static_cast<std::uint32_t>(m_records.size());
    m_records.push_back(std::move(record));
  }

  Record& stored = m_records[index];
  rebuildBaseKey(stored);

  return TextureHandle{
      .id = TextureId{index + 1},
      .width = stored.width,
      .height = stored.height,
      .sourceWidth = stored.width,
      .sourceHeight = stored.height,
      .generation = m_generation,
  };
}

void ZuiTextureManager::rebuildBaseKey(Record& record) {
  // All texture managers on the same Wayland display share a zui atlas.
  static std::atomic<std::uint64_t> nextRevision{1};
  record.baseKey = std::format("t{:x}", nextRevision.fetch_add(1, std::memory_order_relaxed));
  record.tinted.clear();
}

ZuiTextureManager::Record* ZuiTextureManager::recordFor(TextureId id) {
  if (!id.valid()) {
    return nullptr;
  }
  const auto index = static_cast<std::size_t>(id.value() - 1U);
  if (index >= m_records.size()) {
    return nullptr;
  }
  Record& record = m_records[index];
  if (record.width <= 0 || record.height <= 0 || record.data.empty()) {
    return nullptr;
  }
  return &record;
}

const ZuiTextureManager::Record* ZuiTextureManager::recordFor(TextureId id) const {
  return const_cast<ZuiTextureManager*>(this)->recordFor(id);
}

TextureHandle ZuiTextureManager::loadFromRgba(const std::uint8_t* data, int width, int height, bool mipmap) {
  const std::scoped_lock lock(m_mutex);
  (void)mipmap;
  if (data == nullptr || width <= 0 || height <= 0) {
    return {};
  }

  Record record;
  record.width = width;
  record.height = height;
  record.format = TextureDataFormat::Rgba;
  const auto pixels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
  record.data.assign(data, data + pixels * 4U);
  premultiplyInPlace(record.data);
  return addRecord(std::move(record));
}

TextureHandle ZuiTextureManager::loadFromRaw(
    const std::uint8_t* data, std::size_t size, int width, int height, int stride, PixmapFormat format,
    bool mipmap
) {
  const std::scoped_lock lock(m_mutex);
  (void)mipmap;
  if (data == nullptr || size == 0 || width <= 0 || height <= 0) {
    return {};
  }

  const std::size_t channels = (format == PixmapFormat::RGB || format == PixmapFormat::BGR) ? 3U : 4U;
  const auto widthSize = static_cast<std::size_t>(width);
  const auto heightSize = static_cast<std::size_t>(height);
  const std::size_t minStride = widthSize * channels;
  const std::size_t actualStride = stride > 0 ? static_cast<std::size_t>(stride) : minStride;
  if (actualStride < minStride) {
    kLog.warn("zui texture: raw pixmap stride too small: width={} channels={} stride={}", width, channels, stride);
    return {};
  }
  const std::size_t required = (heightSize - 1U) * actualStride + minStride;
  if (size < required) {
    kLog.warn("zui texture: raw pixmap buffer too small: width={} height={} stride={}", width, height, stride);
    return {};
  }

  Record record;
  record.width = width;
  record.height = height;
  record.format = TextureDataFormat::Rgba;
  record.data.resize(widthSize * heightSize * 4U);

  for (int y = 0; y < height; ++y) {
    const std::uint8_t* row = data + static_cast<std::size_t>(y) * actualStride;
    std::uint8_t* out = record.data.data() + static_cast<std::size_t>(y) * widthSize * 4U;
    for (int x = 0; x < width; ++x) {
      const std::uint8_t* src = row + static_cast<std::size_t>(x) * channels;
      std::uint8_t* dst = out + static_cast<std::size_t>(x) * 4U;
      switch (format) {
      case PixmapFormat::RGBA:
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = src[3];
        break;
      case PixmapFormat::BGRA:
        dst[0] = src[2];
        dst[1] = src[1];
        dst[2] = src[0];
        dst[3] = src[3];
        break;
      case PixmapFormat::ARGB:
        dst[0] = src[1];
        dst[1] = src[2];
        dst[2] = src[3];
        dst[3] = src[0];
        break;
      case PixmapFormat::RGB:
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = 255;
        break;
      case PixmapFormat::BGR:
        dst[0] = src[2];
        dst[1] = src[1];
        dst[2] = src[0];
        dst[3] = 255;
        break;
      }
    }
  }

  premultiplyInPlace(record.data);
  return addRecord(std::move(record));
}

TextureHandle ZuiTextureManager::loadFromPixels(
    const std::uint8_t* data, int width, int height, TextureDataFormat format, TextureFilter filter, bool mipmap
) {
  const std::scoped_lock lock(m_mutex);
  (void)filter;
  (void)mipmap;
  if (data == nullptr || width <= 0 || height <= 0) {
    return {};
  }

  const auto pixels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
  Record record;
  record.width = width;
  record.height = height;
  record.format = format;

  switch (format) {
  case TextureDataFormat::Rgba:
    // Cairo text and the text/glyph renderers hand us premultiplied RGBA.
    record.data.assign(data, data + pixels * 4U);
    break;
  case TextureDataFormat::Alpha:
    record.data.assign(data, data + pixels);
    break;
  case TextureDataFormat::LuminanceAlpha:
    record.format = TextureDataFormat::Rgba;
    record.data.resize(pixels * 4U);
    for (std::size_t i = 0; i < pixels; ++i) {
      const std::uint8_t luminance = data[i * 2U];
      const std::uint8_t alpha = data[i * 2U + 1U];
      record.data[i * 4U] = luminance;
      record.data[i * 4U + 1U] = luminance;
      record.data[i * 4U + 2U] = luminance;
      record.data[i * 4U + 3U] = alpha;
    }
    premultiplyInPlace(record.data);
    break;
  }

  return addRecord(std::move(record));
}

TextureHandle ZuiTextureManager::createEmpty(int width, int height, TextureDataFormat format, TextureFilter filter) {
  const std::scoped_lock lock(m_mutex);
  (void)filter;
  if (width <= 0 || height <= 0) {
    return {};
  }

  Record record;
  record.width = width;
  record.height = height;
  record.format = format;
  const auto pixels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
  record.data.assign(pixels * (format == TextureDataFormat::Alpha ? 1U : 4U), 0U);
  return addRecord(std::move(record));
}

bool ZuiTextureManager::replace(
    TextureHandle& handle, const std::uint8_t* data, int width, int height, TextureDataFormat format,
    TextureFilter filter, bool mipmap
) {
  const std::scoped_lock lock(m_mutex);
  TextureHandle next = loadFromPixels(data, width, height, format, filter, mipmap);
  if (!next.valid()) {
    return false;
  }
  unload(handle);
  handle = next;
  return true;
}

bool ZuiTextureManager::updateSubImage(
    TextureHandle& handle, const std::uint8_t* data, int x, int y, int width, int height, TextureDataFormat format
) {
  const std::scoped_lock lock(m_mutex);
  if (!handle.valid() || handle.generation != m_generation || data == nullptr || x < 0 || y < 0 || width <= 0
      || height <= 0 || x + width > handle.width || y + height > handle.height) {
    return false;
  }

  Record* record = recordFor(handle.id);
  if (record == nullptr) {
    return false;
  }

  const bool alphaOnly = record->format == TextureDataFormat::Alpha;
  const int channels = alphaOnly ? 1 : 4;
  if (format == TextureDataFormat::Alpha && !alphaOnly) {
    return false;
  }
  if (format != TextureDataFormat::Alpha && format != record->format) {
    return false;
  }
  if (!expand(*record)) return false;

  for (int row = 0; row < height; ++row) {
    std::uint8_t* dst = record->data.data()
        + ((static_cast<std::size_t>(y + row) * static_cast<std::size_t>(record->width)
            + static_cast<std::size_t>(x))
           * static_cast<std::size_t>(channels));
    const std::uint8_t* src = data + static_cast<std::size_t>(row) * static_cast<std::size_t>(width) * channels;
    std::memcpy(dst, src, static_cast<std::size_t>(width) * channels);
  }

  rebuildBaseKey(*record);
  return true;
}

void ZuiTextureManager::unload(TextureHandle& handle) {
  const std::scoped_lock lock(m_mutex);
  if (handle.id.valid() && handle.generation == m_generation) {
    const auto index = static_cast<std::size_t>(handle.id.value() - 1U);
    if (index < m_records.size()) {
      m_records[index] = Record{};
      m_free.push_back(static_cast<std::uint32_t>(index));
    }
  }
  handle = {};
}

void ZuiTextureManager::cleanup() {
  const std::scoped_lock lock(m_mutex);
  m_records.clear();
  m_free.clear();
}

void ZuiTextureManager::abandonGpuResources() noexcept {
  const std::scoped_lock lock(m_mutex);
  ++m_generation;
  m_records.clear();
  m_free.clear();
}

std::uint32_t ZuiTextureManager::packTint(const Color& tint) const {
  const std::uint32_t r = toByte(tint.r);
  const std::uint32_t g = toByte(tint.g);
  const std::uint32_t b = toByte(tint.b);
  const std::uint32_t a = toByte(tint.a);
  return (r << 24U) | (g << 16U) | (b << 8U) | a;
}

std::vector<std::uint8_t> ZuiTextureManager::buildTinted(const Record& record, const Color& tint) const {
  const auto pixels = static_cast<std::size_t>(record.width) * static_cast<std::size_t>(record.height);
  std::vector<std::uint8_t> out(pixels * 4U);

  if (record.format == TextureDataFormat::Alpha) {
    for (std::size_t i = 0; i < pixels; ++i) {
      const float coverage = static_cast<float>(record.data[i]) / 255.0F * tint.a;
      out[i * 4U] = toByte(tint.r * coverage);
      out[i * 4U + 1U] = toByte(tint.g * coverage);
      out[i * 4U + 2U] = toByte(tint.b * coverage);
      out[i * 4U + 3U] = toByte(coverage);
    }
    return out;
  }

  for (std::size_t i = 0; i < pixels; ++i) {
    out[i * 4U] = toByte(static_cast<float>(record.data[i * 4U]) / 255.0F * tint.r * tint.a);
    out[i * 4U + 1U] = toByte(static_cast<float>(record.data[i * 4U + 1U]) / 255.0F * tint.g * tint.a);
    out[i * 4U + 2U] = toByte(static_cast<float>(record.data[i * 4U + 2U]) / 255.0F * tint.b * tint.a);
    out[i * 4U + 3U] = toByte(static_cast<float>(record.data[i * 4U + 3U]) / 255.0F * tint.a);
  }
  return out;
}

std::optional<ZuiPicture> ZuiTextureManager::picture(TextureId id, const Color& tint) {
  const std::scoped_lock lock(m_mutex);
  Record* record = recordFor(id);
  if (record == nullptr) {
    return std::nullopt;
  }

  const std::uint32_t tintKey = packTint(tint);
  if (record->format == TextureDataFormat::Rgba && tintKey == 0xFFFFFFFFU) {
    return ZuiPicture{
        .key = record->baseKey,
        .pixels = record->data.data(),
        .width = record->width,
        .height = record->height,
        .packedBytes = record->packed ? record->data.size() : 0,
    };
  }

  auto it = record->tinted.find(tintKey);
  if (it == record->tinted.end()) {
    if (!expand(*record)) return std::nullopt;
    it = record->tinted.emplace(tintKey, buildTinted(*record, tint)).first;
  }

  return ZuiPicture{
      .key = std::format("{}.{:08x}", record->baseKey, tintKey),
      .pixels = it->second.data(),
      .width = record->width,
      .height = record->height,
  };
}
