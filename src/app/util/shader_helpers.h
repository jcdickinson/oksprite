// Aseprite
// Copyright (C) 2022-2024  Igara Studio S.A.
//
// This program is distributed under the terms of
// the End-User License Agreement for Aseprite.

#ifndef APP_UTIL_SHADER_HELPERS_H_INCLUDED
#define APP_UTIL_SHADER_HELPERS_H_INCLUDED
#pragma once

#if LAF_SKIA

  #include "app/color.h"
  #include "gfx/color.h"
  #include "os/surface.h"

  #include "include/core/SkCanvas.h"
  #include "include/core/SkImage.h"
  #include "include/core/SkM44.h"
  #include "include/core/SkRefCnt.h"

  #if SK_ENABLE_SKSL
    #include "include/effects/SkRuntimeEffect.h"
  #endif

  #include <memory>

namespace doc {
class Image;
}

namespace app {

  #if SK_ENABLE_SKSL

// rgb_to_hsl() and hsv_to_hsl() functions by Sam Hocevar licensed
// under WTFPL (https://en.wikipedia.org/wiki/WTFPL)
// Source:
//   http://lolengine.net/blog/2013/07/27/rgb-to-hsv-in-glsl
//   https://stackoverflow.com/a/17897228/408239

inline constexpr char kRGB_to_HSV_sksl[] = R"(
half3 rgb_to_hsv(half3 c) {
 half4 K = half4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
 half4 p = mix(half4(c.bg, K.wz), half4(c.gb, K.xy), step(c.b, c.g));
 half4 q = mix(half4(p.xyw, c.r), half4(c.r, p.yzx), step(p.x, c.r));

 float d = q.x - min(q.w, q.y);
 float e = 1.0e-10;
 return half3(abs(q.z + (q.w - q.y) / (6.0 * d + e)), d / (q.x + e), q.x);
}
)";

inline constexpr char kHSV_to_RGB_sksl[] = R"(
half3 hsv_to_rgb(half3 c) {
 half4 K = half4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
 half3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
 return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}
)";

inline constexpr char kOKLCH_to_RGB_sksl[] = R"(
float3 oklch_to_linear_srgb(float3 c) {
 float angle = c.z * 6.28318530718;
 float a = c.y * cos(angle);
 float b = c.y * sin(angle);
 float l_ = c.x + 0.3963377774 * a + 0.2158037573 * b;
 float m_ = c.x - 0.1055613458 * a - 0.0638541728 * b;
 float s_ = c.x - 0.0894841775 * a - 1.2914855480 * b;
 float l = l_ * l_ * l_;
 float m = m_ * m_ * m_;
 float s = s_ * s_ * s_;
 return float3(
   +4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
   -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
   -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s);
}

float linear_to_srgb(float value) {
 value = clamp(value, 0.0, 1.0);
 return value <= 0.0031308 ? 12.92 * value :
                            1.055 * pow(value, 1.0 / 2.4) - 0.055;
}

half3 oklch_to_rgb(float3 c) {
 float3 rgb = oklch_to_linear_srgb(c);
 return half3(linear_to_srgb(rgb.r),
              linear_to_srgb(rgb.g),
              linear_to_srgb(rgb.b));
}
)";

inline SkV4 gfxColor_to_SkV4(gfx::Color color)
{
  return SkV4{ float(gfx::getr(color) / 255.0),
               float(gfx::getg(color) / 255.0),
               float(gfx::getb(color) / 255.0),
               float(gfx::geta(color) / 255.0) };
}

inline SkV4 appColor_to_SkV4(const app::Color& color)
{
  return SkV4{ float(color.getRed() / 255.0),
               float(color.getGreen() / 255.0),
               float(color.getBlue() / 255.0),
               float(color.getAlpha() / 255.0) };
}

inline SkV4 appColorHsv_to_SkV4(const app::Color& color)
{
  return SkV4{ float(color.getHsvHue() / 360.0),
               float(color.getHsvSaturation()),
               float(color.getHsvValue()),
               float(color.getAlpha() / 255.0) };
}

inline SkV4 appColorHsl_to_SkV4(const app::Color& color)
{
  return SkV4{ float(color.getHslHue() / 360.0),
               float(color.getHslSaturation()),
               float(color.getHslLightness()),
               float(color.getAlpha() / 255.0) };
}

inline SkV4 appColorOklch_to_SkV4(const app::Color& color)
{
  return SkV4{ float(color.getOklchLightness()),
               float(color.getOklchChroma()),
               float(color.getOklchHue() / 360.0),
               float(color.getAlpha() / 255.0) };
}

sk_sp<SkRuntimeEffect> make_shader(const char* code);
sk_sp<SkRuntimeEffect> make_blender(const char* code);

  #endif // SK_ENABLE_SKSL

SkImageInfo get_skimageinfo_for_docimage(const doc::Image* img);
sk_sp<SkImage> make_skimage_for_docimage(const doc::Image* img);
std::unique_ptr<SkCanvas> make_skcanvas_for_docimage(const doc::Image* img);
sk_sp<SkSurface> wrap_docimage_in_sksurface(const doc::Image* img);
os::SurfaceRef wrap_docimage_in_surface(const doc::Image* img);

} // namespace app

#endif // LAF_SKIA

#endif
