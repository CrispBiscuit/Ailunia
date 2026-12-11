#include "render/backend/zui_texture_manager.h"
#include "tests/test_check.h"

int main() {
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
}
