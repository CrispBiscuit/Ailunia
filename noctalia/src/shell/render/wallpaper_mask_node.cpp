#include "shell/render/wallpaper_mask_node.h"

#include "render/backend/render_backend.h"
#include "shell/render/programs/wallpaper_mask_program.h"

void WallpaperMaskNode::draw(RenderBackend& backend, const CustomDrawContext& /*context*/) const {
  if (!m_params.has_value() || m_params->texture == 0) {
    return;
  }
  if (!backend.supportsCustomPrograms()) {
    const WallpaperMaskDrawParams& params = *m_params;
    float width = params.outputWidth > 0.0F ? params.outputWidth : params.surfaceWidth;
    float height = params.outputHeight > 0.0F ? params.outputHeight : params.surfaceHeight;
    float offsetX = params.surfaceOffsetX;
    float offsetY = params.surfaceOffsetY;
    if (params.span.totalWidth > 0.0F && params.span.totalHeight > 0.0F) {
      width = params.span.totalWidth;
      height = params.span.totalHeight;
      offsetX += params.span.offsetX;
      offsetY += params.span.offsetY;
    }
    if (width <= 0.0F || height <= 0.0F) {
      return;
    }
    RenderImageFitMode fit = RenderImageFitMode::Cover;
    const int mode = static_cast<int>(params.fillMode);
    if (mode == 2) {
      fit = RenderImageFitMode::Contain;
    } else if (mode == 3 || mode == 4) {
      fit = RenderImageFitMode::Stretch;
    }
    backend.drawEraseImage(
        RenderImageDraw{
            .texture = params.texture,
            .surfaceWidth = params.surfaceWidth,
            .surfaceHeight = params.surfaceHeight,
            .width = width,
            .height = height,
            .fitMode = fit,
            .textureWidth = params.imageWidth,
            .textureHeight = params.imageHeight,
            .transform = Mat3::translation(-offsetX, -offsetY),
        }
    );
    return;
  }
  auto& program = backend.extension<WallpaperMaskProgram>();
  program.ensureInitialized();
  backend.setBlendMode(RenderBlendMode::DestinationOut);
  program.draw(*m_params);
  backend.setBlendMode(RenderBlendMode::PremultipliedAlpha);
}
