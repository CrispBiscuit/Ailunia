#include "shell/render/audio_spectrum_node.h"

#include "render/backend/render_backend.h"
#include "shell/render/programs/audio_spectrum_program.h"

#include <algorithm>
#include <cmath>

void AudioSpectrumNode::draw(RenderBackend& backend, const CustomDrawContext& context) const {
  if (!backend.supportsCustomPrograms()) {
    if (m_values.empty() || context.width <= 0.0F || context.height <= 0.0F) {
      return;
    }
    const int count = static_cast<int>(m_values.size());
    const bool vertical = m_style.orientation == AudioSpectrumOrientation::Vertical;
    const float slotWidth = context.width / static_cast<float>(count);
    const float slotHeight = context.height / static_cast<float>(count);

    for (int i = 0; i < count; ++i) {
      const float value = std::clamp(m_values[static_cast<std::size_t>(i)], 0.0F, 1.0F);
      const float t = count > 1 ? static_cast<float>(i) / static_cast<float>(count - 1) : 0.0F;
      Color color{
          .r = m_style.color1.r + (m_style.color2.r - m_style.color1.r) * t,
          .g = m_style.color1.g + (m_style.color2.g - m_style.color1.g) * t,
          .b = m_style.color1.b + (m_style.color2.b - m_style.color1.b) * t,
          .a = (m_style.color1.a + (m_style.color2.a - m_style.color1.a) * t) * context.opacity,
      };

      float x = 0.0F;
      float y = 0.0F;
      float width = 0.0F;
      float height = 0.0F;
      if (vertical) {
        width = context.width * value;
        height = std::max(1.0F, slotHeight * 0.7F);
        x = 0.0F;
        y = static_cast<float>(i) * slotHeight + (slotHeight - height) * 0.5F;
      } else {
        width = std::max(1.0F, slotWidth * 0.7F);
        height = context.height * value;
        x = static_cast<float>(i) * slotWidth + (slotWidth - width) * 0.5F;
        y = context.height - height;
      }

      RoundedRectStyle style;
      style.fill = color;
      style.radius = std::min(width, height) * 0.5F;
      backend.drawRect(
          context.surfaceWidth, context.surfaceHeight, width, height, style,
          context.transform * Mat3::translation(x, y)
      );
    }
    return;
  }

  auto style = m_style;
  style.color1.a *= context.opacity;
  style.color2.a *= context.opacity;
  auto& program = backend.extension<AudioSpectrumProgram>();
  program.ensureInitialized();
  program.draw(
      context.surfaceWidth, context.surfaceHeight, context.pixelScaleX, context.pixelScaleY, context.width,
      context.height, style, m_values, context.transform
  );
}
