// Aseprite
// Copyright (C) 2026 Igara Studio S.A.
// Copyright (C) 2016-2018 David Capello
//
// This program is distributed under the terms of
// the End-User License Agreement for Aseprite.

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif

#include "app/ui/color_oklch_selector.h"

#include "app/color_utils.h"
#include "app/util/shader_helpers.h"
#include "ui/graphics.h"

#include <algorithm>

namespace app {

using namespace gfx;
using namespace ui;

namespace {

constexpr double maxChroma = 0.5;
constexpr double hueStripLightness = 0.7;
constexpr double hueStripChroma = 0.15;

} // namespace

#if SK_ENABLE_SKSL

const char* ColorOklchSelector::getMainAreaShader()
{
  if (m_mainShader.empty()) {
    m_mainShader += "uniform half3 iRes;"
                    "uniform half4 iOklch;";
    m_mainShader += kOKLCH_to_RGB_sksl;
    m_mainShader += R"(
half4 main(vec2 fragcoord) {
 vec2 d = fragcoord.xy / iRes.xy;
 float lightness = 1.0 - d.y;
 float chroma = 0.5 * d.x;
 return oklch_to_rgb(float3(lightness, chroma, iOklch.z)).rgb1;
}
)";
  }
  return m_mainShader.c_str();
}

const char* ColorOklchSelector::getBottomBarShader()
{
  if (m_bottomShader.empty()) {
    m_bottomShader += "uniform half3 iRes;"
                      "uniform half4 iOklch;";
    m_bottomShader += kOKLCH_to_RGB_sksl;
    m_bottomShader += R"(
half4 main(vec2 fragcoord) {
 float hue = fragcoord.x / iRes.x;
 return oklch_to_rgb(float3(0.7, 0.15, hue)).rgb1;
}
)";
  }
  return m_bottomShader.c_str();
}

void ColorOklchSelector::setShaderParams(SkRuntimeShaderBuilder& builder, bool main)
{
  builder.uniform("iOklch") = appColorOklch_to_SkV4(m_color);
}

#endif // SK_ENABLE_SKSL

app::Color ColorOklchSelector::getMainAreaColor(const int u,
                                                const int umax,
                                                const int v,
                                                const int vmax)
{
  const double lightness = 1.0 - double(v) / double(vmax);
  const double chroma = maxChroma * u / umax;
  return app::Color::fromOklch(std::clamp(lightness, 0.0, 1.0),
                               std::clamp(chroma, 0.0, maxChroma),
                               m_color.getOklchHue(),
                               getCurrentAlphaForNewColor());
}

app::Color ColorOklchSelector::getBottomBarColor(const int u, const int umax)
{
  const double hue = 360.0 * u / umax;
  return app::Color::fromOklch(m_color.getOklchLightness(),
                               m_color.getOklchChroma(),
                               std::clamp(hue, 0.0, 360.0),
                               getCurrentAlphaForNewColor());
}

void ColorOklchSelector::onPaintMainArea(ui::Graphics* g, const gfx::Rect& rc)
{
  if (m_color.getType() != app::Color::MaskType) {
    const double lightness = m_color.getOklchLightness();
    const double chroma = m_color.getOklchChroma();
    const gfx::Point pos(rc.x + int(chroma * rc.w / maxChroma),
                         rc.y + int((1.0 - lightness) * rc.h));
    paintColorIndicator(g, pos, lightness < 0.6);
  }
}

void ColorOklchSelector::onPaintBottomBar(ui::Graphics* g, const gfx::Rect& rc)
{
  if (m_color.getType() != app::Color::MaskType) {
    const double hue = m_color.getOklchHue();
    const gfx::Point pos(rc.x + int(rc.w * hue / 360.0), rc.y + rc.h / 2);
    paintColorIndicator(g, pos, false);
  }
}

void ColorOklchSelector::onPaintSurfaceInBgThread(os::Surface* s,
                                                  const gfx::Rect& main,
                                                  const gfx::Rect& bottom,
                                                  const gfx::Rect& alpha,
                                                  bool& stop)
{
  const double hue = m_color.getOklchHue();

  if (m_paintFlags & MainAreaFlag) {
    const int umax = std::max(1, main.w - 1);
    const int vmax = std::max(1, main.h - 1);
    for (int y = 0; y < main.h && !stop; ++y) {
      for (int x = 0; x < main.w && !stop; ++x) {
        const double lightness = 1.0 - double(y) / double(vmax);
        const double chroma = maxChroma * x / umax;
        const gfx::Color color = color_utils::color_for_ui(
          app::Color::fromOklch(lightness, chroma, hue));
        s->putPixel(color, main.x + x, main.y + y);
      }
    }
    if (stop)
      return;
    m_paintFlags ^= MainAreaFlag;
  }

  if (m_paintFlags & BottomBarFlag) {
    os::Paint paint;
    for (int x = 0; x < bottom.w && !stop; ++x) {
      paint.color(color_utils::color_for_ui(
        app::Color::fromOklch(hueStripLightness, hueStripChroma, 360.0 * x / bottom.w)));
      s->drawRect(gfx::Rect(bottom.x + x, bottom.y, 1, bottom.h), paint);
    }
    if (stop)
      return;
    m_paintFlags ^= BottomBarFlag;
  }

  ColorSelector::onPaintSurfaceInBgThread(s, main, bottom, alpha, stop);
}

int ColorOklchSelector::onNeedsSurfaceRepaint(const app::Color& newColor)
{
  return (cs_double_diff(m_color.getOklchHue(), newColor.getOklchHue()) ? MainAreaFlag : 0) |
         ColorSelector::onNeedsSurfaceRepaint(newColor);
}

app::Color ColorOklchSelector::getColorWithHue(const double hue) const
{
  return app::Color::fromOklch(m_color.getOklchLightness(),
                               m_color.getOklchChroma(),
                               hue,
                               getCurrentAlphaForNewColor());
}

} // namespace app
