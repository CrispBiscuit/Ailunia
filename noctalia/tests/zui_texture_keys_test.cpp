#include "render/backend/zui_texture_manager.h"
#include "tests/test_check.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace {
  void checkTint() {
    ZuiTextureManager manager;
    const std::uint8_t red[]{255, 0, 0, 128};
    auto image = manager.loadFromRgba(red, 1, 1);
    const auto white = rgba(1, 1, 1, 1);
    const auto green = rgba(0, 1, 0, 1);
    const auto plain = manager.picture(image.id, white);
    const auto alpha = manager.picture(image.id, green, ZuiTint::AlphaMask);
    const auto luminance = manager.picture(image.id, green, ZuiTint::LuminanceMask);
    const auto grey = manager.picture(image.id, white, ZuiTint::Multiply, 0);
    TEST_CHECK(plain && alpha && luminance && grey);
    TEST_CHECK(plain->source == alpha->source && plain->source == grey->source);
    TEST_CHECK(plain->key != grey->key && alpha->key != luminance->key);
    std::vector<std::uint8_t> scratch;
    auto check = [&](const ZuiPicture& picture, std::array<std::uint8_t, 4> expected) {
      const auto* bytes = picture.rgbaPixels(scratch);
      TEST_CHECK(bytes && std::equal(expected.begin(), expected.end(), bytes));
    };
    check(*alpha, {0, 128, 0, 128});
    check(*luminance, {0, 38, 0, 38});
    check(*grey, {27, 27, 27, 128});
    const std::uint8_t mask[]{128};
    auto glyph = manager.loadFromPixels(mask, 1, 1, TextureDataFormat::Alpha);
    check(*manager.picture(glyph.id, rgba(0, 1, 1, 0.5F)), {0, 64, 64, 64});

    // Changing and unloading the slot must not change a recorded layer's source.
    const std::uint8_t blue[]{0, 0, 255, 255};
    TEST_CHECK(manager.updateSubImage(image, blue, 0, 0, 1, 1, TextureDataFormat::Rgba));
    check(*manager.picture(image.id, white), {0, 0, 255, 255});
    manager.unload(image);
    check(*plain, {128, 0, 0, 128});
  }
}

int main(int argc, char** argv) {
  checkTint();
  ZuiTextureManager shell;
  ZuiTextureManager wallpaper;
  const std::uint8_t red[]{255, 0, 0, 255};
  const std::uint8_t blue[]{0, 0, 255, 255};
  const Color white = rgba(1, 1, 1, 1);
  auto original = shell.loadFromRgba(red, 1, 1);
  auto other = wallpaper.loadFromRgba(blue, 1, 1);
  const auto key = shell.picture(original.id, white)->key;
  TEST_CHECK(original.id == other.id);
  TEST_CHECK(key != wallpaper.picture(other.id, white)->key);
  TEST_CHECK(key == shell.picture(original.id, white)->key);

  TEST_CHECK(shell.updateSubImage(original, blue, 0, 0, 1, 1, TextureDataFormat::Rgba));
  const auto updated = shell.picture(original.id, white)->key;
  TEST_CHECK(updated != key);
  const auto slot = original.id;
  shell.unload(original);
  auto replacement = shell.loadFromRgba(red, 1, 1);
  TEST_CHECK(replacement.id == slot);
  TEST_CHECK(shell.picture(replacement.id, white)->key != updated);

  constexpr int side = 512;
  TEST_CHECK(ZuiTextureManager::packOpaque(red).empty());
  std::vector<std::uint8_t> source(side * side * 4, 255);
  for (std::size_t i = 0; i < source.size(); i += 4) {
    source[i] = static_cast<std::uint8_t>((i / 4) % 251);
    source[i + 1] = 73;
  }
  auto packed = ZuiTextureManager::packOpaque(source);
  if (packed.empty()) {
    TEST_CHECK(argc == 1 || std::string_view(argv[1]) != "--require-packed");
    return 0;
  }
  auto loaded = shell.loadPackedOpaque(packed, side, side);
  const auto picture = shell.picture(loaded.id, white);
  TEST_CHECK(picture && picture->source->packed && picture->source->data.size() == packed.size());
  for (int replay = 0; replay < 2; ++replay) {
    std::vector<std::uint8_t> restored;
    const auto* rgbaBytes = picture->rgbaPixels(restored);
    TEST_CHECK(rgbaBytes == restored.data() && restored == source);
  }
  const auto tinted = shell.picture(loaded.id, rgba(1, 0, 0, 1));
  TEST_CHECK(tinted && tinted->source == picture->source);
  std::vector<std::uint8_t> scratch;
  const auto* pixels = tinted->rgbaPixels(scratch);
  TEST_CHECK(pixels && pixels[4] == source[4] && pixels[5] == 0 && pixels[7] == 255);
  TEST_CHECK(picture->source->packed && picture->source->data == packed);
  TEST_CHECK(picture->rgbaPixels(scratch) == scratch.data() && scratch == source);
  TEST_CHECK(shell.updateSubImage(loaded, red, 1, 1, 1, 1, TextureDataFormat::Rgba));
  std::copy_n(red, 4, source.begin() + (side + 1) * 4);
  const auto modified = shell.picture(loaded.id, white);
  TEST_CHECK(modified && modified->key != picture->key && !modified->source->packed);
  TEST_CHECK(source == modified->source->data && picture->source->data == packed);

  // A high-entropy opaque image stays on the ordinary upload path.
  std::uint32_t random = 0x12345678;
  for (std::size_t i = 0; i < source.size(); i += 4) {
    for (std::size_t channel = 0; channel < 3; ++channel) {
      random = random * 1664525U + 1013904223U;
      source[i + channel] = static_cast<std::uint8_t>(random >> 24U);
    }
  }
  TEST_CHECK(ZuiTextureManager::packOpaque(source).empty());
}
