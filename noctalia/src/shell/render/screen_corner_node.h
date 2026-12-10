#pragma once

#include "render/core/texture_handle.h"
#include "render/scene/custom_draw_node.h"
#include "shell/render/shell_render_styles.h"

class ScreenCornerNode : public CustomDrawNode {
public:
  const ScreenCornerStyle& style() const noexcept { return m_style; }

  void setStyle(const ScreenCornerStyle& style) {
    if (m_style == style) {
      return;
    }
    m_style = style;
    markPaintDirty();
  }

  void setColor(const Color& color) {
    if (m_style.color == color) {
      return;
    }
    m_style.color = color;
    markPaintDirty();
  }

  void setCorner(ScreenCornerPosition position) {
    if (m_style.position == position) {
      return;
    }
    m_style.position = position;
    markPaintDirty();
  }

  void setExponent(float exponent) {
    if (m_style.exponent == exponent) {
      return;
    }
    m_style.exponent = exponent;
    markPaintDirty();
  }

  void draw(RenderBackend& backend, const CustomDrawContext& context) const override;

private:
  void ensureFallback(RenderBackend& backend, const CustomDrawContext& context) const;

  ScreenCornerStyle m_style;
  mutable TextureHandle m_fallbackTexture;
  mutable RenderBackend* m_fallbackBackend = nullptr;
  mutable int m_fallbackWidth = 0;
  mutable int m_fallbackHeight = 0;
  mutable ScreenCornerStyle m_fallbackStyle;
};
