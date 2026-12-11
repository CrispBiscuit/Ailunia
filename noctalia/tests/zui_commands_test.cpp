#include "render/backend/zui_render_backend.h"
#include "render/render_target.h"
#include "tests/test_check.h"

#include <algorithm>
#include <vector>
#include <wayland-client-core.h>

namespace {
  std::vector<ailunia_zui_command> commands;
  std::vector<ailunia_zui_quad> submittedQuads;
  uint32_t allocatedPages = 0;
  bool present = true;
  bool pendingViewport = false;
  unsigned callbackCommits = 0;
}

extern "C" {
  wl_display* __wrap_wl_proxy_get_display(wl_proxy*) { return nullptr; }
  uint32_t __wrap_wl_proxy_get_version(wl_proxy*) { return 1; }
  wl_proxy* __wrap_wl_proxy_marshal_flags(wl_proxy*, uint32_t, const wl_interface*, uint32_t, uint32_t, ...) {
    TEST_CHECK(!pendingViewport);
    ++callbackCommits;
    return nullptr;
  }
  ailunia_zui* __wrap_ailunia_zui_create(const ailunia_zui_surface*, ailunia_zui_size, int32_t*) {
    static char canvas;
    return reinterpret_cast<ailunia_zui*>(&canvas);
  }
  void __wrap_ailunia_zui_destroy(ailunia_zui*) {}
  uint64_t __wrap_ailunia_zui_now_ns() { return 1; }
  int32_t __wrap_ailunia_zui_glyph_page(ailunia_zui*, int, uint32_t* page) {
    *page = ++allocatedPages;
    return AILUNIA_ZUI_OK;
  }
  void __wrap_ailunia_zui_glyph_update(ailunia_zui*, uint32_t, uint32_t x, uint32_t y, uint32_t width,
                                       uint32_t height, const uint8_t*, uint32_t) {
    TEST_CHECK(x + width <= 1024 && y + height <= 1024);
  }
  int32_t __wrap_ailunia_zui_submit(ailunia_zui*, uint64_t, const ailunia_zui_command* cmds, size_t count,
                                    const ailunia_zui_quad* quads, size_t quadCount, ailunia_zui_color,
                                    ailunia_zui_frame* frame) {
    commands.assign(cmds, cmds + count);
    submittedQuads.clear();
    if (quadCount) submittedQuads.assign(quads, quads + quadCount);
    frame->drawn = present;
    return AILUNIA_ZUI_OK;
  }
}

int main() {
  ZuiRenderBackend renderer;
  RenderTarget target;
  char surface;
  target.create(reinterpret_cast<wl_surface*>(&surface), renderer);
  target.resize(120, 80);
  target.setContentScale(2);
  auto layer = renderer.createFramebuffer(40, 30);
  const GlyphAtlasQuad glyph{{7, 9, 5, 8}, {12, 4, 5, 8}};
  const Color white = rgba(1, 1, 1, 1);

  // Cache a text layer, then replay it in a different frame after the frame-local quads were cleared.
  TEST_CHECK(renderer.beginFrame(target));
  renderer.bindFramebuffer(*layer);
  renderer.drawGlyphAtlas(7, &glyph, 1, white, Mat3::identity());
  renderer.bindDefaultFramebuffer();
  renderer.drawFullscreenTint(white);
  renderer.endFrame(target);
  TEST_CHECK(renderer.beginFrame(target));
  renderer.drawFullscreenTexture(layer->colorTexture(), false);
  renderer.endFrame(target);
  const auto text = std::ranges::find(commands, AILUNIA_ZUI_COMMAND_GLYPHS, &ailunia_zui_command::kind);
  TEST_CHECK(text != commands.end());
  TEST_CHECK(text->quad_count == 1 && text->quad_offset < submittedQuads.size());
  const auto& replay = submittedQuads[text->quad_offset];
  TEST_CHECK(replay.dest.x == glyph.dest[0] && replay.source.x == glyph.source[0]);

  for (const auto scissor : {RenderScissor{10, 20, 0, 8}, RenderScissor{130, 16, 12, 8}}) {
    TEST_CHECK(renderer.beginFrame(target));
    renderer.setScissor(scissor);
    renderer.drawFullscreenTint(white);
    renderer.disableScissor();
    renderer.drawFullscreenTint(white);
    renderer.endFrame(target);
    TEST_CHECK(commands.size() == 4 && commands[0].kind == AILUNIA_ZUI_COMMAND_PUSH);
    TEST_CHECK(commands[0].flags & AILUNIA_ZUI_FLAG_HAS_CLIP);
    TEST_CHECK(commands[0].clip.width == 0 || commands[0].clip.height == 0);
    TEST_CHECK(commands[1].kind == AILUNIA_ZUI_COMMAND_BOX && commands[2].kind == AILUNIA_ZUI_COMMAND_POP);
    TEST_CHECK(commands[3].kind == AILUNIA_ZUI_COMMAND_BOX);
  }
  TEST_CHECK(renderer.beginFrame(target));
  std::vector<uint8_t> pixels(600 * 12 * 4, 255);
  const auto first = renderer.uploadGlyphBitmap(600, 12, pixels.data(), 600 * 4);
  const auto second = renderer.uploadGlyphBitmap(600, 12, pixels.data(), 600 * 4);
  TEST_CHECK(first && second && first->page == second->page);
  TEST_CHECK(second->x == 0 && second->y == 13 && allocatedPages == 1);
  TEST_CHECK(!renderer.uploadGlyphBitmap(1025, 1, pixels.data(), 1025 * 4));
  renderer.drawFullscreenTint(white);
  renderer.endFrame(target);
  present = false;
  target.setBeforePresent([](uint32_t, uint32_t) { pendingViewport = true; });
  target.setPresentFailed([] { pendingViewport = false; });
  TEST_CHECK(renderer.beginFrame(target));
  renderer.drawFullscreenTint(white);
  renderer.endFrame(target);
  TEST_CHECK(callbackCommits == 1 && !pendingViewport);
}
