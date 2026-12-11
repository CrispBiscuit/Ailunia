#include "render/backend/render_backend.h"

#include "render/backend/gles_render_backend.h"
#include "render/backend/gles_texture_manager.h"
#ifdef NOCTALIA_HAVE_ZUI
#include "render/backend/zui_render_backend.h"
#endif

#include <cstdlib>
#include <cstring>

void RenderBackend::destroyExtensions() {
  for (auto& entry : m_extensions) {
    entry.second->destroy();
  }
}

void RenderBackend::abandonExtensions() noexcept {
  for (auto& entry : m_extensions) {
    entry.second->abandon();
  }
}

bool defaultRenderBackendUsesZui() {
#ifdef NOCTALIA_HAVE_ZUI
  const char* renderer = std::getenv("NOCTALIA_RENDERER");
  return renderer == nullptr || std::strcmp(renderer, "zui") == 0;
#else
  return false;
#endif
}

std::unique_ptr<RenderBackend> createDefaultRenderBackend() {
#ifdef NOCTALIA_HAVE_ZUI
  if (defaultRenderBackendUsesZui()) {
    return std::make_unique<ZuiRenderBackend>();
  }
#endif
  return std::make_unique<GlesRenderBackend>();
}

std::unique_ptr<TextureManager> createDefaultTextureManager() { return std::make_unique<GlesTextureManager>(); }
