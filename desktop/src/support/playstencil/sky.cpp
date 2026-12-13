#include "sky.hpp"

#include "wave.hpp"
#include "../cssShadow/box.hpp"

#include <QImage>
#include <QLinearGradient>
#include <QPainterPath>
#include <QRadialGradient>

#include <algorithm>
#include <cmath>
#include <optional>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;

    // The sky over a window: the still wash painted once a size and retint, and the frame laid over it, whose wave rows are
    // put back from the wash and redrawn once a beat; every widget the beat repaints copies its part, opaque.
    struct SkyFrame {
      QSize size; QRgb key[6] = {}; bool dark = false, light = true; qreal dpr = 1;
      QImage wash, frame;
      qint64 ms = -1;
      QRect band;   // the rows the wave stands on in `frame`, logical px
    };
    std::optional<SkyFrame>& skySlot() {
      static std::optional<SkyFrame> sky;
      return sky;
    }

    void paintWash(QPainter& p, const QRect& area, const PsTokens& t) {
      QLinearGradient wash = cssLinear(area, 172);
      wash.setColorAt(0, t.hi), wash.setColorAt(0.42, t.mid), wash.setColorAt(0.78, t.lo), wash.setColorAt(1, t.deep);
      p.fillRect(area, wash);
      const double w = area.width(), h = area.height();
      const QPointF o = area.topLeft();
      if (t.dark) {   // the dark face: a faint light at its head, a vignette round it
        cssEllipse(p, area, o + QPointF(w * 0.2, 0), w * 0.7, h * 0.55, QColor(255, 255, 255, 20), 0, QColor(255, 255, 255, 0), 0.7);
        cssEllipse(p, area, o + QPointF(w / 2, h / 2), w / 2 * std::sqrt(2.0), h / 2 * std::sqrt(2.0), QColor(0, 0, 0, 0), 0.55,
                   QColor(0, 0, 0, 115), 1);
      } else {
        cssEllipse(p, area, o + QPointF(w * 0.85, 0), w * 0.7, h * 0.55, QColor(255, 255, 255, 61), 0, QColor(255, 255, 255, 0), 0.7);
        cssEllipse(p, area, o + QPointF(w * 0.1, h), w * 0.8, h * 0.6, QColor(0, 0, 0, 41), 0, QColor(0, 0, 0, 0), 0.7);
      }
    }

    QRect logicalToDevice(const QRect& r, qreal dpr) {
      return QRect(QPoint(int(std::floor(r.left() * dpr)), int(std::floor(r.top() * dpr))),
                   QPoint(int(std::ceil((r.right() + 1) * dpr)) - 1, int(std::ceil((r.bottom() + 1) * dpr)) - 1));
    }

    void beat(SkyFrame& sky, qint64 ms, const PsTokens& t) {
      const PsWaveSpec& spec = playStencilConfig().wave;
      static const QVector<PsSparkleSeed> seeds = psSparkleSeeds(spec.sparkles);
      const QRect band = playStencilWaveBand(sky.size, ms / 1000.0) & QRect(QPoint(), sky.size);
      sky.frame.setDevicePixelRatio(1);   // composed in device pixels; unshared here, so neither change copies it
      QPainter p(&sky.frame);
      p.setCompositionMode(QPainter::CompositionMode_Source);
      const QRect back = logicalToDevice(sky.band | band, sky.dpr) & sky.frame.rect();
      p.drawImage(back.topLeft(), sky.wash, back);
      if (!band.isEmpty()) {
        // At the device's own ratio, not the browser's dprMax: a scaled blit of the layer costs more than its hairlines.
        const QRect px = logicalToDevice(band, sky.dpr) & sky.frame.rect();
        QImage layer(px.size(), QImage::Format_ARGB32_Premultiplied);
        layer.fill(Qt::transparent);
        {
          QPainter lp(&layer);
          lp.translate(-px.topLeft());
          lp.scale(sky.dpr, sky.dpr);
          paintPlayStencilWave(lp, seeds, t.wave, ms / 1000.0, sky.size.width(), sky.size.height(), spec, t.light);
        }
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        p.drawImage(px.topLeft(), layer);
      }
      p.end();
      sky.frame.setDevicePixelRatio(sky.dpr);
      sky.ms = ms;
      sky.band = band;
    }

    const QImage& skyOf(const QSize& size, qint64 ms, const PsTokens& t, qreal dpr) {
      std::optional<SkyFrame>& slot = skySlot();
      const QRgb key[6] = {t.hi.rgba(), t.mid.rgba(), t.lo.rgba(), t.deep.rgba(), t.wave.rgba(), 0};
      if (!slot || slot->size != size || !std::equal(key, key + 6, slot->key) || slot->dark != t.dark || slot->light != t.light ||
          slot->dpr != dpr) {
        SkyFrame sky{size, {key[0], key[1], key[2], key[3], key[4], key[5]}, t.dark, t.light, dpr, {}, {}, -1, {}};
        sky.wash = QImage(size * dpr, QImage::Format_RGB32);   // device pixels: the beat composes at ratio 1
        {
          QPainter p(&sky.wash);
          p.scale(dpr, dpr);
          paintWash(p, QRect(QPoint(), size), t);
        }
        sky.frame = sky.wash.copy();
        sky.frame.setDevicePixelRatio(dpr);
        slot = std::move(sky);
      }
      if (slot->ms != ms) beat(*slot, ms, t);
      return slot->frame;
    }
  }  // namespace

  QLinearGradient cssLinear(const QRectF& r, double deg) {
    const double a = deg * PI / 180, dx = std::sin(a), dy = -std::cos(a);
    const double half = (std::abs(r.width() * dx) + std::abs(r.height() * dy)) / 2;
    const QPointF c = r.center();
    return QLinearGradient(c - QPointF(dx, dy) * half, c + QPointF(dx, dy) * half);
  }

  void cssEllipse(QPainter& p, const QRect& clip, const QPointF& c, double rx, double ry, const QColor& inner, double from,
                  const QColor& outer, double to) {
    if (rx < 1 || ry < 1) return;
    QRadialGradient g(QPointF(0, 0), 1);
    g.setColorAt(0, inner);
    g.setColorAt(from, inner);
    g.setColorAt(to, outer);
    g.setColorAt(1, outer);
    QBrush brush(g);
    brush.setTransform(QTransform::fromScale(rx, ry) * QTransform::fromTranslate(c.x(), c.y()));
    p.fillRect(clip, brush);
  }

  void paintPlayStencilSky(QPainter& p, const QRect& area, const QRect& clip, const PsTokens& t, qint64 ms, qreal dpr) {
    p.save();
    p.setClipRect(clip, Qt::IntersectClip);
    p.drawImage(area.topLeft(), skyOf(area.size(), ms, t, dpr));   // the kept frame itself, at its screen's ratio
    p.restore();
  }

  QRect playStencilWaveBand(const QSize& area, double t) {
    const PsWaveSpec& spec = playStencilConfig().wave;
    const int steps = std::max(8, spec.steps / 4);
    double top = 1, foot = 0;
    for (int i = 0; i < spec.ribbons.size(); ++i) {
      const PsRibbon& r = spec.ribbons[i];
      for (int n = 0; n <= steps; ++n) {
        const double u = double(n) / steps, c = psCentreAt(r, u, t);
        double reach = std::max(psSpreadAt(r, u, t), r.glowWidthShare / 2);
        if (i == 0) reach = std::max(reach, spec.sparkles.spreadShare);
        top = std::min(top, c - reach), foot = std::max(foot, c + reach);
      }
    }
    if (top >= foot) return QRect();
    const int pad = 12;   // the curve between samples, round caps, the sparkles' halo
    const int y = int(std::floor(top * area.height())) - pad;
    return QRect(0, y, area.width(), int(std::ceil(foot * area.height())) + pad - y);
  }

  void paintPlayStencilGlass(QPainter& p, const QRect& box, const PsTokens& t) {
    if (box.width() < 3 || box.height() < 3) return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    // --ps-shadow: 0 10px 28px rgba(0,0,0,.22), the dark face's .55, the pale light face's 0 8px 24px rgba(30,34,42,.13).
    const bool paleLight = t.pale && !t.dark;
    paintCssShadow(p, box, {QPointF(0, paleLight ? 8 : 10), paleLight ? 24.0 : 28.0, 0,
                            paleLight ? QColor(30, 34, 42, 33) : QColor(0, 0, 0, t.dark ? 140 : 56), 12});
    QPainterPath body;
    body.addRoundedRect(QRectF(box).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
    QLinearGradient glass(box.topLeft(), box.bottomLeft());
    glass.setColorAt(0, t.glassTop), glass.setColorAt(1, t.glassFoot);
    p.fillPath(body, glass);
    p.setClipPath(body);
    p.fillRect(QRectF(box.left() + 6, box.top() + 1, box.width() - 12, 1), t.rim);   // --ps-rim: inset 0 1px 0
    p.setClipping(false);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(t.rule, 1));
    p.drawPath(body);
    p.restore();
  }

  int playStencilWaveCount() { return skySlot() ? 1 : 0; }
  void releasePlayStencilWave() { skySlot().reset(); }

}  // namespace stencil::support
