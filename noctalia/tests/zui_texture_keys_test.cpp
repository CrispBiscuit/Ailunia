#include "render/backend/zui_texture_manager.h"
#include "tests/test_check.h"

#include <algorithm>
#include <string_view>

int main(int argc, char** argv) {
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
  TEST_CHECK(picture && picture->packedBytes == packed.size());
  for (int replay = 0; replay < 2; ++replay) {
    std::vector<std::uint8_t> restored;
    const auto* rgbaBytes = picture->rgba(restored);
    TEST_CHECK(rgbaBytes == restored.data() && restored == source);
  }
  auto separate = shell.loadPackedOpaque(packed, side, side);
  const auto tinted = shell.picture(separate.id, rgba(1, 0, 0, 1));
  TEST_CHECK(tinted && tinted->pixels[4] == source[4] && tinted->pixels[5] == 0 && tinted->pixels[7] == 255);
  TEST_CHECK(shell.updateSubImage(loaded, red, 1, 1, 1, 1, TextureDataFormat::Rgba));
  std::copy_n(red, 4, source.begin() + (side + 1) * 4);
  const auto modified = shell.picture(loaded.id, white);
  TEST_CHECK(modified && modified->key != picture->key && !modified->packedBytes);
  TEST_CHECK(std::equal(source.begin(), source.end(), modified->pixels));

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
