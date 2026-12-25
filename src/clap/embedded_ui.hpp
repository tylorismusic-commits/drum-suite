// Drum Suite — REAPER TCP/MCP embedded strip
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mixer-strip view for Drum Suite: the complete channel strip in signal order
// with the live output fader, output meters and compressor/limiter GR.  Shares
// the faceplate, knobs, pills, per-drum accent colours and fader language of
// the main Drum Suite panel.
#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <cairo.h>
#include <cairo-ft.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include "clap/embedded_layout.hpp"
#include "clap/reaper_embed.hpp"
#include "params.hpp"
#include "value_text.hpp"

namespace drum {

namespace embed_detail {

struct Rgb {
  double r = 0.0, g = 0.0, b = 0.0;
};

// Copied from src/ui/panel.cpp so the embedded strip matches the main panel.
struct Skin {
  const char* caption;
  Rgb bodyTop, bodyBottom;
  Rgb legend, legendDim;
  Rgb headerBg;
  Rgb tabOff, tabOn, tabTextOff, tabTextOn;
  Rgb meterFrame, meterFace, meterNeedle, meterScale;
  Rgb knobCap, knobCapEdge, knobSkirt, knobIndicator;
  bool knurled;
  Rgb btnOff, btnOn, btnText, btnTextOn;
  Rgb screw;
  Rgb ghostOn, ghostOff;
};

inline Skin skinFor(int drum) {
  // One chrome, with a per-drum accent.  The body stays in the Comp Suite
  // material; the accent changes the tabs, indicators and ghost.
  static const Rgb accents[8] = {
      {0.64, 0.36, 0.92},  // Kick purple
      {0.92, 0.22, 0.18},  // Snare red
      {0.95, 0.38, 0.12},  // Tom orange
      {0.95, 0.78, 0.15},  // Hat yellow
      {0.40, 0.78, 0.35},  // Ride green
      {0.30, 0.58, 0.92},  // Room blue
      {0.25, 0.80, 0.78},  // OH teal
      {0.58, 0.60, 0.62},  // Bus grey
  };
  const Rgb a = accents[std::clamp(drum, 0, 7)];
  return {"DRUM SUITE  -  drum channel strip",
          {0.20, 0.18, 0.17}, {0.10, 0.09, 0.08},
          {0.94, 0.90, 0.84}, {0.66, 0.59, 0.52},
          {0.12, 0.10, 0.09},
          {0.28, 0.24, 0.21}, {a.r * 0.65, a.g * 0.65, a.b * 0.65},
          {0.82, 0.76, 0.68}, {0.98, 0.92, 0.82},
          {0.10, 0.08, 0.07}, {0.78, 0.74, 0.66},
          {0.12, 0.10, 0.09}, {0.28, 0.24, 0.20},
          {0.78, 0.74, 0.66}, {0.48, 0.42, 0.34},
          {0.16, 0.13, 0.11}, a,
          true,
          {0.28, 0.24, 0.20}, a,
          {0.88, 0.84, 0.76}, {1.0, 0.96, 0.88},
          {0.52, 0.47, 0.40},
          {1.0, 0.38, 0.12}, {0.42, 0.40, 0.42}};
}

inline Rgb mix(Rgb a, Rgb b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
          a.b + (b.b - a.b) * t};
}

inline void setRgb(cairo_t* cr, Rgb c, double a = 1.0) {
  cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}

inline double clamp01(double v) {
  return std::max(0.0, std::min(1.0, v));
}

inline Rgb accentForDrum(int drum) {
  return skinFor(drum).btnOn;
}

inline double knobAngle(double f) {
  constexpr double kPi = 3.14159265358979323846;
  return (135.0 + 270.0 * f) * kPi / 180.0;
}

inline void roundRect(cairo_t* cr, double x, double y, double w, double h,
                      double r) {
  constexpr double kPi = 3.14159265358979323846;
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -kPi / 2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, kPi / 2);
  cairo_arc(cr, x + r, y + h - r, r, kPi / 2, kPi);
  cairo_arc(cr, x + r, y + r, r, kPi, 3 * kPi / 2);
  cairo_close_path(cr);
}

inline bool isToggleParam(uint32_t p) {
  return p != P_POWER && kParamSpecs[p].toggled;
}

inline std::string formatEmbeddedValue(const Shared& shared, uint32_t p,
                                       double value) {
  return formatParamValue(shared, p, value);
}

inline std::string pillLabel(const embed::Cell& c, const Shared& shared) {
  if (c.value >= 0) {
    return c.label ? c.label : "";
  }
  const ParamSpec& s = kParamSpecs[c.param];
  if (s.labels.count > 0) {
    const int i = std::clamp(
        static_cast<int>(std::lround(shared.get(c.param) - s.min)), 0,
        s.labels.count - 1);
    return s.labels.names[i];
  }
  if (s.toggled) {
    return c.label ? c.label : "";
  }
  const std::string base = c.label ? c.label : "";
  return base + " " + formatParamValue(shared, c.param, shared.get(c.param));
}

inline bool pillLit(const embed::Cell& c, const Shared& shared) {
  const ParamSpec& s = kParamSpecs[c.param];
  if (c.value >= 0) {
    return std::fabs(shared.get(c.param) - (s.min + c.value)) < 0.5;
  }
  if (isToggleParam(c.param)) {
    return shared.get(c.param) > 0.5;
  }
  if (s.labels.count > 0) {
    return true;
  }
  return false;
}

inline bool cellContains(const embed::Cell& c, double x, double y) {
  return x >= c.x && x <= c.x + c.w && y >= c.y && y <= c.y + c.h &&
         !(c.kind == embed::Kind::Pill && c.h < 4.0);
}

inline double clampRange(double v, double lo, double hi) {
  return std::max(lo, std::min(v, hi));
}

inline double faderValueAt(const embed::Cell& c, double y) {
  const double thumbH = clampRange(c.h * 0.16, 24.0, 48.0);
  const double inset = thumbH * 0.5 + 2.0;
  const double top = c.y + inset;
  const double bottom = c.y + c.h - inset;
  if (bottom <= top) {
    return 0.0;
  }
  return clamp01((bottom - y) / (bottom - top));
}

} // namespace embed_detail

using embed::Cell;
using embed::Kind;
using embed_detail::Rgb;
using embed_detail::Skin;
using embed_detail::accentForDrum;
using embed_detail::cellContains;
using embed_detail::clamp01;
using embed_detail::clampRange;
using embed_detail::faderValueAt;
using embed_detail::formatEmbeddedValue;
using embed_detail::isToggleParam;
using embed_detail::knobAngle;
using embed_detail::mix;
using embed_detail::pillLabel;
using embed_detail::pillLit;
using embed_detail::roundRect;
using embed_detail::setRgb;
using embed_detail::skinFor;

class EmbeddedPanel {
public:
  EmbeddedPanel() = default;
  ~EmbeddedPanel() { releaseFont(); }
  EmbeddedPanel(const EmbeddedPanel&) = delete;
  EmbeddedPanel& operator=(const EmbeddedPanel&) = delete;

  void setResourceDir(std::string dir) { resourceDir_ = std::move(dir); }

  // Set when the user double-clicks the strip; the CLAP wrapper asks the host
  // to open the full editor in floating mode.
  bool consumeOpenUi() {
    const bool v = openRequested_;
    openRequested_ = false;
    return v;
  }

  const embed::Layout& layout() const { return cellsLayout_; }
  double scrollOffset() const { return scrollY_; }

  void reset() {
    cellsLayout_.width = 0.0;
    cellsLayout_.height = 0.0;
    viewW_ = 0.0;
    viewH_ = 0.0;
    scrollY_ = 0.0;
    scrollDrag_ = false;
    dragParam_ = -1;
    dragFader_ = false;
    dragCell_ = -1;
    openRequested_ = false;
    lastDownValid_ = false;
    cacheValid_ = false;
  }

  reaper::INT_PTR handle(Shared& shared, int msg, void* p1, void* p2) {
    switch (msg) {
      case reaper::WM_IS_SUPPORTED:
        return 1;
      case reaper::WM_NOBORDER:
        return 1;
      case reaper::WM_CREATE:
        ensureFont();
        return 0;
      case reaper::WM_DESTROY:
        reset();
        releaseFont();
        return 0;
      case reaper::WM_HITTEST:
        return 0;
      case reaper::WM_GETMINMAXINFO:
        return sizeHints(p2);
      case reaper::WM_PAINT:
        return paint(shared, p1, p2);
      case reaper::WM_SETCURSOR:
        return 0;
      default:
        break;
    }
    if (msg >= reaper::WM_MOUSEMOVE && msg <= reaper::WM_MOUSEWHEEL) {
      return mouse(shared, msg, p2);
    }
    return 0;
  }

private:
  void ensureFont() {
    if (font_) {
      return;
    }
    fallbackFont_ = cairo_toy_font_face_create(
        "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    font_ = fallbackFont_;
    FT_Library lib = nullptr;
    if (FT_Init_FreeType(&lib) != 0) {
      return;
    }
    FT_Face face = nullptr;
    const std::string path = resourceDir_ + "/Jost-ExtraBold.ttf";
    if (FT_New_Face(lib, path.c_str(), 0, &face) != 0) {
      FT_Done_FreeType(lib);
      return;
    }
    cairo_font_face_t* cf = cairo_ft_font_face_create_for_ft_face(face, 0);
    ft_ = lib;
    ftFace_ = face;
    font_ = cf;
  }

  void releaseFont() {
    if (font_ && font_ != fallbackFont_) {
      cairo_font_face_destroy(font_);
    }
    if (fallbackFont_) {
      cairo_font_face_destroy(fallbackFont_);
    }
    font_ = nullptr;
    fallbackFont_ = nullptr;
    if (ftFace_) {
      FT_Done_Face(static_cast<FT_Face>(ftFace_));
      ftFace_ = nullptr;
    }
    if (ft_) {
      FT_Done_FreeType(static_cast<FT_Library>(ft_));
      ft_ = nullptr;
    }
  }

  reaper::INT_PTR sizeHints(void* p2) const {
    auto* hints = static_cast<reaper::SizeHints*>(p2);
    if (!hints) {
      return 0;
    }
    // REAPER derives the MCP embedded-slot height from the strip width and
    // the preferred aspect, capped to roughly 2x the strip width.  A tall
    // request gives the strip the most room; keep pixel minimums small so
    // REAPER does not fall back to a one-row slot.
    const int context = hints->flags & 15;
    if (context == 2) {  // MCP
      hints->preferred_aspect = 5461;  // 1:12
      hints->minimum_aspect = 3277;    // 1:20
    } else if (context == 1) {  // TCP
      hints->preferred_aspect = 16384;  // 1:4
      hints->minimum_aspect = 10922;    // 1:6
    } else {
      hints->preferred_aspect = 13107;  // 1:5
      hints->minimum_aspect = 9362;     // 1:7
    }
    hints->min_width = 40;
    hints->min_height = 20;
    hints->max_width = 360;
    hints->max_height = 1400;
    return 1;
  }

  double maxScroll() const {
    return std::max(0.0, cellsLayout_.height - viewH_);
  }

  bool scrollNeeded() const {
    return cellsLayout_.height > viewH_ + 0.5;
  }

  double scrollbarW() const {
    return clampRange(viewW_ * 0.10, 8.0, 12.0);
  }

  embed::Rect scrollTrack() const {
    const double w = scrollbarW();
    return {viewW_ - w - 1.0, 3.0, w, std::max(1.0, viewH_ - 6.0)};
  }

  embed::Rect scrollThumb() const {
    const embed::Rect t = scrollTrack();
    const double total = std::max(cellsLayout_.height, viewH_);
    const double th =
        std::max(24.0, t.h * (viewH_ / std::max(1.0, total)));
    const double maxY = std::max(0.0, t.h - th);
    const double my = maxScroll() > 0.0 ? maxScroll() : 1.0;
    const double ty = t.y + maxY * clamp01(scrollY_ / my);
    return {t.x, ty, t.w, std::min(th, t.h)};
  }

  void syncView(double W, double H) {
    if (viewW_ == W && viewH_ == H && cellsLayout_.width == W) {
      return;
    }
    viewW_ = W;
    viewH_ = H;
    cellsLayout_ = embed::buildLayout(W, H);
    scrollY_ = std::max(0.0, std::min(scrollY_, maxScroll()));
    dragParam_ = -1;
    dragCell_ = -1;
    dragFader_ = false;
    scrollDrag_ = false;
    cacheValid_ = false;
  }

  void drawScrollbar(cairo_t* cr, double W, double H) {
    if (!scrollNeeded()) {
      return;
    }
    const embed::Rect t = scrollTrack();
    const embed::Rect th = scrollThumb();
    roundRect(cr, t.x, t.y, t.w, t.h, t.w * 0.5);
    cairo_set_source_rgba(cr, 0.02, 0.025, 0.035, 0.85);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.10);
    roundRect(cr, t.x + 0.5, t.y + 0.5, t.w - 1.0, t.h - 1.0, t.w * 0.5);
    cairo_stroke(cr);
    roundRect(cr, th.x, th.y, th.w, th.h, th.w * 0.5);
    setRgb(cr, {0.62, 0.59, 0.55}, 0.92);
    cairo_fill(cr);
    (void)W;
    (void)H;
  }

  void text(cairo_t* cr, const std::string& s, double x, double y, double size,
            int align, Rgb col) {
    if (!font_ || s.empty()) {
      return;
    }
    cairo_set_font_face(cr, font_);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, s.c_str(), &ext);
    double tx = x;
    if (align == 1) {
      tx -= ext.width * 0.5 + ext.x_bearing;
    } else if (align == 2) {
      tx -= ext.width + ext.x_bearing;
    }
    cairo_matrix_t m;
    cairo_get_matrix(cr, &m);
    if (m.xx != 0.0 && m.yy != 0.0) {
      const double devX = std::round(m.xx * tx + m.x0);
      const double devY = std::round(m.yy * y + m.y0);
      tx = (devX - m.x0) / m.xx;
      y = (devY - m.y0) / m.yy;
    }
    setRgb(cr, col);
    cairo_move_to(cr, tx, y);
    cairo_show_text(cr, s.c_str());
  }

  double fitSize(cairo_t* cr, const std::string& s, double maxW,
                 double start, double minSize) {
    double size = start;
    if (!font_) {
      return size;
    }
    cairo_set_font_face(cr, font_);
    while (size > minSize) {
      cairo_set_font_size(cr, size);
      cairo_text_extents_t ext;
      cairo_text_extents(cr, s.c_str(), &ext);
      if (ext.width <= maxW) {
        break;
      }
      size -= 0.25;
    }
    return std::max(size, minSize);
  }

  void tick(Shared& shared) {
    outL_ = shared.outPeakLDb.load(std::memory_order_relaxed);
    outR_ = shared.outPeakRDb.load(std::memory_order_relaxed);
    compGr_ = shared.compGrDb.load(std::memory_order_relaxed);
    limGr_ = shared.limitGrDb.load(std::memory_order_relaxed);
    grDb_ = shared.grDb.load(std::memory_order_relaxed);
    detectorDb_ = shared.detectorDb.load(std::memory_order_relaxed);
    gate_ = shared.gate.load(std::memory_order_relaxed);
    ghostActive_ = shared.ghostActive.load(std::memory_order_relaxed);
    transientDb_ = shared.transientDb.load(std::memory_order_relaxed);
    clipActive_ = shared.clipActive.load(std::memory_order_relaxed);
    sampleVoices_ = shared.sampleVoices.load(std::memory_order_relaxed);
    sampleActive_ = shared.sampleActive.load(std::memory_order_relaxed);
    sampleZone_ = shared.sampleZone.load(std::memory_order_relaxed);
    sampleZoneCount_ = shared.sampleZoneCount.load(std::memory_order_relaxed);
    const auto inst = shared.instrument();
    sampleName_ = inst ? inst->name : std::string();
    outPeakHold_ =
        std::max(outPeakHold_ - 0.25f, std::max(outL_, outR_));
  }

  bool unchanged(const Shared& shared) const {
    for (uint32_t p = 0; p < P_COUNT; ++p) {
      if (shared.get(p) != cachedValues_[p]) {
        return false;
      }
    }
    return outL_ == cachedOutL_ && outR_ == cachedOutR_ &&
           compGr_ == cachedCompGr_ && limGr_ == cachedLimGr_ &&
           grDb_ == cachedGrDb_ && detectorDb_ == cachedDetectorDb_ &&
           gate_ == cachedGate_ && ghostActive_ == cachedGhostActive_ &&
           transientDb_ == cachedTransientDb_ &&
           clipActive_ == cachedClipActive_ &&
           sampleVoices_ == cachedSampleVoices_ &&
           sampleActive_ == cachedSampleActive_ &&
           sampleZone_ == cachedSampleZone_ &&
           sampleZoneCount_ == cachedSampleZoneCount_ &&
           sampleName_ == cachedSampleName_ &&
           outPeakHold_ == cachedOutPeakHold_;
  }

  void remember(const Shared& shared) {
    for (uint32_t p = 0; p < P_COUNT; ++p) {
      cachedValues_[p] = shared.get(p);
    }
    cachedOutL_ = outL_;
    cachedOutR_ = outR_;
    cachedCompGr_ = compGr_;
    cachedLimGr_ = limGr_;
    cachedGrDb_ = grDb_;
    cachedDetectorDb_ = detectorDb_;
    cachedGate_ = gate_;
    cachedGhostActive_ = ghostActive_;
    cachedTransientDb_ = transientDb_;
    cachedClipActive_ = clipActive_;
    cachedSampleVoices_ = sampleVoices_;
    cachedSampleActive_ = sampleActive_;
    cachedSampleZone_ = sampleZone_;
    cachedSampleZoneCount_ = sampleZoneCount_;
    cachedSampleName_ = sampleName_;
    cachedOutPeakHold_ = outPeakHold_;
    cacheValid_ = true;
  }

  reaper::INT_PTR paint(Shared& shared, void* p1, void* p2) {
    auto* bitmap = static_cast<reaper::IBitmap*>(p1);
    auto* info = static_cast<reaper::DrawInfo*>(p2);
    if (!bitmap || !info) {
      return 0;
    }
    const int bw = bitmap->getWidth();
    const int bh = bitmap->getHeight();
    if (bw <= 0 || bh <= 0) {
      return 0;
    }
    ensureFont();
    syncView(static_cast<double>(bw), static_cast<double>(bh));
    tick(shared);
    const bool optional =
        (info->flags & reaper::kDrawInfoPaintOptional) != 0;
    if (optional && cacheValid_ && unchanged(shared)) {
      return 0;
    }

    std::vector<uint32_t> pixels(static_cast<size_t>(bw) * bh, 0xff000000u);
    cairo_surface_t* surface = cairo_image_surface_create_for_data(
        reinterpret_cast<unsigned char*>(pixels.data()), CAIRO_FORMAT_ARGB32,
        bw, bh, bw * 4);
    if (!surface || cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
      if (surface) {
        cairo_surface_destroy(surface);
      }
      return 0;
    }
    cairo_t* cr = cairo_create(surface);
    if (!cr) {
      cairo_surface_destroy(surface);
      return 0;
    }
    drawView(cr, shared);

    unsigned int* bits = bitmap->getBits();
    if (!bits) {
      cairo_destroy(cr);
      cairo_surface_destroy(surface);
      return 0;
    }
    const int rowSpan = bitmap->getRowSpan();
    const bool flipped = bitmap->isFlipped();
    for (int y = 0; y < bh; ++y) {
      const int src = flipped ? (bh - 1 - y) : y;
      std::memcpy(bits + static_cast<size_t>(y) * rowSpan,
                  pixels.data() + static_cast<size_t>(src) * bw,
                  static_cast<size_t>(bw) * sizeof(uint32_t));
    }
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    remember(shared);
    return 1;
  }

  // -------------------------------------------------------------------------
  // Painting
  // -------------------------------------------------------------------------
  void drawView(cairo_t* cr, const Shared& shared) {
    cairo_save(cr);
    cairo_rectangle(cr, 0.0, 0.0, viewW_, viewH_);
    cairo_clip(cr);
    cairo_translate(cr, 0.0, -scrollY_);
    drawContent(cr, shared);
    cairo_restore(cr);
    drawScrollbar(cr, viewW_, viewH_);
    if (dragParam_ >= 0 && dragParam_ < static_cast<int>(P_COUNT)) {
      drawValueBubble(cr, static_cast<uint32_t>(dragParam_), shared, viewW_);
    }
  }

  void drawContent(cairo_t* cr, const Shared& shared) {
    const auto& L = cellsLayout_;
    const double W = L.width;
    const double H = L.height;
    const int drum = std::clamp(
        static_cast<int>(std::lround(shared.get(P_DRUM))), 0, 7);
    const Skin skin = skinFor(drum);
    const Rgb accentCol = skin.btnOn;

    cairo_pattern_t* bg = cairo_pattern_create_linear(0, 0, 0, H);
    cairo_pattern_add_color_stop_rgb(bg, 0.0, skin.bodyTop.r, skin.bodyTop.g,
                                     skin.bodyTop.b);
    cairo_pattern_add_color_stop_rgb(bg, 1.0, skin.bodyBottom.r,
                                     skin.bodyBottom.g, skin.bodyBottom.b);
    cairo_set_source(cr, bg);
    cairo_rectangle(cr, 0, 0, W, H);
    cairo_fill(cr);
    cairo_pattern_destroy(bg);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.07);
    cairo_rectangle(cr, 0.5, 0.5, W - 1.0, H - 1.0);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
    cairo_rectangle(cr, 1.0, 1.0, W - 2.0, H - 2.0);
    cairo_stroke(cr);

    drawHeader(cr, shared, skin);

    for (const auto& s : L.sections) {
      roundRect(cr, s.x, s.y, s.w, s.h, 4);
      setRgb(cr, mix(skin.tabOff, skin.bodyBottom, 0.35));
      cairo_fill(cr);
      cairo_set_line_width(cr, 1.0);
      cairo_set_source_rgba(cr, 0.02, 0.02, 0.025, 0.85);
      roundRect(cr, s.x + 0.5, s.y + 0.5, s.w - 1.0, s.h - 1.0, 4);
      cairo_stroke(cr);
      const double hfs = std::clamp(W * 0.052, 7.5, 10.5);
      text(cr, s.title, s.x + 5.0, s.y + hfs + 1.5, hfs, 0, skin.legendDim);
      cairo_set_source_rgba(cr, skin.legend.r, skin.legend.g, skin.legend.b,
                            0.11);
      cairo_move_to(cr, s.x + 5.0, s.y + L.secHeadH - 1.0);
      cairo_line_to(cr, s.x + s.w - 5.0, s.y + L.secHeadH - 1.0);
      cairo_stroke(cr);
    }

    for (const auto& c : L.cells) {
      if (c.kind == Kind::Knob) {
        drawKnob(cr, c, shared, skin, drum);
      } else if (c.kind == Kind::Pill) {
        drawPillCell(cr, c, shared, skin);
      } else if (c.kind == Kind::Fader) {
        drawFader(cr, c, shared, skin);
      } else if (c.kind == Kind::Readout) {
        drawStatus(cr, c, shared, skin);
      }
    }
    drawMeters(cr, L.meterRect, shared, skin);
    (void)accentCol;
  }

  void drawHeader(cairo_t* cr, const Shared& shared, const Skin& skin) {
    const auto& L = cellsLayout_;
    const double W = L.width;
    const double top = L.headY * 0.5;
    const double barH = L.headY + L.headH + L.headY * 0.5;
    const Rgb accentCol = skin.btnOn;
    cairo_pattern_t* bar = cairo_pattern_create_linear(0, top, 0, barH);
    cairo_pattern_add_color_stop_rgb(bar, 0.0, skin.headerBg.r,
                                     skin.headerBg.g, skin.headerBg.b);
    const Rgb barLo = mix(skin.headerBg, {0, 0, 0}, 0.35);
    cairo_pattern_add_color_stop_rgb(bar, 1.0, barLo.r, barLo.g, barLo.b);
    cairo_rectangle(cr, 0, top, W, barH - top);
    cairo_set_source(cr, bar);
    cairo_fill(cr);
    cairo_pattern_destroy(bar);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.07);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, 0, top + 0.5);
    cairo_line_to(cr, W, top + 0.5);
    cairo_stroke(cr);
    setRgb(cr, accentCol, 0.75);
    cairo_rectangle(cr, 0, barH - 1.5, W, 1.5);
    cairo_fill(cr);

    const bool on = shared.get(P_POWER) > 0.5;
    const double pcx = L.powerRect.x + L.powerRect.w * 0.5;
    const double pcy = L.powerRect.y + L.powerRect.h * 0.5;
    const double pr = std::min(L.headH * 0.31, 9.5);
    constexpr double kPi = 3.14159265358979323846;
    cairo_arc(cr, pcx, pcy, pr, 0, 2 * kPi);
    setRgb(cr, {0.12, 0.12, 0.12});
    cairo_fill(cr);
    cairo_arc(cr, pcx, pcy, pr - 1.3, 0, 2 * kPi);
    setRgb(cr, on ? accentCol : Rgb{0.42, 0.41, 0.39});
    cairo_set_line_width(cr, 1.8);
    cairo_new_path(cr);
    cairo_arc(cr, pcx, pcy, pr * 0.52, -kPi / 2 + 0.6,
              -kPi / 2 + 2 * kPi - 0.6);
    cairo_stroke(cr);
    cairo_move_to(cr, pcx, pcy - pr * 0.66);
    cairo_line_to(cr, pcx, pcy - 0.5);
    cairo_stroke(cr);

    const double rightEdge = L.innerX + L.innerW - 2.0;
    const double leftEdge = L.powerRect.x + L.powerRect.w + 2.0;
    const std::string title = "DRUM SUITE";
    const double maxTitleW = std::max(12.0, rightEdge - leftEdge);
    if (maxTitleW >= 22.0) {
      const double titleSize =
          fitSize(cr, title, maxTitleW,
                  std::clamp(L.headH * 0.42, 7.5, 11.5), 5.5);
      text(cr, title, (leftEdge + rightEdge) * 0.5,
           L.headY + L.headH * 0.5 + titleSize * 0.35, titleSize, 1,
           skin.legend);
    }
  }

  void drawKnob(cairo_t* cr, const Cell& c, const Shared& shared,
                const Skin& skin, int drum) {
    const auto& L = cellsLayout_;
    const ParamSpec& spec = kParamSpecs[c.param];
    const double value = shared.get(c.param);

    const bool list = L.listMode;
    double d = 0.0, cx = 0.0, cy = 0.0, labelSize = 0.0;
    if (list) {
      d = std::max(8.0, std::min(c.h - 8.0, c.w * 0.42));
      const double r0 = d * 0.5;
      cx = c.x + r0 + 3.0;
      cy = c.y + c.h * 0.5;
      labelSize = std::clamp(d * 0.28, 6.2, 9.5);
    } else {
      labelSize = std::clamp(std::min(c.w * 0.15, L.knobH * 0.20), 5.0, 9.0);
      const double labelSpace = labelSize + 1.5;
      const double availH = std::max(4.0, c.h - labelSpace);
      d = std::min(c.w * 0.68, availH);
      d = std::max(d, 6.0);
      cx = c.x + c.w * 0.5;
      cy = c.y + d * 0.5 + std::max(0.0, (availH - d) * 0.5);
    }
    const double r = d * 0.5;
    const double span = spec.max - spec.min;
    const double frac =
        span > 0.0
            ? clamp01((std::min(value, spec.max) - spec.min) / span)
            : 0.0;
    constexpr double kPi = 3.14159265358979323846;
    const Rgb accentCol = skin.btnOn;

    // Outer range track.
    cairo_new_path(cr);
    cairo_set_line_width(cr, std::max(1.4, r * 0.11));
    cairo_set_source_rgba(cr, 1, 1, 1, 0.10);
    cairo_arc(cr, cx, cy, r * 1.08, knobAngle(0.0), knobAngle(1.0));
    cairo_stroke(cr);

    // Recommended range / target guide arcs where the main panel shows them.
    const bool showGuide = c.param != P_INPUT && c.param != P_OUTPUT &&
                           c.param != P_SAMPLE_OFFSET;
    if (showGuide && !spec.stepped) {
      const SuggestedRange range = recommendedRange(c.param, drum);
      const double target = recommendedTarget(c.param, drum);
      if (range.hi > range.lo) {
        const double rf0 =
            clamp01((range.lo - spec.min) / std::max(1.0e-9, span));
        const double rf1 =
            clamp01((range.hi - spec.min) / std::max(1.0e-9, span));
        cairo_set_line_width(cr, std::max(1.6, r * 0.13));
        setRgb(cr, accentCol, 0.28);
        cairo_arc(cr, cx, cy, r * 1.20, knobAngle(rf0), knobAngle(rf1));
        cairo_stroke(cr);
        if (std::isfinite(target)) {
          const double ft =
              clamp01((target - spec.min) / std::max(1.0e-9, span));
          const double at = knobAngle(ft);
          cairo_set_line_width(cr, std::max(1.2, r * 0.08));
          setRgb(cr, accentCol, 0.95);
          cairo_move_to(cr, cx + std::cos(at) * r * 1.14,
                        cy + std::sin(at) * r * 1.14);
          cairo_line_to(cr, cx + std::cos(at) * r * 1.30,
                        cy + std::sin(at) * r * 1.30);
          cairo_stroke(cr);
        }
      }
    }

    // Value arc.
    setRgb(cr, accentCol, 0.95);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, r * 1.08, knobAngle(0.0), knobAngle(frac));
    cairo_stroke(cr);

    // Knob body and layered cap.
    cairo_new_path(cr);
    cairo_arc(cr, cx + 0.8, cy + 1.2, r * 1.02, 0, 2 * kPi);
    setRgb(cr, {0.0, 0.0, 0.0}, 0.35);
    cairo_fill(cr);
    cairo_arc(cr, cx, cy, r, 0, 2 * kPi);
    setRgb(cr, mix(skin.knobSkirt, {1, 1, 1}, 0.16));
    cairo_fill(cr);
    cairo_arc(cr, cx, cy, r * 0.93, 0, 2 * kPi);
    setRgb(cr, mix(skin.knobSkirt, {0, 0, 0}, 0.30));
    cairo_fill(cr);
    cairo_pattern_t* cap = cairo_pattern_create_radial(
        cx - r * 0.25, cy - r * 0.30, r * 0.05, cx, cy, r * 0.78);
    const Rgb hi = mix(skin.knobCap, {1, 1, 1}, 0.24);
    const Rgb lo = mix(skin.knobCap, skin.knobCapEdge, 0.75);
    cairo_pattern_add_color_stop_rgb(cap, 0.0, hi.r, hi.g, hi.b);
    cairo_pattern_add_color_stop_rgb(cap, 0.75, skin.knobCap.r,
                                     skin.knobCap.g, skin.knobCap.b);
    cairo_pattern_add_color_stop_rgb(cap, 1.0, lo.r, lo.g, lo.b);
    cairo_arc(cr, cx, cy, r * 0.76, 0, 2 * kPi);
    cairo_set_source(cr, cap);
    cairo_fill(cr);
    cairo_pattern_destroy(cap);
    if (skin.knurled && r >= 10.0) {
      cairo_set_line_width(cr, 0.8);
      cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.22);
      const int ticks = 40;
      for (int k = 0; k < ticks; ++k) {
        const double a = k * 2 * kPi / ticks;
        cairo_move_to(cr, cx + std::cos(a) * r * 0.82,
                      cy + std::sin(a) * r * 0.82);
        cairo_line_to(cr, cx + std::cos(a) * r * 0.92,
                      cy + std::sin(a) * r * 0.92);
        cairo_stroke(cr);
      }
    }

    const double a = knobAngle(frac);
    cairo_set_line_width(cr, std::max(1.7, r * 0.14));
    setRgb(cr, skin.knobIndicator);
    cairo_move_to(cr, cx + std::cos(a) * r * 0.18,
                  cy + std::sin(a) * r * 0.18);
    cairo_line_to(cr, cx + std::cos(a) * r * 0.62,
                  cy + std::sin(a) * r * 0.62);
    cairo_stroke(cr);

    const std::string lab = c.label ? c.label : "";
    if (list) {
      const double tx = c.x + d + 6.0;
      const double maxW = std::max(8.0, c.x + c.w - tx - 2.0);
      const double ls = fitSize(cr, lab, maxW, labelSize, 5.0);
      text(cr, lab, tx, c.y + c.h * 0.5 - 1.0, ls, 0, skin.legend);
      const std::string val = formatEmbeddedValue(shared, c.param, value);
      const double vs =
          fitSize(cr, val, maxW, std::max(5.5, labelSize - 0.8), 4.8);
      text(cr, val, tx, c.y + c.h * 0.5 + vs + 1.5, vs, 0, accentCol);
    } else {
      text(cr, lab, cx, c.y + c.h - 1.0, labelSize, 1, skin.legend);
    }
  }

  void drawPillCell(cairo_t* cr, const Cell& c, const Shared& shared,
                    const Skin& skin) {
    const bool on = pillLit(c, shared);
    const std::string label = pillLabel(c, shared);
    const Rgb off = skin.btnOff;
    roundRect(cr, c.x, c.y, c.w, c.h, 4.0);
    setRgb(cr, on ? skin.btnOn : off);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.0);
    setRgb(cr, {0.055, 0.058, 0.062}, 0.95);
    roundRect(cr, c.x + 0.5, c.y + 0.5, c.w - 1.0, c.h - 1.0, 4.0);
    cairo_stroke(cr);
    const Rgb textCol = on ? skin.btnTextOn : skin.btnText;
    const double fs =
        fitSize(cr, label, std::max(1.0, c.w - 4.0),
                std::clamp(c.h * 0.48, 6.0, 10.0), 5.0);
    text(cr, label, c.x + c.w * 0.5, c.y + c.h * 0.5 + fs * 0.36, fs, 1,
         textCol);
  }

  void drawFader(cairo_t* cr, const Cell& c, const Shared& shared,
                 const Skin& skin) {
    const Rgb legendDim = skin.legendDim;
    const Rgb accentCol = skin.btnOn;
    const double value = shared.get(c.param);
    const double thumbH = clampRange(c.h * 0.14, 20.0, 40.0);
    const double thumbW = clampRange(c.w * 0.48, 16.0, 28.0);
    const double inset = thumbH * 0.5 + 3.0;
    const double top = c.y + inset;
    const double bottom = c.y + c.h - inset;
    const double cx = c.x + c.w * 0.60;
    const double trackW = clampRange(c.w * 0.11, 6.0, 10.0);
    const ParamSpec& fs = kParamSpecs[c.param];
    const double span = fs.max - fs.min;
    const double f =
        span > 0.0 ? clamp01((value - fs.min) / span) : clamp01(value);
    const double hy = bottom - f * (bottom - top);

    if (c.h >= 40.0 && c.label) {
      const double lfs = std::clamp(c.w * 0.11, 5.5, 8.0);
      text(cr, c.label, c.x + c.w * 0.5, c.y + 9.0, lfs, 1, skin.legend);
    }
    cairo_set_source_rgba(cr, 1, 1, 1, 0.12);
    cairo_set_line_width(cr, 1.0);
    const double sx = c.x + c.w * 0.16;
    cairo_move_to(cr, sx, top);
    cairo_line_to(cr, sx, bottom);
    cairo_stroke(cr);
    for (int i = 0; i <= 8; ++i) {
      const double frac = i / 8.0;
      const double ty = bottom - frac * (bottom - top);
      const double len = (i == 6) ? 5.0 : 3.0;
      cairo_move_to(cr, sx, ty);
      cairo_line_to(cr, sx + len, ty);
      cairo_stroke(cr);
    }

    roundRect(cr, cx - trackW * 0.5, top, trackW, bottom - top, trackW * 0.5);
    setRgb(cr, {0.06, 0.06, 0.07});
    cairo_fill(cr);

    roundRect(cr, cx - thumbW * 0.5, hy - thumbH * 0.5, thumbW, thumbH, 4.0);
    setRgb(cr, accentCol);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.16);
    roundRect(cr, cx - thumbW * 0.5 + 0.5, hy - thumbH * 0.5 + 0.5,
              thumbW - 1.0, thumbH - 1.0, 4.0);
    cairo_stroke(cr);

    if (c.w >= 58.0) {
      const double fs2 = std::clamp(c.w * 0.11, 5.5, 7.0);
      text(cr, "+18", sx - 1.0, top + fs2 * 0.4, fs2, 2, legendDim);
      text(cr, "0", sx - 1.0, bottom - 0.5 * (bottom - top), fs2, 2,
           legendDim);
      text(cr, "-18", sx - 1.0, bottom + fs2 * 0.2, fs2, 2, legendDim);
    }
  }

  void drawStatus(cairo_t* cr, const Cell& c, const Shared& shared,
                  const Skin& skin) {
    (void)shared;
    const bool loaded = !sampleName_.empty();
    std::string s;
    if (!loaded) {
      s = "NO SAMPLE";
    } else {
      s = sampleName_;
      const int count = sampleZoneCount_;
      const int zone = sampleZone_;
      if (count > 0 && zone >= 0 && zone < count) {
        s += "  ZONE " + std::to_string(zone + 1) + "/" +
             std::to_string(count);
      } else if (count > 0) {
        s += "  ZONE -/" + std::to_string(count);
      } else {
        s += "  ZONE --";
      }
      if (sampleActive_ || sampleVoices_ > 0) {
        s += "  V" + std::to_string(std::max(0, sampleVoices_));
      }
    }
    roundRect(cr, c.x, c.y, c.w, c.h, 3.0);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.30);
    cairo_fill(cr);
    const double fs =
        fitSize(cr, s, std::max(1.0, c.w - 6.0),
                std::clamp(c.h * 0.40, 6.0, 9.5), 5.0);
    text(cr, s, c.x + c.w * 0.5, c.y + c.h * 0.5 + fs * 0.36, fs, 1,
         loaded ? skin.legend : skin.legendDim);
  }

  void drawMeters(cairo_t* cr, const embed::Rect& mr, const Shared& shared,
                  const Skin& skin) {
    if (mr.w < 8.0 || mr.h < 8.0) return;
    double barsY = mr.y;
    double barsH = mr.h;
    if (mr.h >= 38.0) {
      // Small gate / ghost / clip status LEDs above the bars.
      const double ly = mr.y + 4.0;
      const double r = 2.2;
      const Rgb leds[3] = {
          gate_ > 0.5f ? skin.btnOn : Rgb{0.28, 0.26, 0.24},
          ghostActive_ ? skin.ghostOn : Rgb{0.28, 0.26, 0.24},
          clipActive_ ? Rgb{1.0, 0.30, 0.22} : Rgb{0.28, 0.26, 0.24}};
      for (int i = 0; i < 3; ++i) {
        const double lx = mr.x + 3.0 + i * std::min(12.0, mr.w * 0.30);
        if (lx > mr.x + mr.w - 2.0) break;
        cairo_arc(cr, lx, ly, r, 0, 6.283185307179586);
        setRgb(cr, leds[i], 0.95);
        cairo_fill(cr);
      }
      barsY = mr.y + 10.0;
      barsH = mr.h - 10.0;
    }
    const double gap = std::max(0.8, mr.w * 0.015);
    const double barW = std::max(3.0, (mr.w - 5.0 * gap) / 4.0);
    const double x0 = mr.x + gap;
    const double x1 = x0 + barW + gap;
    const double x2 = x1 + barW + gap;
    const double x3 = x2 + barW + gap;
    drawLevelBar(cr, x0, barsY, barW, barsH, outL_);
    drawLevelBar(cr, x1, barsY, barW, barsH, outR_);
    if (outPeakHold_ > -59.0) {
      const double f = clamp01((outPeakHold_ + 60.0) / 66.0);
      const double py = barsY + barsH - 4.0 - f * (barsH - 8.0);
      setRgb(cr, {1.0, 0.95, 0.70}, 0.95);
      cairo_set_line_width(cr, 1.2);
      cairo_move_to(cr, x0 + 1.0, py);
      cairo_line_to(cr, x1 + barW - 1.0, py);
      cairo_stroke(cr);
    }
    drawGrBar(cr, x2, barsY, barW, barsH, compGr_, 24.0,
              {0.95, 0.55, 0.20});
    drawGrBar(cr, x3, barsY, barW, barsH, limGr_, 12.0,
              {0.95, 0.30, 0.22});
    (void)shared;
  }

  void drawLevelBar(cairo_t* cr, double x, double y, double w, double h,
                    double db) {
    roundRect(cr, x, y, w, h, 2.0);
    setRgb(cr, {0.055, 0.058, 0.060});
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
    roundRect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, 2.0);
    cairo_stroke(cr);
    const double top = y + 3.0;
    const double bottom = y + h - 3.0;
    if (bottom <= top) return;
    const double f = clamp01((db + 60.0) / 60.0);
    const double fill = (bottom - top) * f;
    if (fill > 0.3) {
      const Rgb col = f > 0.92 ? Rgb{1.00, 0.30, 0.24}
                               : (f > 0.78 ? Rgb{0.96, 0.80, 0.28}
                                           : Rgb{0.34, 0.84, 0.45});
      setRgb(cr, col, 0.92);
      cairo_rectangle(cr, x + 2.0, bottom - fill, std::max(1.0, w - 4.0),
                      fill);
      cairo_fill(cr);
    }
  }

  void drawGrBar(cairo_t* cr, double x, double y, double w, double h,
                 double gr, double maxGr, Rgb colour) {
    roundRect(cr, x, y, w, h, 2.0);
    setRgb(cr, {0.055, 0.058, 0.060});
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
    roundRect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, 2.0);
    cairo_stroke(cr);
    const double top = y + 3.0;
    const double bottom = y + h - 3.0;
    if (bottom <= top) return;
    const double f = clamp01(gr / maxGr);
    const double fill = (bottom - top) * f;
    if (fill > 0.3) {
      setRgb(cr, colour, 0.92);
      cairo_rectangle(cr, x + 2.0, top, std::max(1.0, w - 4.0), fill);
      cairo_fill(cr);
    }
  }

  void drawValueBubble(cairo_t* cr, uint32_t param, const Shared& shared,
                       double viewW) {
    const std::string s = formatEmbeddedValue(shared, param, shared.get(param));
    const double fs = 9.0;
    cairo_set_font_face(cr, font_);
    cairo_set_font_size(cr, fs);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, s.c_str(), &ext);
    const double w = std::max(34.0, ext.width + 14.0);
    const double h = 19.0;
    const double x = (viewW - w) * 0.5;
    const double y = 4.0;
    roundRect(cr, x, y, w, h, 5.0);
    cairo_set_source_rgba(cr, 0.12, 0.12, 0.13, 0.97);
    cairo_fill(cr);
    const int drum = std::clamp(
        static_cast<int>(std::lround(shared.get(P_DRUM))), 0, 7);
    setRgb(cr, accentForDrum(drum), 0.9);
    cairo_set_line_width(cr, 1.0);
    roundRect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, 5.0);
    cairo_stroke(cr);
    text(cr, s, x + w * 0.5, y + h * 0.5 + fs * 0.35, fs, 1,
         {1.0, 1.0, 1.0});
  }

  // -------------------------------------------------------------------------
  // Interaction
  // -------------------------------------------------------------------------
  reaper::INT_PTR mouse(Shared& shared, int msg, void* p2) {
    auto* info = static_cast<reaper::DrawInfo*>(p2);
    if (!info || info->width <= 0 || info->height <= 0) {
      return 0;
    }
    ensureFont();
    const double W = static_cast<double>(info->width);
    const double H = static_cast<double>(info->height);
    syncView(W, H);
    const double mx = static_cast<double>(info->mouse_x);
    const double my = static_cast<double>(info->mouse_y);
    cacheValid_ = false;

    // Detect the second click ourselves as well as accepting REAPER's
    // WM_LBUTTONDBLCLK: embedded views can receive two plain button-downs.
    // Any double-click anywhere on the strip asks the host to open the full
    // editor window in floating mode.
    if (msg == reaper::WM_LBUTTONDOWN || msg == reaper::WM_LBUTTONDBLCLK) {
      const auto now = std::chrono::steady_clock::now();
      const bool dblMsg = msg == reaper::WM_LBUTTONDBLCLK;
      const bool second =
          !dblMsg && lastDownValid_ &&
          now - lastDownTime_ < std::chrono::milliseconds(500) &&
          std::fabs(mx - lastDownX_) <= 7.0 &&
          std::fabs(my - lastDownY_) <= 7.0;
      lastDownTime_ = now;
      lastDownX_ = mx;
      lastDownY_ = my;
      lastDownValid_ = true;
      if (dblMsg || second) {
        openRequested_ = true;
        dragParam_ = -1;
        dragCell_ = -1;
        dragFader_ = false;
        scrollDrag_ = false;
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
    }

    if (msg == reaper::WM_MOUSEMOVE) {
      if (scrollDrag_) {
        const embed::Rect t = scrollTrack();
        const double span = std::max(12.0, t.h * 0.80);
        scrollY_ = std::max(
            0.0, std::min(maxScroll(),
                          scrollDragStartScroll_ +
                              (my - scrollDragStartY_) * maxScroll() / span));
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
      if (dragParam_ < 0 || dragCell_ < 0 ||
          dragCell_ >= static_cast<int>(cellsLayout_.cells.size())) {
        return 0;
      }
      updateDrag(shared, my + scrollY_);
      return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
    }
    if (msg == reaper::WM_LBUTTONDOWN || msg == reaper::WM_LBUTTONDBLCLK) {
      if (scrollNeeded()) {
        const embed::Rect t = scrollTrack();
        const embed::Rect th = scrollThumb();
        if (my >= t.y && my <= t.y + t.h && mx >= t.x - 3.0 &&
            mx <= viewW_) {
          if (my >= th.y && my <= th.y + th.h) {
            scrollDrag_ = true;
            scrollDragStartY_ = my;
            scrollDragStartScroll_ = scrollY_;
          } else {
            const double travel = std::max(1.0, t.h - th.h);
            const double f = clamp01((my - t.y - th.h * 0.5) / travel);
            scrollY_ = f * maxScroll();
          }
          return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
        }
      }
      const bool handled = mouseDown(shared, mx, my + scrollY_);
      return handled ? static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE)
                     : 0;
    }
    if (msg == reaper::WM_LBUTTONUP) {
      if (scrollDrag_ || dragParam_ >= 0) {
        scrollDrag_ = false;
        dragParam_ = -1;
        dragCell_ = -1;
        dragFader_ = false;
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
      return 0;
    }
    if (msg == reaper::WM_MOUSEWHEEL) {
      const double steps = info->mousewheel_amt / 120.0;
      if (steps == 0.0) {
        return 0;
      }
      return wheel(shared, mx, my + scrollY_, steps)
                 ? static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE)
                 : 0;
    }
    return 0;
  }

  bool mouseDown(Shared& shared, double x, double y) {
    const auto& L = cellsLayout_;
    if (pointIn(L.powerRect, x, y)) {
      shared.set(P_POWER, shared.get(P_POWER) > 0.5 ? 0.0 : 1.0);
      return true;
    }
    for (int i = static_cast<int>(L.cells.size()) - 1; i >= 0; --i) {
      const Cell& c = L.cells[static_cast<size_t>(i)];
      if (!cellContains(c, x, y)) {
        continue;
      }
      if (c.kind == Kind::Readout) {
        continue;
      }
      if (c.kind == Kind::Pill) {
        if (c.value >= 0) {
          const ParamSpec& spec = kParamSpecs[c.param];
          const double v = spec.min + c.value;
          shared.set(c.param, v);
          if (c.param == P_DRUM) {
            const int drum = static_cast<int>(std::lround(v));
            applyDrumDefaults(shared, drum);
          }
        } else if (isToggleParam(c.param)) {
          shared.set(c.param, shared.get(c.param) > 0.5 ? 0.0 : 1.0);
        } else {
          cycleParam(shared, c.param, 1);
        }
        return true;
      }
      // Knob and fader.  Embedded mode has no per-control double-click reset:
      // a double-click anywhere on the strip opens the floating editor.
      dragParam_ = static_cast<int>(c.param);
      dragCell_ = i;
      dragFader_ = c.kind == Kind::Fader;
      dragStartY_ = y;
      dragStartValue_ = shared.get(c.param);
      if (dragFader_) {
        const ParamSpec& fs = kParamSpecs[c.param];
        shared.set(c.param,
                   fs.min + faderValueAt(c, y) * (fs.max - fs.min));
      }
      return true;
    }
    return false;
  }

  void updateDrag(Shared& shared, double y) {
    if (dragCell_ < 0 ||
        dragCell_ >= static_cast<int>(cellsLayout_.cells.size())) {
      return;
    }
    const Cell& c = cellsLayout_.cells[static_cast<size_t>(dragCell_)];
    if (dragFader_) {
      const ParamSpec& fs = kParamSpecs[c.param];
      shared.set(c.param,
                 fs.min + faderValueAt(c, y) * (fs.max - fs.min));
      return;
    }
    const ParamSpec& spec = kParamSpecs[c.param];
    const double perPixel =
        spec.stepped ? 1.0 / 18.0 : (spec.max - spec.min) / 200.0;
    const double v = dragStartValue_ + (dragStartY_ - y) * perPixel;
    shared.set(c.param, v);
  }

  bool wheel(Shared& shared, double x, double y, double steps) {
    // In the narrow single-column strip the wheel scrolls the virtual strip
    // everywhere (so a tiny slot is always navigable).  Knobs are dragged.
    // In the wider grid strip the wheel still nudges knobs; outside knobs and
    // over the scrollbar it scrolls.
    if (scrollNeeded() &&
        (cellsLayout_.listMode || x >= scrollTrack().x - 3.0)) {
      const double before = scrollY_;
      const double step = clampRange(viewH_ * 0.20, 24.0, 72.0);
      scrollY_ =
          std::max(0.0, std::min(maxScroll(), scrollY_ - steps * step));
      return scrollY_ != before;
    }
    for (const Cell& c : cellsLayout_.cells) {
      if (c.kind == Kind::Pill || c.kind == Kind::Readout ||
          !cellContains(c, x, y)) {
        continue;
      }
      const ParamSpec& spec = kParamSpecs[c.param];
      if (spec.stepped) {
        shared.set(c.param,
                   shared.get(c.param) - (steps > 0.0 ? 1.0 : -1.0));
      } else {
        shared.set(c.param,
                   shared.get(c.param) -
                       steps * (spec.max - spec.min) * 0.01);
      }
      return true;
    }
    if (scrollNeeded()) {
      const double before = scrollY_;
      const double step = clampRange(viewH_ * 0.12, 24.0, 64.0);
      scrollY_ =
          std::max(0.0, std::min(maxScroll(), scrollY_ - steps * step));
      return scrollY_ != before;
    }
    return false;
  }

  void cycleParam(Shared& shared, uint32_t param, int dir) {
    const ParamSpec& spec = kParamSpecs[param];
    double lo = spec.min;
    double hi = spec.max;
    if (spec.labels.count > 0) {
      hi = spec.min + spec.labels.count - 1;
    }
    const int steps = std::max(1, static_cast<int>(std::lround(hi - lo)) + 1);
    int cur = std::clamp(
        static_cast<int>(std::lround(shared.get(param) - lo)), 0, steps - 1);
    cur += dir;
    if (cur >= steps) {
      cur = 0;
    } else if (cur < 0) {
      cur = steps - 1;
    }
    const double v = lo + cur;
    shared.set(param, v);
    if (param == P_DRUM) {
      applyDrumDefaults(shared, cur);
    }
  }

  static bool pointIn(const embed::Rect& r, double x, double y) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
  }

  embed::Layout cellsLayout_;
  std::string resourceDir_;
  void* ft_ = nullptr;
  void* ftFace_ = nullptr;
  cairo_font_face_t* font_ = nullptr;
  cairo_font_face_t* fallbackFont_ = nullptr;

  int dragParam_ = -1;
  int dragCell_ = -1;
  bool dragFader_ = false;
  double dragStartY_ = 0.0;
  double dragStartValue_ = 0.0;

  double viewW_ = 0.0;
  double viewH_ = 0.0;
  double scrollY_ = 0.0;
  bool scrollDrag_ = false;
  double scrollDragStartY_ = 0.0;
  double scrollDragStartScroll_ = 0.0;

  bool openRequested_ = false;
  bool lastDownValid_ = false;
  std::chrono::steady_clock::time_point lastDownTime_{};
  double lastDownX_ = 0.0;
  double lastDownY_ = 0.0;
  bool cacheValid_ = false;
  std::array<double, P_COUNT> cachedValues_{};

  float outL_ = -120.0f;
  float outR_ = -120.0f;
  float compGr_ = 0.0f;
  float limGr_ = 0.0f;
  float grDb_ = 0.0f;
  float detectorDb_ = -120.0f;
  float gate_ = 1.0f;
  bool ghostActive_ = false;
  float transientDb_ = 0.0f;
  bool clipActive_ = false;
  int sampleVoices_ = 0;
  bool sampleActive_ = false;
  int sampleZone_ = -1;
  int sampleZoneCount_ = 0;
  std::string sampleName_;
  float outPeakHold_ = -120.0f;

  float cachedOutL_ = -120.0f;
  float cachedOutR_ = -120.0f;
  float cachedCompGr_ = 0.0f;
  float cachedLimGr_ = 0.0f;
  float cachedGrDb_ = 0.0f;
  float cachedDetectorDb_ = -120.0f;
  float cachedGate_ = 1.0f;
  bool cachedGhostActive_ = false;
  float cachedTransientDb_ = 0.0f;
  bool cachedClipActive_ = false;
  int cachedSampleVoices_ = 0;
  bool cachedSampleActive_ = false;
  int cachedSampleZone_ = -1;
  int cachedSampleZoneCount_ = 0;
  std::string cachedSampleName_;
  float cachedOutPeakHold_ = -120.0f;
};

} // namespace drum
