// Drum Suite — headless REAPER embedded strip + CLAP extension tests.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <clap/all.h>
#include <dlfcn.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "clap/embedded_layout.hpp"
#include "clap/embedded_ui.hpp"
#include "clap/reaper_embed.hpp"
#include "params.hpp"
#include "value_text.hpp"

using namespace drum;

namespace {

int gFailures = 0;
void check(bool ok, const char* what) {
  std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) ++gFailures;
}

struct FakeBitmap : reaper::IBitmap {
  int w = 0;
  int h = 0;
  int span = 0;
  std::vector<unsigned int> bits;

  FakeBitmap(int W, int H)
      : w(W), h(H), span(W), bits(static_cast<size_t>(W) * H, 0u) {}
  unsigned int* getBits() override { return bits.data(); }
  int getWidth() override { return w; }
  int getHeight() override { return h; }
  int getRowSpan() override { return span; }
  bool isFlipped() override { return false; }
  bool resize(int nw, int nh) override {
    w = nw;
    h = nh;
    span = nw;
    bits.assign(static_cast<size_t>(nw) * nh, 0u);
    return true;
  }
  int nonzero() const {
    int n = 0;
    for (unsigned int v : bits) {
      if (v != 0u) ++n;
    }
    return n;
  }
};

reaper::DrawInfo makeInfo(int w, int h, int mx, int my, int flags = 0,
                          int wheel = 0) {
  reaper::DrawInfo info{};
  info.width = w;
  info.height = h;
  info.mouse_x = mx;
  info.mouse_y = my;
  info.flags = flags;
  info.mousewheel_amt = wheel;
  return info;
}

reaper::INT_PTR paint(EmbeddedPanel& panel, Shared& shared, FakeBitmap& bm,
                      int flags = 0) {
  reaper::DrawInfo info = makeInfo(bm.w, bm.h, 0, 0, flags);
  return panel.handle(shared, reaper::WM_PAINT, &bm, &info);
}

reaper::INT_PTR mouseMsg(EmbeddedPanel& panel, Shared& shared, int w, int h,
                         int msg, double x, double y, int wheel = 0) {
  reaper::DrawInfo info =
      makeInfo(w, h, static_cast<int>(std::lround(x)),
               static_cast<int>(std::lround(y)), 0, wheel);
  return panel.handle(shared, msg, nullptr, &info);
}

const embed::Cell* findKnob(const embed::Layout& L, uint32_t param) {
  for (const auto& c : L.cells) {
    if (c.kind == embed::Kind::Knob && c.param == param) return &c;
  }
  return nullptr;
}

const embed::Cell* findPill(const embed::Layout& L, uint32_t param,
                            int value = -2) {
  for (const auto& c : L.cells) {
    if (c.kind == embed::Kind::Pill && c.param == param &&
        (value == -2 || c.value == value)) {
      return &c;
    }
  }
  return nullptr;
}

bool rectsOverlap(double ax, double ay, double aw, double ah, double bx,
                  double by, double bw, double bh) {
  const double ox = std::min(ax + aw, bx + bw) - std::max(ax, bx);
  const double oy = std::min(ay + ah, by + bh) - std::max(ay, by);
  return ox > 0.05 && oy > 0.05;
}

void checkLayoutGeometry(double W, double H, const char* label) {
  const embed::Layout L = embed::buildLayout(W, H);
  char buf[160];
  std::snprintf(buf, sizeof(buf), "%s: width/mode", label);
  check(std::fabs(L.width - W) < 0.01 && L.height >= H - 0.01 &&
            L.listMode == (W < embed::kListThreshold),
        buf);

  std::snprintf(buf, sizeof(buf), "%s: 10 sections in signal order", label);
  static const char* kTitles[10] = {
      "DRUM PROFILE", "INPUT/GLOBAL", "BLEED OUT", "SAMPLE", "EQ",
      "COMP",         "DRIVE",        "CLIP",       "LIMIT",  "OUTPUT"};
  bool titlesOk = L.sections.size() == 10;
  for (size_t i = 0; titlesOk && i < L.sections.size(); ++i) {
    if (std::strcmp(L.sections[i].title, kTitles[i]) != 0) titlesOk = false;
  }
  check(titlesOk, buf);

  bool sectionsOk = true;
  for (const auto& s : L.sections) {
    if (s.x < -0.01 || s.y < -0.01 || s.w <= 0.0 || s.h <= 0.0 ||
        s.x + s.w > L.width + 0.01 || s.y + s.h > L.height + 0.01) {
      sectionsOk = false;
    }
  }
  for (size_t i = 0; i < L.sections.size(); ++i) {
    for (size_t j = i + 1; j < L.sections.size(); ++j) {
      const auto& a = L.sections[i];
      const auto& b = L.sections[j];
      if (rectsOverlap(a.x, a.y, a.w, a.h, b.x, b.y, b.w, b.h)) {
        sectionsOk = false;
      }
    }
  }
  std::snprintf(buf, sizeof(buf), "%s: sections in bounds, no overlap", label);
  check(sectionsOk, buf);

  bool cellsOk = true;
  for (const auto& c : L.cells) {
    if (c.w <= 0.0 || c.h <= 0.0 || c.x < -0.01 || c.y < -0.01 ||
        c.x + c.w > L.width + 0.01 || c.y + c.h > L.height + 0.01) {
      cellsOk = false;
    }
    bool inSection = false;
    for (const auto& s : L.sections) {
      if (c.x >= s.x - 0.01 && c.y >= s.y - 0.01 &&
          c.x + c.w <= s.x + s.w + 0.01 &&
          c.y + c.h <= s.y + s.h + 0.01) {
        inSection = true;
        break;
      }
    }
    if (!inSection) cellsOk = false;
  }
  for (size_t i = 0; i < L.cells.size(); ++i) {
    for (size_t j = i + 1; j < L.cells.size(); ++j) {
      const auto& a = L.cells[i];
      const auto& b = L.cells[j];
      if (rectsOverlap(a.x, a.y, a.w, a.h, b.x, b.y, b.w, b.h)) {
        cellsOk = false;
      }
    }
  }
  std::snprintf(buf, sizeof(buf), "%s: cells in bounds, no overlap", label);
  check(cellsOk, buf);
}

void testLayouts() {
  for (double W : {40.0, 60.0, 90.0, 120.0, 139.0, 140.0, 180.0, 240.0,
                   360.0}) {
    for (double H : {40.0, 120.0, 400.0, 900.0}) {
      char label[64];
      std::snprintf(label, sizeof(label), "layout %.0fx%.0f", W, H);
      checkLayoutGeometry(W, H, label);
    }
  }

  const embed::Layout listL = embed::buildLayout(100.0, 120.0);
  const embed::Layout gridL = embed::buildLayout(220.0, 120.0);
  check(listL.listMode && embed::scrollable(listL, 120.0),
        "narrow strip uses scrolling list mode");
  check(!gridL.listMode && embed::scrollable(gridL, 120.0),
        "wide strip uses scrolling 3-column grid");

  // Every non-power parameter is represented; power is the header button.
  std::set<uint32_t> seen;
  for (const auto& c : gridL.cells) {
    if (c.kind == embed::Kind::Readout) continue;
    seen.insert(c.param);
  }
  bool allParams = true;
  for (uint32_t p = 1; p < P_COUNT; ++p) {
    if (!seen.count(p)) {
      std::printf("  missing param %u (%s)\n", p, kParamSpecs[p].name);
      allParams = false;
    }
  }
  check(allParams, "grid presents all 65 params (power in header)");
  check(gridL.powerRect.w > 0.0 && gridL.powerRect.h > 0.0 &&
            gridL.powerRect.x >= 0.0 && gridL.powerRect.y >= 0.0,
        "header power control laid out");
  check(findPill(gridL, P_DRUM, 1) != nullptr,
        "drum profile uses direct-choice pills");
  check(findPill(gridL, P_COMP_MODEL, 2) != nullptr,
        "comp model uses direct-choice pills");
  check(findPill(gridL, P_SAMPLE_TRIGGER, 3) != nullptr,
        "sample trigger uses direct-choice pills");
}

void testPaintAndMeters() {
  Shared shared;
  EmbeddedPanel panel;
  FakeBitmap bm(110, 420);
  check(paint(panel, shared, bm) != 0 && bm.nonzero() > 0,
        "list paint produces pixels");
  check(panel.handle(shared, reaper::WM_PAINT, &bm,
                     nullptr) == 0,
        "paint with null DrawInfo is safe");

  // Optional repaint is skipped while nothing changed, then runs when meters
  // move (output L/R, comp GR, limiter GR, gate/ghost/clip LEDs).
  check(paint(panel, shared, bm, reaper::kDrawInfoPaintOptional) == 0,
        "optional paint skips unchanged frame");
  shared.outPeakLDb.store(-6.0f);
  check(paint(panel, shared, bm, reaper::kDrawInfoPaintOptional) != 0,
        "optional paint repaints on output L meter change");
  shared.outPeakRDb.store(-9.0f);
  check(paint(panel, shared, bm, reaper::kDrawInfoPaintOptional) != 0,
        "optional paint repaints on output R meter change");
  shared.compGrDb.store(4.0f);
  check(paint(panel, shared, bm, reaper::kDrawInfoPaintOptional) != 0,
        "optional paint repaints on compressor GR change");
  shared.limitGrDb.store(2.0f);
  check(paint(panel, shared, bm, reaper::kDrawInfoPaintOptional) != 0,
        "optional paint repaints on limiter GR change");
  shared.gate.store(0.0f);
  check(paint(panel, shared, bm, reaper::kDrawInfoPaintOptional) != 0,
        "optional paint repaints on gate status change");
  shared.ghostActive.store(true);
  check(paint(panel, shared, bm, reaper::kDrawInfoPaintOptional) != 0,
        "optional paint repaints on ghost status change");
  shared.clipActive.store(true);
  check(paint(panel, shared, bm, reaper::kDrawInfoPaintOptional) != 0,
        "optional paint repaints on clip status change");

  // Garbage sampleZone must not crash or read out of range.
  shared.sampleZone.store(std::numeric_limits<int>::max());
  shared.sampleZoneCount.store(-3);
  shared.sampleVoices.store(2);
  shared.sampleActive.store(true);
  auto sample = std::make_shared<SampleBuffer>();
  sample->name = "kick.wav";
  shared.setSample(sample);
  check(paint(panel, shared, bm) != 0 && bm.nonzero() > 0,
        "paint handles uninitialized/out-of-range sampleZone safely");

  FakeBitmap gbm(240, 600);
  check(paint(panel, shared, gbm) != 0 && gbm.nonzero() > 0,
        "grid paint produces pixels");

  // Accent colours follow the selected drum.
  const Rgb kick = embed_detail::accentForDrum(0);
  const Rgb snare = embed_detail::accentForDrum(1);
  check(std::fabs(kick.r - 0.64) < 1e-9 && std::fabs(kick.g - 0.36) < 1e-9 &&
            std::fabs(kick.b - 0.92) < 1e-9,
        "Kick accent RGB matches panel");
  check(std::fabs(snare.r - 0.92) < 1e-9 && std::fabs(snare.g - 0.22) < 1e-9 &&
            std::fabs(snare.b - 0.18) < 1e-9,
        "Snare accent RGB matches panel");
  Shared kickShared;
  Shared snareShared;
  snareShared.set(P_DRUM, 1.0);
  EmbeddedPanel p1;
  EmbeddedPanel p2;
  FakeBitmap b1(180, 500);
  FakeBitmap b2(180, 500);
  paint(p1, kickShared, b1);
  paint(p2, snareShared, b2);
  check(b1.bits != b2.bits, "paint output differs when drum accent changes");
}

void clickCell(EmbeddedPanel& panel, Shared& shared, int w, int h,
               const embed::Cell& c) {
  const double x = c.x + c.w * 0.5;
  const double y = c.y + c.h * 0.5;
  mouseMsg(panel, shared, w, h, reaper::WM_LBUTTONDOWN, x, y);
  mouseMsg(panel, shared, w, h, reaper::WM_LBUTTONUP, x, y);
}

void testInteraction() {
  const int W = 240;
  const int H = 3000;

  {
    Shared shared;
    EmbeddedPanel panel;
    FakeBitmap bm(W, H);
    paint(panel, shared, bm);
    const embed::Layout& L = panel.layout();
    const embed::Cell* snare = findPill(L, P_DRUM, 1);
    check(snare != nullptr, "Snare drum pill exists");
    if (snare) {
      clickCell(panel, shared, W, H, *snare);
      check(shared.get(P_DRUM) == 1.0, "drum pill selects Snare");
      check(std::fabs(shared.get(P_THRESHOLD) -
                      kProfiles[1].thresholdDb) < 1e-6 &&
                std::fabs(shared.get(P_DEBLEED) - kProfiles[1].deBleed) <
                    1e-6,
            "drum change invokes applyDrumDefaults");
      check(shared.isDirty(P_DRUM) && shared.isDirty(P_THRESHOLD),
            "drum change marks params dirty for host");
    }
    const embed::Cell* model = findPill(L, P_COMP_MODEL, 2);
    check(model != nullptr, "VCA comp model pill exists");
    if (model) {
      clickCell(panel, shared, W, H, *model);
      check(shared.get(P_COMP_MODEL) == 2.0,
            "comp model direct-choice pill selects VCA");
    }
  }

  {
    Shared shared;
    EmbeddedPanel panel;
    FakeBitmap bm(W, H);
    paint(panel, shared, bm);
    const embed::Layout& L = panel.layout();
    const embed::Cell* knob = findKnob(L, P_THRESHOLD);
    check(knob != nullptr, "Threshold knob exists");
    if (knob) {
      const double before = shared.get(P_THRESHOLD);
      const double x = knob->x + knob->w * 0.5;
      const double y = knob->y + knob->h * 0.5;
      mouseMsg(panel, shared, W, H, reaper::WM_LBUTTONDOWN, x, y);
      mouseMsg(panel, shared, W, H, reaper::WM_MOUSEMOVE, x, y - 20.0);
      mouseMsg(panel, shared, W, H, reaper::WM_LBUTTONUP, x, y - 20.0);
      check(shared.get(P_THRESHOLD) > before + 0.5,
            "dragging a knob changes its parameter");
      check(shared.isDirty(P_THRESHOLD), "knob drag marks param dirty");
      check(!panel.consumeOpenUi(), "knob drag does not open editor");
    }
  }

  {
    Shared shared;
    EmbeddedPanel panel;
    FakeBitmap bm(W, H);
    paint(panel, shared, bm);
    const embed::Layout& L = panel.layout();
    const embed::Cell* gate = findPill(L, P_GATE_ON);
    check(gate != nullptr, "Gate pill exists");
    if (gate) {
      clickCell(panel, shared, W, H, *gate);
      check(shared.get(P_GATE_ON) == 0.0, "pill toggles off");
      std::this_thread::sleep_for(std::chrono::milliseconds(520));
      clickCell(panel, shared, W, H, *gate);
      check(shared.get(P_GATE_ON) == 1.0, "pill toggles back on");
    }
    const embed::Cell* note = findPill(L, P_GHOST_NOTE);
    check(note != nullptr, "Ghost note cycling pill exists");
    if (note) {
      const double before = shared.get(P_GHOST_NOTE);
      std::this_thread::sleep_for(std::chrono::milliseconds(520));
      clickCell(panel, shared, W, H, *note);
      check(shared.get(P_GHOST_NOTE) == before + 1.0,
            "cycling pill advances numeric choice");
      check(embed_detail::pillLabel(*note, shared).find(
                formatParamValue(shared, P_GHOST_NOTE,
                                 shared.get(P_GHOST_NOTE))) !=
                std::string::npos,
            "cycling pill label uses value_text formatting");
    }
  }

  {
    // Wheel scrolls in list mode.
    Shared shared;
    EmbeddedPanel panel;
    FakeBitmap bm(100, 200);
    paint(panel, shared, bm);
    check(panel.scrollOffset() == 0.0, "list starts at top");
    const auto r1 =
        mouseMsg(panel, shared, 100, 200, reaper::WM_MOUSEWHEEL, 50, 100, -120);
    check(r1 != 0 && panel.scrollOffset() > 0.0,
          "wheel scrolls list mode strip");
    const double after = panel.scrollOffset();
    mouseMsg(panel, shared, 100, 200, reaper::WM_MOUSEWHEEL, 50, 100, 120);
    check(panel.scrollOffset() < after, "reverse wheel scrolls list back");
  }

  {
    // Wheel adjusts knobs in grid mode; scrollbar/outside area scrolls.
    Shared shared;
    EmbeddedPanel panel;
    FakeBitmap bm(W, H);
    paint(panel, shared, bm);
    const embed::Layout& L = panel.layout();
    const embed::Cell* knob = findKnob(L, P_COMP_THRESHOLD);
    check(knob != nullptr, "Comp threshold knob exists");
    if (knob) {
      const double before = shared.get(P_COMP_THRESHOLD);
      mouseMsg(panel, shared, W, H, reaper::WM_MOUSEWHEEL,
               knob->x + knob->w * 0.5, knob->y + knob->h * 0.5, 120);
      check(shared.get(P_COMP_THRESHOLD) < before,
            "wheel over grid knob adjusts parameter");
    }
    Shared scrollShared;
    EmbeddedPanel scrollPanel;
    FakeBitmap sbm(240, 300);
    paint(scrollPanel, scrollShared, sbm);
    const double trackX = 240.0 - std::clamp(240.0 * 0.10, 8.0, 12.0) - 2.0;
    mouseMsg(scrollPanel, scrollShared, 240, 300, reaper::WM_MOUSEWHEEL,
             trackX, 100, -120);
    check(scrollPanel.scrollOffset() > 0.0,
          "wheel over scrollbar scrolls grid strip");
  }

  {
    // Double click anywhere opens the floating editor.
    Shared shared;
    EmbeddedPanel panel;
    FakeBitmap bm(160, 500);
    paint(panel, shared, bm);
    check(!panel.consumeOpenUi(), "open request starts clear");
    mouseMsg(panel, shared, 160, 500, reaper::WM_LBUTTONDBLCLK, 80, 200);
    check(panel.consumeOpenUi(), "WM_LBUTTONDBLCLK requests floating editor");
    check(!panel.consumeOpenUi(), "open request is consumed once");
    std::this_thread::sleep_for(std::chrono::milliseconds(520));
    mouseMsg(panel, shared, 160, 500, reaper::WM_LBUTTONDOWN, 80, 200);
    mouseMsg(panel, shared, 160, 500, reaper::WM_LBUTTONDOWN, 80, 200);
    check(panel.consumeOpenUi(), "second rapid click requests floating editor");
  }

  {
    // Power button toggles and formatting follows value_text.hpp.
    Shared shared;
    EmbeddedPanel panel;
    FakeBitmap bm(W, H);
    paint(panel, shared, bm);
    const embed::Rect& pr = panel.layout().powerRect;
    mouseMsg(panel, shared, W, H, reaper::WM_LBUTTONDOWN,
             pr.x + pr.w * 0.5, pr.y + pr.h * 0.5);
    check(shared.get(P_POWER) == 0.0, "header power toggles");
    check(embed_detail::formatEmbeddedValue(shared, P_EQ_LOW, 0.5) ==
              formatParamValue(shared, P_EQ_LOW, 0.5),
          "embedded values use drum::formatParamValue");
    shared.set(P_SAMPLE_NOTE, 36.0);
    const embed::Cell* noteCell = findPill(panel.layout(), P_SAMPLE_NOTE);
    if (noteCell) {
      check(embed_detail::pillLabel(*noteCell, shared) == "NOTE C1",
            "sample note pill uses note-name formatting");
    } else {
      check(false, "sample note pill exists");
    }
  }
}

void testClap(const char* path) {
  if (!path || !*path) {
    check(false, "CLAP bundle path supplied");
    return;
  }
  void* lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
  if (!lib) {
    std::printf("dlopen error: %s\n", dlerror());
  }
  check(lib != nullptr, "dlopen built DrumSuite.clap");
  if (!lib) return;
  auto* entry =
      static_cast<const clap_plugin_entry_t*>(dlsym(lib, "clap_entry"));
  check(entry != nullptr && entry->init != nullptr &&
            entry->get_factory != nullptr,
        "clap_entry exported");
  if (!entry) {
    dlclose(lib);
    return;
  }
  check(entry->init(path), "clap_entry.init");
  const auto* factory = static_cast<const clap_plugin_factory_t*>(
      entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
  check(factory != nullptr && factory->create_plugin != nullptr,
        "CLAP plugin factory available");

  struct HostState {
    int processRequests = 0;
  } state;
  clap_host_t host{};
  host.clap_version = CLAP_VERSION;
  host.host_data = &state;
  host.name = "drum-embedded-test";
  host.vendor = "test";
  host.url = "https://example.invalid";
  host.version = "1";
  host.get_extension = [](const clap_host_t*, const char*) -> const void* {
    return nullptr;
  };
  host.request_restart = [](const clap_host_t*) {};
  host.request_process = [](const clap_host_t* h) {
    static_cast<HostState*>(h->host_data)->processRequests++;
  };
  host.request_callback = [](const clap_host_t*) {};

  clap_plugin_t* plugin = nullptr;
  if (factory) {
    plugin = const_cast<clap_plugin_t*>(factory->create_plugin(
        factory, &host, "com.tylorismusic.drumsuite"));
  }
  check(plugin != nullptr, "Drum Suite plugin created");
  if (!plugin) {
    entry->deinit();
    dlclose(lib);
    return;
  }
  check(plugin->init(plugin), "plugin init");
  auto* embed = static_cast<const reaper::EmbedUI*>(
      plugin->get_extension(plugin, reaper::kExtensionId));
  check(embed != nullptr && embed->inline_editor != nullptr,
        "cockos.reaper_embedui extension exposed");
  if (embed) {
    check(embed->inline_editor(plugin, reaper::WM_IS_SUPPORTED, nullptr,
                               nullptr) != 0,
          "WM_IS_SUPPORTED supported");
    check(embed->inline_editor(plugin, reaper::WM_NOBORDER, nullptr,
                               nullptr) != 0,
          "WM_NOBORDER accepted");
    reaper::SizeHints hints{};
    hints.flags = 2;  // MCP
    check(embed->inline_editor(plugin, reaper::WM_GETMINMAXINFO, nullptr,
                               &hints) != 0 &&
              hints.min_width > 0 && hints.max_width >= hints.min_width &&
              hints.min_height > 0 && hints.max_height >= hints.min_height &&
              hints.preferred_aspect > 0,
          "WM_GETMINMAXINFO returns usable strip hints");

    FakeBitmap bm(160, 480);
    reaper::DrawInfo info = makeInfo(160, 480, 0, 0);
    check(embed->inline_editor(plugin, reaper::WM_PAINT, &bm, &info) != 0 &&
              bm.nonzero() > 0,
          "WM_PAINT renders embedded strip pixels");
    FakeBitmap lbm(100, 320);
    reaper::DrawInfo linfo = makeInfo(100, 320, 0, 0);
    check(embed->inline_editor(plugin, reaper::WM_PAINT, &lbm, &linfo) != 0 &&
              lbm.nonzero() > 0,
          "WM_PAINT renders list mode pixels");
  }
  plugin->destroy(plugin);
  entry->deinit();
  dlclose(lib);
}

} // namespace

int main(int argc, char** argv) {
  testLayouts();
  testPaintAndMeters();
  testInteraction();
  if (argc > 1) {
    testClap(argv[1]);
  }
  std::printf("%d failure(s)\n", gFailures);
  return gFailures == 0 ? 0 : 1;
}
