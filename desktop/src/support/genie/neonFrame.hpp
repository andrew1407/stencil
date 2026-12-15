#pragma once
// One frame of Neon's light over `area` (logical coordinates): the two buffers cut into BANDS rows, each band
// painted on the thread pool, cleared only where it was lit last frame, and only lit bands laid over the window.
// A full-window frame cost 11 ms at 2x on one thread, most of it rows with no light. Header-only; GUI thread only.
// Browser twin: genie/neon.js (canvas).
#include "../rowWork.hpp"
#include "neonLight.hpp"

#include <QImage>
#include <QPainter>
#include <QRegion>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <vector>

namespace stencil::support::genie::light {

  inline constexpr double CORE_SCALE = 1.0;
  inline constexpr double GLOW_SCALE = 0.5;
  // Past this area (logical px²) — a whole window's theme change — both buffers drop to these: the light it carries
  // is wide and soft.
  inline constexpr double LARGE_AREA_PX = 1.0e6;
  inline constexpr double LARGE_CORE_SCALE = 0.75;
  inline constexpr double LARGE_GLOW_SCALE = 0.35;
  // Bands, handed to the workers STRIDE apart: the light crowds round the opener, and neighbouring bands on one
  // worker left it with most of a frame (STRIDE is coprime with BANDS, so every band is painted once).
  inline constexpr int BANDS = 48;
  inline constexpr int STRIDE = 11;

  // The two buffers a painter keeps between its frames: one pair per flight or swap, freed with it, so two flights of
  // different sizes never take each other's (each would reallocate both a frame).
  struct Buffers {
    struct Layer { QImage image; std::array<bool, BANDS> lit{}; };
    Layer layers[2];
    // The moment and area the buffers hold: a repaint of the same moment (a widget under it updating) lays them
    // over again rather than lighting them anew.
    double stamp = -1;
    QRectF stampArea;
    std::vector<quint32> columns;   // litColumns' scratch, kept so a frame allocates none
  };

  class Frame {
   public:
    Frame(const QRectF& area, Buffers& buffers)
        : area(area), buffers(buffers), large(area.width() * area.height() > LARGE_AREA_PX),
          scales{large ? LARGE_CORE_SCALE : CORE_SCALE, large ? LARGE_GLOW_SCALE : GLOW_SCALE} {
      for (int k = 0; k < 2; ++k) ready(k);
    }

    // `draw` runs once per band, possibly off the GUI thread: it may touch only its Light.
    void paint(const std::function<void(Light&)>& draw) {
      uchar* bits[2] = {layer(0).image.bits(), layer(1).image.bits()};   // detached here, never on a worker
      forEachSlice(BANDS, 1, [&](int b0, int b1) {
        for (int i = b0; i < b1; ++i) paintBand(i * STRIDE % BANDS, bits, draw);
      });
    }

    // Lays the lit bands over `window`, which is in the same logical coordinates as `area`.
    void finish(QPainter& window) {
      window.save();
      // Laid over, never added: the light adds up inside its buffers, but added to a light theme it washed out
      // white (user report); the browser's canvas is likewise a layer of its own over the page.
      window.setCompositionMode(QPainter::CompositionMode_SourceOver);
      // Unantialiased and smooth, a stretch takes Qt's threaded span path: a dialog's light stretched 2x costs
      // 0.7 ms against 2.5 nearest (Qt 6.12), which held a flight at half rate. Its partly covered far edge is clipped off.
      window.setRenderHint(QPainter::Antialiasing, false);
      window.setRenderHint(QPainter::SmoothPixmapTransform, true);
      window.setClipRect(area.toAlignedRect(), Qt::IntersectClip);
      for (int k : {1, 0}) {
        const QRectF whole(area.topLeft(), QSizeF(layer(k).image.size()) / scales[k]);
        // A run of lit bands under one rect clip: a region clip took the stretch off Qt's threaded path.
        for (int b = 0; b < BANDS; ++b) {
          if (!layer(k).lit[size_t(b)]) continue;
          int e = b;
          while (e + 1 < BANDS && layer(k).lit[size_t(e + 1)]) ++e;
          // Only the columns holding light: the rim lights every band at both window edges, and the dark width between
          // them, stretched too, cost a theme swap most of its frame at 2x.
          const QRectF rows = bandRect(k, b).united(bandRect(k, e));
          for (const auto& [x0, x1] : litColumns(k, rowOf(k, b), rowOf(k, e + 1))) {
            window.save();
            window.setClipRect(QRectF(area.left() + x0 / scales[k], rows.top(), (x1 - x0) / scales[k], rows.height()).toAlignedRect(),
                               Qt::IntersectClip);
            window.drawImage(whole, layer(k).image);
            window.restore();
          }
          b = e;
        }
      }
      window.restore();
    }

   private:
    using Layer = Buffers::Layer;
    // The column runs of rows [r0, r1) holding any light, padded a pixel and joined across gaps under GAP (buffer px).
    std::vector<std::pair<int, int>> litColumns(int k, int r0, int r1) const {
      const QImage& img = layer(k).image;
      const int w = img.width();
      std::vector<quint32>& any = buffers.columns;
      any.assign(size_t(w), 0);
      for (int y = r0; y < r1; ++y) {
        const quint32* row = reinterpret_cast<const quint32*>(img.constScanLine(y));
        for (int x = 0; x < w; ++x) any[size_t(x)] |= row[x];
      }
      constexpr int GAP = 24;
      std::vector<std::pair<int, int>> runs;
      for (int x = 0; x < w; ++x) {
        if (!any[size_t(x)]) continue;
        const int from = std::max(0, x - 1);
        while (x + 1 < w && any[size_t(x + 1)]) ++x;
        const int to = std::min(w, x + 2);
        if (!runs.empty() && from - runs.back().second <= GAP) runs.back().second = to;
        else runs.emplace_back(from, to);
      }
      return runs;
    }
    Layer& layer(int k) const { return buffers.layers[k]; }

    void ready(int k) {
      const double s = scales[k];
      const QSize px(int(std::ceil(area.width() * s)) + 1, int(std::ceil(area.height() * s)) + 1);
      Layer& l = layer(k);
      if (l.image.size() == px) return;
      l.image = QImage(px, QImage::Format_ARGB32_Premultiplied);
      l.image.fill(Qt::transparent);
      l.lit.fill(false);
    }
    int rowOf(int k, int b) const { return int(std::lround(double(b) * layer(k).image.height() / BANDS)); }
    // A band's rows in logical coordinates.
    QRectF bandRect(int k, int b) const {
      const double s = scales[k], top = rowOf(k, b) / s, bottom = rowOf(k, b + 1) / s;
      return QRectF(area.left(), area.top() + top, layer(k).image.width() / s, bottom - top);
    }

    void paintBand(int b, uchar* const bits[2], const std::function<void(Light&)>& draw) {
      QImage slice[2];
      for (int k = 0; k < 2; ++k) {
        Layer& l = layer(k);
        const int r0 = rowOf(k, b), r1 = rowOf(k, b + 1);
        const qsizetype bpl = l.image.bytesPerLine();
        if (l.lit[size_t(b)]) std::memset(bits[k] + r0 * bpl, 0, size_t((r1 - r0) * bpl));
        slice[k] = QImage(bits[k] + r0 * bpl, l.image.width(), r1 - r0, bpl, QImage::Format_ARGB32_Premultiplied);
      }
      QPainter core, glow;
      for (auto [p, k] : {std::pair<QPainter*, int>{&core, 0}, {&glow, 1}}) {
        if (slice[k].isNull()) continue;
        p->begin(&slice[k]);
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setCompositionMode(QPainter::CompositionMode_Plus);
        p->translate(0, -rowOf(k, b));
        p->scale(scales[k], scales[k]);
        p->translate(-area.topLeft());
      }
      Light light{core, glow, slice[0].isNull() ? QRectF() : bandRect(0, b), slice[1].isNull() ? QRectF() : bandRect(1, b)};
      if (core.isActive() || glow.isActive()) draw(light);
      core.end();
      glow.end();
      layer(0).lit[size_t(b)] = light.coreLit;
      layer(1).lit[size_t(b)] = light.glowLit;
    }

    QRectF area;
    Buffers& buffers;
    bool large;
    std::array<double, 2> scales;
  };

}  // namespace stencil::support::genie::light
