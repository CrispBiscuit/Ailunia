#include "shell/render/lockscreen_transition_node.h"

#include "render/backend/render_backend.h"
#include "shell/render/programs/lockscreen_transition_program.h"

void LockscreenTransitionNode::draw(RenderBackend& backend, const CustomDrawContext& context) const {
  if (m_texture == 0 || context.width <= 0.0F || context.height <= 0.0F) {
    return;
  }
  if (!backend.supportsCustomPrograms()) {
    // The custom program implements per-pixel wipes, discs, stripes and so on.
    // Without custom shaders we approximate every kind with a fade of the
    // incoming lockscreen texture, driven by the same progress value.
    const float opacity = context.opacity * (1.0F - std::clamp(m_progress, 0.0F, 1.0F));
    if (opacity <= 0.0F) {
      return;
    }
    backend.drawImage(
        RenderImageDraw{
            .texture = m_texture,
            .surfaceWidth = context.surfaceWidth,
            .surfaceHeight = context.surfaceHeight,
            .width = context.width,
            .height = context.height,
            .opacity = opacity,
            .fitMode = RenderImageFitMode::Stretch,
            .textureWidth = context.width,
            .textureHeight = context.height,
            .transform = context.transform,
        }
    );
    return;
  }
  auto& program = backend.extension<LockscreenTransitionProgram>();
  program.ensureInitialized();
  program.draw(
      LockscreenTransitionDrawParams{
          .transition = m_transition,
          .texture = m_texture,
          .surfaceWidth = context.surfaceWidth,
          .surfaceHeight = context.surfaceHeight,
          .quadWidth = context.width,
          .quadHeight = context.height,
          .progress = m_progress,
          .opacity = context.opacity,
          .params = m_params,
          .transform = context.transform,
      }
  );
}
