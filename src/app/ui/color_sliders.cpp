// Aseprite
// Copyright (C) 2018-2025  Igara Studio S.A.
// Copyright (C) 2001-2018  David Capello
//
// This program is distributed under the terms of
// the End-User License Agreement for Aseprite.

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif

#include "app/app.h"
#include "app/color_spaces.h"
#include "app/color_utils.h"
#include "app/modules/gfx.h"
#include "app/ui/alpha_entry.h"
#include "app/ui/alpha_slider.h"
#include "app/ui/color_sliders.h"
#include "app/ui/expr_entry.h"
#include "app/ui/skin/skin_slider_property.h"
#include "app/ui/skin/skin_theme.h"
#include "base/scoped_value.h"
#include "gfx/hsl.h"
#include "gfx/rgb.h"
#include "ui/box.h"
#include "ui/entry.h"
#include "ui/graphics.h"
#include "ui/label.h"
#include "ui/message.h"
#include "ui/size_hint_event.h"
#include "ui/slider.h"
#include "ui/theme.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace app {

using namespace app::skin;
using namespace gfx;
using namespace ui;

namespace {

// This class is used as SkinSliderProperty for RGB/HSV sliders to
// draw the background of them.
class ColorSliderBgPainter : public ISliderBgPainter {
public:
  ColorSliderBgPainter(ColorSliders::Channel channel) : m_channel(channel) {}

  void setColor(const app::Color& color) { m_color = color; }

  void paint(Slider* slider, Graphics* g, const gfx::Rect& rc)
  {
    // Special alpha bar (with two vertical lines)
    if (m_channel == ColorSliders::Channel::Alpha) {
      draw_alpha_slider(g, rc, m_color);
      return;
    }

    Paint paint;
    gfx::Color color = gfx::ColorNone;
    int w = std::max(rc.w - 1, 1);

    for (int x = 0; x <= w; ++x) {
      switch (m_channel) {
        case ColorSliders::Channel::Red:
          color = gfx::rgba(255 * x / w, m_color.getGreen(), m_color.getBlue());
          break;
        case ColorSliders::Channel::Green:
          color = gfx::rgba(m_color.getRed(), 255 * x / w, m_color.getBlue());
          break;
        case ColorSliders::Channel::Blue:
          color = gfx::rgba(m_color.getRed(), m_color.getGreen(), 255 * x / w);
          break;

        case ColorSliders::Channel::HsvHue:
          color = color_utils::color_for_ui(
            app::Color::fromHsv(360.0 * x / w, m_color.getHsvSaturation(), m_color.getHsvValue()));
          break;
        case ColorSliders::Channel::HsvSaturation:
          color = color_utils::color_for_ui(
            app::Color::fromHsv(m_color.getHsvHue(), double(x) / double(w), m_color.getHsvValue()));
          break;
        case ColorSliders::Channel::HsvValue:
          color = color_utils::color_for_ui(app::Color::fromHsv(m_color.getHsvHue(),
                                                                m_color.getHsvSaturation(),
                                                                double(x) / double(w)));
          break;

        case ColorSliders::Channel::HslHue:
          color = color_utils::color_for_ui(app::Color::fromHsl(360.0 * x / w,
                                                                m_color.getHslSaturation(),
                                                                m_color.getHslLightness()));
          break;
        case ColorSliders::Channel::HslSaturation:
          color = color_utils::color_for_ui(app::Color::fromHsl(m_color.getHslHue(),
                                                                double(x) / double(w),
                                                                m_color.getHslLightness()));
          break;
        case ColorSliders::Channel::HslLightness:
          color = color_utils::color_for_ui(app::Color::fromHsl(m_color.getHslHue(),
                                                                m_color.getHslSaturation(),
                                                                double(x) / double(w)));
          break;

        case ColorSliders::Channel::OklchLightness:
          color = color_utils::color_for_ui(app::Color::fromOklch(double(x) / double(w),
                                                                  m_color.getOklchChroma(),
                                                                  m_color.getOklchHue()));
          break;
        case ColorSliders::Channel::OklchChroma:
          color = color_utils::color_for_ui(
            app::Color::fromOklch(m_color.getOklchLightness(), 0.5 * x / w, m_color.getOklchHue()));
          break;
        case ColorSliders::Channel::OklchHue:
          color = color_utils::color_for_ui(app::Color::fromOklch(m_color.getOklchLightness(),
                                                                  m_color.getOklchChroma(),
                                                                  360.0 * x / w));
          break;

        case ColorSliders::Channel::Gray:
          color = color_utils::color_for_ui(app::Color::fromGray(255 * x / w));
          break;
      }

      // Color space conversion
      paint.color(color, get_current_color_space(slider->display()).get());

      g->drawVLine(rc.x + x, rc.y, rc.h, paint);
    }
  }

private:
  ColorSliders::Channel m_channel;
  app::Color m_color;
};

class ColorEntry : public ExprEntry {
public:
  ColorEntry(Slider* absSlider, Slider* relSlider, const int scale, const int decimals)
    : ExprEntry()
    , m_absSlider(absSlider)
    , m_relSlider(relSlider)
    , m_scale(scale)
    , m_decimals(decimals)
    , m_recent_focus(false)
  {
    setDecimals(decimals);
    setText("0");
  }

private:
  double minValue() const
  {
    auto slider = (m_absSlider->isVisible() ? m_absSlider : m_relSlider);

    if (slider->isVisible()) {
      int min;
      slider->getSliderThemeInfo(&min, nullptr, nullptr);
      return double(min) / m_scale;
    }
    else
      return 0;
  }

  double maxValue() const
  {
    auto slider = (m_absSlider->isVisible() ? m_absSlider : m_relSlider);

    if (slider->isVisible()) {
      int max;
      slider->getSliderThemeInfo(nullptr, &max, nullptr);
      return double(max) / m_scale;
    }
    else
      return 0;
  }

  bool onProcessMessage(Message* msg) override
  {
    switch (msg->type()) {
      case kFocusEnterMessage: m_recent_focus = true; break;

      case kKeyDownMessage:
        if (Entry::onProcessMessage(msg))
          return true;

        if (hasFocus()) {
          int scancode = static_cast<KeyMessage*>(msg)->scancode();

          switch (scancode) {
            // Enter just remove the focus
            case kKeyEnter:
            case kKeyEnterPad: releaseFocus(); return true;

            case kKeyDown:
            case kKeyUp:       {
              double value = textDouble();
              const double step = 1.0 / m_scale;
              if (scancode == kKeyDown)
                value -= step;
              else
                value += step;

              value = std::clamp(value, minValue(), maxValue());
              if (m_decimals == 0)
                setTextf("%d", int(value));
              else
                setTextf("%.*f", m_decimals, value);
              selectAllText();

              onChange();
              return true;
            }
          }

          // Process focus movement key here because if our
          // CustomizedGuiManager catches this kKeyDownMessage it
          // will process it as a shortcut to switch the Timeline.
          //
          // Note: The default ui::Manager handles focus movement
          // shortcuts only for foreground windows.
          // TODO maybe that should change
          if (hasFocus() && manager()->processFocusMovementMessage(msg))
            return true;
        }
        return false;
    }

    bool result = Entry::onProcessMessage(msg);

    if (msg->type() == kMouseDownMessage && m_recent_focus) {
      m_recent_focus = false;
      selectAllText();
    }

    return result;
  }

  Slider* m_absSlider;
  Slider* m_relSlider;
  int m_scale;
  int m_decimals;

  // TODO remove this calling setFocus() in
  //      Widget::onProcessMessage() instead of
  //      Manager::handleWindowZOrder()
  bool m_recent_focus;
};

} // namespace

//////////////////////////////////////////////////////////////////////
// ColorSliders

ColorSliders::ColorSliders()
  : Widget(kGenericWidget)
  , m_items(int(Channel::Channels))
  , m_grid(3, false)
  , m_mode(Mode::Absolute)
  , m_lockSlider(-1)
  , m_lockEntry(-1)
  , m_color(app::Color::fromMask())
{
  addChild(&m_grid);

  // Same order as in Channel enum
  static_assert(Channel::Red == (Channel)0, "");
  static_assert(Channel::Alpha == (Channel)13, "");
  addSlider(Channel::Red, "R", 0, 255, -100, 100);
  addSlider(Channel::Green, "G", 0, 255, -100, 100);
  addSlider(Channel::Blue, "B", 0, 255, -100, 100);
  addSlider(Channel::HsvHue, "H", 0, 360, -180, 180);
  addSlider(Channel::HsvSaturation, "S", 0, 100, -100, 100);
  addSlider(Channel::HsvValue, "V", 0, 100, -100, 100);
  addSlider(Channel::HslHue, "H", 0, 360, -180, 180);
  addSlider(Channel::HslSaturation, "S", 0, 100, -100, 100);
  addSlider(Channel::HslLightness, "L", 0, 100, -100, 100);
  addSlider(Channel::OklchLightness, "L", 0, 1000, -1000, 1000, 10, 1);
  addSlider(Channel::OklchChroma, "C", 0, 500, -500, 500, 1000, 3);
  addSlider(Channel::OklchHue, "H", 0, 360, -180, 180);
  addSlider(Channel::Gray, "V", 0, 255, -100, 100);
  addSlider(Channel::Alpha, "A", 0, 255, -100, 100);

  InitTheme.connect([this] { m_grid.setChildSpacing(0); });

  m_appConn = App::instance()->ColorSpaceChange.connect([this] { invalidate(); });
}

void ColorSliders::setColor(const app::Color& color)
{
  m_color = color;
  onSetColor(color);
  updateSlidersBgColor();
}

void ColorSliders::setColorType(const app::Color::Type type)
{
  std::vector<app::Color::Type> types(1, type);
  setColorTypes(types);
}

void ColorSliders::setColorTypes(const std::vector<app::Color::Type>& types)
{
  for (Item& item : m_items)
    item.show = false;

  bool visible = false;
  for (auto type : types) {
    switch (type) {
      case app::Color::RgbType:
        m_items[Channel::Red].show = true;
        m_items[Channel::Green].show = true;
        m_items[Channel::Blue].show = true;
        m_items[Channel::Alpha].show = true;
        visible = true;
        break;
      case app::Color::HsvType:
        m_items[Channel::HsvHue].show = true;
        m_items[Channel::HsvSaturation].show = true;
        m_items[Channel::HsvValue].show = true;
        m_items[Channel::Alpha].show = true;
        visible = true;
        break;
      case app::Color::HslType:
        m_items[Channel::HslHue].show = true;
        m_items[Channel::HslSaturation].show = true;
        m_items[Channel::HslLightness].show = true;
        m_items[Channel::Alpha].show = true;
        visible = true;
        break;
      case app::Color::OklchType:
        m_items[Channel::OklchLightness].show = true;
        m_items[Channel::OklchChroma].show = true;
        m_items[Channel::OklchHue].show = true;
        m_items[Channel::Alpha].show = true;
        visible = true;
        break;
      case app::Color::GrayType:
        m_items[Channel::Gray].show = true;
        m_items[Channel::Alpha].show = true;
        visible = true;
        break;
      case app::Color::MaskType:
      case app::Color::IndexType:
        // Do nothing
        break;
    }
  }

  setVisible(visible);

  updateSlidersVisibility();
  updateSlidersBgColor();
  layout();
}

void ColorSliders::setMode(Mode mode)
{
  m_mode = mode;

  updateSlidersVisibility();
  resetRelativeSliders();
  layout();
}

void ColorSliders::updateSlidersVisibility()
{
  for (auto& item : m_items) {
    bool v = item.show;
    item.label->setVisible(v);
    item.box->setVisible(v);
    item.entry->setVisible(v);
    item.absSlider->setVisible(v && m_mode == Mode::Absolute);
    item.relSlider->setVisible(v && m_mode == Mode::Relative);
  }
}

void ColorSliders::resetRelativeSliders()
{
  for (Item& item : m_items)
    item.relSlider->setValue(0);
}

void ColorSliders::onSizeHint(SizeHintEvent& ev)
{
  ev.setSizeHint(m_grid.sizeHint());
}

void ColorSliders::addSlider(const Channel channel,
                             const char* labelText,
                             const int absMin,
                             const int absMax,
                             const int relMin,
                             const int relMax,
                             const int scale,
                             const int decimals)
{
  auto theme = skin::SkinTheme::get(this);

  Item& item = m_items[channel];
  ASSERT(!item.label);
  item.label = new Label(labelText);
  item.box = new HBox();
  item.absSlider = (channel != Channel::Alpha ? new Slider(absMin, absMax, 0) :
                                                new AlphaSlider(0, AlphaSlider::Type::ALPHA));
  item.relSlider = new Slider(relMin, relMax, 0);
  item.entry = new ColorEntry(item.absSlider, item.relSlider, scale, decimals);
  item.scale = scale;
  item.decimals = decimals;

  item.relSlider->setSizeHint(gfx::Size(128, 0));
  item.absSlider->setSizeHint(gfx::Size(128, 0));
  item.absSlider->setProperty(
    std::make_shared<SkinSliderProperty>(new ColorSliderBgPainter(channel)));
  item.absSlider->setDoubleBuffered(true);
  get_skin_property(item.entry)->setLook(MiniLook);

  item.absSlider->Change.connect([this, channel] { onSliderChange(channel); });
  item.relSlider->Change.connect([this, channel] { onSliderChange(channel); });
  item.entry->Change.connect([this, channel] { onEntryChange(channel); });

  item.box->addChild(item.absSlider);
  item.box->addChild(item.relSlider);
  item.absSlider->setFocusStop(false);
  item.relSlider->setFocusStop(false);
  item.absSlider->setExpansive(true);
  item.relSlider->setExpansive(true);
  item.relSlider->setVisible(false);

  gfx::Size sz(std::numeric_limits<int>::max(), theme->dimensions.colorSliderHeight());
  item.label->setMaxSize(sz);
  item.box->setMaxSize(sz);
  // Don't limit the entry size as it will be too small for UI Scaling=200%
  // item.entry->setMaxSize(sz);

  m_grid.addChildInCell(item.label, 1, 1, LEFT | MIDDLE);
  m_grid.addChildInCell(item.box, 1, 1, HORIZONTAL | VERTICAL);
  m_grid.addChildInCell(item.entry, 1, 1, LEFT | MIDDLE);
}

void ColorSliders::setAbsSliderValue(const Channel i, int value)
{
  if (m_lockSlider == i)
    return;

  m_items[i].absSlider->setValue(value);
  updateEntryText(i);
}

void ColorSliders::setRelSliderValue(const Channel i, int value)
{
  if (m_lockSlider == i)
    return;

  m_items[i].relSlider->setValue(value);
  updateEntryText(i);
}

int ColorSliders::getAbsSliderValue(const Channel i) const
{
  return m_items[i].absSlider->getValue();
}

int ColorSliders::getRelSliderValue(const Channel i) const
{
  return m_items[i].relSlider->getValue();
}

void ColorSliders::syncRelHsvHslSliders()
{
  // From HSV -> HSL
  if (m_items[Channel::HsvHue].show) {
    setRelSliderValue(Channel::HslHue, getRelSliderValue(Channel::HsvHue));
    setRelSliderValue(Channel::HslSaturation, getRelSliderValue(Channel::HsvSaturation));
    setRelSliderValue(Channel::HslLightness, getRelSliderValue(Channel::HsvValue));
  }
  // From HSL -> HSV
  else if (m_items[Channel::HslHue].show) {
    setRelSliderValue(Channel::HsvHue, getRelSliderValue(Channel::HslHue));
    setRelSliderValue(Channel::HsvSaturation, getRelSliderValue(Channel::HslSaturation));
    setRelSliderValue(Channel::HsvValue, getRelSliderValue(Channel::HslLightness));
  }
}

void ColorSliders::onSliderChange(const Channel i)
{
  base::ScopedValue<int> lock(m_lockSlider, i);

  updateEntryText(i);
  onControlChange(i);
}

void ColorSliders::onEntryChange(const Channel i)
{
  base::ScopedValue<int> lock(m_lockEntry, i);

  // Update the slider related to the changed entry widget.
  int value = int(std::round(m_items[i].entry->textDouble() * m_items[i].scale));

  Slider* slider = (m_mode == Mode::Absolute ? m_items[i].absSlider : m_items[i].relSlider);
  slider->updateValue(value);

  onControlChange(i);
}

void ColorSliders::onControlChange(const Channel i)
{
  m_color = getColorFromSliders(i);
  updateSlidersBgColor();

  // Fire ColorChange() signal
  ColorSlidersChangeEvent ev(i, m_mode, m_color, m_items[i].relSlider->getValue(), this);
  ColorChange(ev);
}

// Updates the entry related to the changed slider widget.
void ColorSliders::updateEntryText(const Channel i)
{
  if (m_lockEntry == i)
    return;

  Slider* slider = (m_mode == Mode::Absolute ? m_items[i].absSlider : m_items[i].relSlider);

  int value;
  slider->getSliderThemeInfo(nullptr, nullptr, &value);

  if (m_items[i].decimals == 0)
    m_items[i].entry->setTextf("%d", value);
  else
    m_items[i].entry->setTextf("%.*f", m_items[i].decimals, double(value) / m_items[i].scale);
  if (m_items[i].entry->hasFocus())
    m_items[i].entry->selectAllText();
}

void ColorSliders::updateSlidersBgColor()
{
  for (auto& item : m_items)
    updateSliderBgColor(item.absSlider, m_color);
}

void ColorSliders::updateSliderBgColor(Slider* slider, const app::Color& color)
{
  auto sliderProperty = std::static_pointer_cast<SkinSliderProperty>(
    slider->getProperty(SkinSliderProperty::Name));

  static_cast<ColorSliderBgPainter*>(sliderProperty->getBgPainter())->setColor(color);

  slider->invalidate();
}

void ColorSliders::onSetColor(const app::Color& color)
{
  setAbsSliderValue(Channel::Red, color.getRed());
  setAbsSliderValue(Channel::Green, color.getGreen());
  setAbsSliderValue(Channel::Blue, color.getBlue());
  setAbsSliderValue(Channel::HsvHue, int(color.getHsvHue() + 0.5));
  setAbsSliderValue(Channel::HsvSaturation, int(color.getHsvSaturation() * 100.0 + 0.5));
  setAbsSliderValue(Channel::HsvValue, int(color.getHsvValue() * 100.0 + 0.5));
  setAbsSliderValue(Channel::HslHue, int(color.getHslHue() + 0.5));
  setAbsSliderValue(Channel::HslSaturation, int(color.getHslSaturation() * 100.0 + 0.5));
  setAbsSliderValue(Channel::HslLightness, int(color.getHslLightness() * 100.0 + 0.5));
  setAbsSliderValue(Channel::OklchLightness, int(color.getOklchLightness() * 1000.0 + 0.5));
  setAbsSliderValue(Channel::OklchChroma, int(color.getOklchChroma() * 1000.0 + 0.5));
  setAbsSliderValue(Channel::OklchHue, int(color.getOklchHue() + 0.5));
  setAbsSliderValue(Channel::Gray, color.getGray());
  setAbsSliderValue(Channel::Alpha, color.getAlpha());
}

app::Color ColorSliders::getColorFromSliders(const Channel channel) const
{
  // Get the color from sliders.
  switch (channel) {
    case Channel::Red:
    case Channel::Green:
    case Channel::Blue:
      return app::Color::fromRgb(getAbsSliderValue(Channel::Red),
                                 getAbsSliderValue(Channel::Green),
                                 getAbsSliderValue(Channel::Blue),
                                 getAbsSliderValue(Channel::Alpha));
    case Channel::HsvHue:
    case Channel::HsvSaturation:
    case Channel::HsvValue:
      return app::Color::fromHsv(getAbsSliderValue(Channel::HsvHue),
                                 getAbsSliderValue(Channel::HsvSaturation) / 100.0,
                                 getAbsSliderValue(Channel::HsvValue) / 100.0,
                                 getAbsSliderValue(Channel::Alpha));
    case Channel::HslHue:
    case Channel::HslSaturation:
    case Channel::HslLightness:
      return app::Color::fromHsl(getAbsSliderValue(Channel::HslHue),
                                 getAbsSliderValue(Channel::HslSaturation) / 100.0,
                                 getAbsSliderValue(Channel::HslLightness) / 100.0,
                                 getAbsSliderValue(Channel::Alpha));
    case Channel::OklchLightness:
    case Channel::OklchChroma:
    case Channel::OklchHue:
      return app::Color::fromOklch(getAbsSliderValue(Channel::OklchLightness) / 1000.0,
                                   getAbsSliderValue(Channel::OklchChroma) / 1000.0,
                                   getAbsSliderValue(Channel::OklchHue),
                                   getAbsSliderValue(Channel::Alpha));
    case Channel::Gray:
      return app::Color::fromGray(getAbsSliderValue(Channel::Gray),
                                  getAbsSliderValue(Channel::Alpha));
    case Channel::Alpha: {
      app::Color color = m_color;
      color.setAlpha(getAbsSliderValue(Channel::Alpha));
      return color;
    }
  }
  return app::Color::fromMask();
}

} // namespace app
