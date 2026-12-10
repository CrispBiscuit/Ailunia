#include "shell/render/countdown_ring_node.h"

#include "render/backend/render_backend.h"
#include "shell/render/programs/countdown_ring_program.h"

#include <cmath>

void CountdownRingNode::draw(RenderBackend& backend, const CustomDrawContext& context) const {
  if (m_style.progress <= 0.0F || context.width <= 0.0F || context.height <= 0.0F) {
    return;
  }
  if (!backend.supportsCustomPrograms()) {
    const float thickness = std::clamp(m_style.thickness, 1.0F, std::min(context.width, context.height) * 0.5F);
    const float radius = std::min(context.width, context.height) * 0.5F - thickness * 0.5F;
    if (radius <= 0.0F) {
      return;
    }
    const float centerX = context.width * 0.5F;
    const float centerY = context.height * 0.5F;
    const float start = -3.14159265358979F * 0.5F;
    const float span = 2.0F * 3.14159265358979F * std::clamp(m_style.progress, 0.0F, 1.0F);
    const int segments = std::max(1, static_cast<int>(std::ceil(48.0F * m_style.progress)));
    const float step = span / static_cast<float>(segments);
    const float segmentLength = 2.0F * radius * std::sin(step * 0.5F) + 1.0F;

    Color color = m_style.color;
    color.a *= context.opacity;

    RoundedRectStyle style;
    style.fill = color;
    style.radius = thickness * 0.5F;

    for (int i = 0; i < segments; ++i) {
      const float angle = start + (static_cast<float>(i) + 0.5F) * step;
      const Mat3 transform = context.transform * Mat3::translation(centerX, centerY)
          * Mat3::rotation(angle + 3.14159265358979F * 0.5F)
          * Mat3::translation(-segmentLength * 0.5F, -radius - thickness * 0.5F);
      backend.drawRect(context.surfaceWidth, context.surfaceHeight, segmentLength, thickness, style, transform);
    }
    return;
  }

  auto style = m_style;
  style.color.a *= context.opacity;
  auto& program = backend.extension<CountdownRingProgram>();
  program.ensureInitialized();
  program.draw(context.surfaceWidth, context.surfaceHeight, context.width, context.height, style, context.transform);
}
