#include "geometry.hpp"

#include "../webcore/rules.hpp"

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;
    const RetrowaveImage& img() { return retrowaveConfig().image; }
    QPointF at(double x, double y) { return QPointF(round2(x), round2(y)); }
  }  // namespace

  // neonLight.js hash(i + 1, salt): fract(sin(a·127.1 + b·311.7)·43758.5453).
  double rwNoise(int i, double salt) {
    const double s = std::sin((i + 1) * 127.1 + salt * 311.7) * 43758.5453;
    return s - std::floor(s);
  }

  double rwHorizonY(double h) { return round2(h * img().horizonShare); }

  QVector<RwStar> rwStars(double w, double h) {
    const RetrowaveImage& m = img();
    QVector<RwStar> out;
    for (int i = 0; i < m.starCount; ++i)
      out.push_back({round2(rwNoise(i, m.starSeed) * w), round2(rwNoise(i, m.starSeed + 1) * h * m.starMaxShare),
                     round2(0.4 + rwNoise(i, m.starSeed + 2) * 1.2), round2(0.25 + rwNoise(i, m.starSeed + 3) * 0.75)});
    return out;
  }

  RwSun rwSun(double w, double h) { return {round2(w * img().sunCx), round2(h * img().sunCy), round2(h * img().sunR)}; }

  QVector<RwBand> rwSunBands(double w, double h) {
    const RetrowaveImage& m = img();
    const RwSun s = rwSun(w, h);
    const double top = s.cy - s.r + 2 * s.r * m.bandFromShare, span = s.cy + s.r - top;
    QVector<RwBand> out;
    for (int i = 0; i < m.sunBands; ++i) {
      const double t = m.sunBands > 1 ? double(i) / (m.sunBands - 1) : 0;
      const double thick = h * (m.bandMinShare + (m.bandMaxShare - m.bandMinShare) * t);
      out.push_back({round2(top + span * ((i + 0.5) / m.sunBands) - thick / 2), round2(thick)});
    }
    return out;
  }

  RwWire rwRidgeWire(const QVector<QPointF>& ridge, double w, double h) {
    RwWire out;
    for (const QPointF& p : ridge) out.peaks.push_back(at(p.x() * w, p.y() * h));
    if (out.peaks.isEmpty()) return out;
    out.base = std::max({out.peaks.front().y(), out.peaks.back().y(), rwHorizonY(h)});
    out.outline.push_back(QPointF(out.peaks.front().x(), out.base));
    out.outline += out.peaks;
    out.outline.push_back(QPointF(out.peaks.back().x(), out.base));
    for (qsizetype i = 0; i < out.peaks.size(); ++i) {
      const QPointF p = out.peaks[i];
      if (p.y() < out.base) out.wires.push_back({p, QPointF(p.x(), out.base)});
      if (!i) continue;
      const QPointF prev = out.peaks[i - 1];
      out.wires.push_back({p, QPointF(prev.x(), out.base)});
      out.wires.push_back({prev, QPointF(round2((p.x() + prev.x()) / 2), out.base)});
    }
    return out;
  }

  RwPalmShape rwPalm(const RwPalm& palm, double w, double h) {
    const RetrowaveImage& m = img();
    const QPointF foot(palm.xShare * w, palm.yShare * h);
    const double tall = h * palm.hShare;
    const QPointF crown(foot.x() + palm.lean * w, foot.y() - tall);
    RwPalmShape out;
    for (int i = 0; i < 7; ++i) {
      const double t = i / 6.0;
      out.trunk.push_back(at(foot.x() + (crown.x() - foot.x()) * t * t, foot.y() - tall * t));
    }
    const double reach = w * m.frondShare;
    for (int f = 0; f < m.fronds; ++f) {
      const double ang = PI * (1.08 + (0.84 * f) / (m.fronds - 1));
      QVector<QPointF> leaf;
      for (int i = 0; i < 7; ++i) {
        const double t = i / 6.0;
        leaf.push_back(at(crown.x() + std::cos(ang) * reach * t,
                          crown.y() + std::sin(ang) * reach * 0.5 * t + reach * 0.55 * t * t));
      }
      out.leaves.push_back(leaf);
    }
    out.crown = at(crown.x(), crown.y());
    return out;
  }

  RwFloor rwFloor(double w, double h) {
    const RetrowaveImage& m = img();
    const double top = rwHorizonY(h), depth = h - top, vx = w / 2, mid = m.cols / 2.0;
    RwFloor out;
    for (int i = 0; i < m.rows; ++i) out.ys.push_back(round2(top + depth * std::pow(double(i + 1) / m.rows, 2)));
    for (int i = 0; i <= m.cols; ++i)
      out.rays.push_back({vx, top, round2(-w + (3 * w * i) / m.cols), h, std::abs(i - mid) <= m.centerRays / 2.0});
    return out;
  }

  QVector<QVector<QPointF>> rwTriangles(double w, double h) {
    QVector<QVector<QPointF>> out;
    for (const QVector<QPointF>& tri : img().triangles) {
      QVector<QPointF> pts;
      for (const QPointF& p : tri) pts.push_back(at(p.x() * w, p.y() * h));
      out.push_back(pts);
    }
    return out;
  }

  QVector<WordLine> retrowaveWordLines(int w, int h) { return wordLinesOf(w, h, webcoreWordGlyphs(), retrowaveConfig().word); }

}  // namespace stencil::support
