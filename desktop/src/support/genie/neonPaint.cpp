#include "neonPaint.hpp"
#include "neonFrame.hpp"

#include <algorithm>
#include <vector>

namespace stencil::support::genie {

  namespace {
    constexpr int BEAMS = 26;
    constexpr int SPARKS = 3;
    constexpr int TRACERS = 4;
    constexpr double TRACER_FAN_PX = 5.0;
    constexpr double ZAG_PX = 7.0;
    constexpr int FLICKER_STEPS = 48;
    using light::Light;
    using light::Polyline;
    using light::ease;
    using light::hash;

    QPointF lerp(const QPointF& a, const QPointF& b, double t) { return a + (b - a) * t; }

    // A frame's light, worked out once and replayed into every band (neonFrame.hpp): a band only strokes and stamps.
    struct Beam { QPointF s, h; QColor c; double tailA, headA, wide, mid, thin; };
    struct Flare { QPointF at; QColor c; double size, alpha; };
    struct Glow { Polyline pts; double alpha, width; };
    struct Scene {
      std::vector<Beam> beams;
      std::vector<Flare> flares;
      std::vector<Glow> glows;
      Polyline tubeA, tubeB;
      double tubeFade = 0;
    };

    void addBeams(Scene& sc, const QVector<QPointF>& rim, const QVector<double>& lens, const QPointF& origin,
                  const NeonLook& look, double reveal) {
      const double total = lens.back(), fade = 1 - ease((reveal - NEON_BEAMS.fade) / 0.3);
      if (fade <= 0) return;
      for (int i = 0; i < BEAMS; ++i) {
        const double h = ease((reveal - NEON_BEAMS.from - i * NEON_BEAMS.stagger) / NEON_BEAMS.span);
        if (h <= 0) continue;
        const QPointF t = rimPoint(rim, lens, (i + 0.5) / BEAMS * total);
        const QPointF head = lerp(origin, t, h), tail = lerp(origin, t, std::max(0.0, h - 0.6));
        const QColor& c = look.colors[size_t(i) % look.colors.size()];
        const double thick = i % 3 == 0 ? 2.2 : 1.0;
        sc.beams.push_back({tail, head, c, 0, fade, thick * 6, thick * 2.2, thick});
        if (h >= 1) { sc.flares.push_back({t, c, 5 + 3 * thick, fade * 0.8}); continue; }
        sc.flares.push_back({head, c, 6 + 6 * thick, fade});
        const double len = std::max(1.0, std::hypot(t.x() - origin.x(), t.y() - origin.y()));
        const QPointF u = (t - origin) / len, n(-u.y(), u.x());
        for (int s = 0; s < SPARKS; ++s) {
          const double k = hash(i * 7 + s, std::floor(h * 24)), back = 6 + 22 * k, off = (hash(s, i + k) - 0.5) * 9;
          sc.flares.push_back({head - u * back + n * off, c, 2.2, fade * (1 - k)});
        }
      }
    }

    // The lasers drawing the frame: a fan out of the opener onto each tip as it runs round the rim.
    void addTracers(Scene& sc, const QPointF& origin, std::initializer_list<QPointF> tips, const NeonLook& look, double alpha) {
      for (const QPointF& t : tips) {
        const double len = std::max(1.0, std::hypot(t.x() - origin.x(), t.y() - origin.y()));
        const QPointF n(-(t.y() - origin.y()) / len, (t.x() - origin.x()) / len);
        for (int k = 0; k < TRACERS; ++k) {
          const QPointF s = origin + n * ((k - (TRACERS - 1) / 2.0) * TRACER_FAN_PX);
          sc.beams.push_back({s, t, look.colors[size_t(k) % look.colors.size()], 0.15 * alpha, alpha,
                              k == 0 ? 7.0 : 4.0, 0, k == 0 ? 2.2 : 1.0});
        }
        sc.flares.push_back({t, look.colors[0], 16, alpha});
        sc.flares.push_back({t, look.colors[1], 7, alpha});
      }
    }

    // The part of the window lit `w` of the way from the edge facing the opener, and the seam at its front.
    QRectF litRect(const QRectF& r, Side side, double w) {
      switch (side) {
        case Side::DOWN: return QRectF(r.left(), r.bottom() - r.height() * w, r.width(), r.height() * w);
        case Side::LEFT: return QRectF(r.left(), r.top(), r.width() * w, r.height());
        case Side::RIGHT: return QRectF(r.right() - r.width() * w, r.top(), r.width() * w, r.height());
        case Side::UP: break;
      }
      return QRectF(r.left(), r.top(), r.width(), r.height() * w);
    }

    // The lit part of the picture, steady: a picture flickering at a low frame rate read as a blink.
    void paintPicture(QPainter& p, const QPixmap& shot, const QRectF& win, Side side, double reveal) {
      const double w = neonLit(reveal);
      if (w <= 0 || shot.isNull()) return;
      p.save();
      p.setClipRect(litRect(win, side, w));
      p.drawPixmap(win, shot, QRectF(shot.rect()));
      p.restore();
    }

    // The laser line at the lit part's front, lightning over it.
    void addSeam(Scene& sc, const QRectF& win, Side side, double reveal) {
      const double w = neonLit(reveal);
      if (w <= 0 || w >= 1) return;
      const int step = int(std::floor(reveal * FLICKER_STEPS));
      const double dim = hash(step, 3) < 0.18 ? 0.45 : 1.0;
      const QRectF lit = litRect(win, side, w);
      const bool across = side == Side::LEFT || side == Side::RIGHT;
      const QPointF a = across ? QPointF(side == Side::LEFT ? lit.right() : lit.left(), win.top())
                               : QPointF(win.left(), side == Side::DOWN ? lit.top() : lit.bottom());
      const QPointF b = across ? QPointF(a.x(), win.bottom()) : QPointF(win.right(), a.y());
      const int n = std::max(6, int(std::lround(std::hypot(b.x() - a.x(), b.y() - a.y()) / 18)));
      Polyline zig;
      for (int i = 0; i <= n; ++i) {
        const double off = i == 0 || i == n ? 0 : (hash(i, step) - 0.5) * 2 * ZAG_PX;
        zig.push_back(lerp(a, b, double(i) / n) + (across ? QPointF(off, 0) : QPointF(0, off)));
      }
      sc.glows.push_back({{a, b}, dim, 2.4});
      sc.glows.push_back({zig, 0.6 * dim, 1.2});
    }

    void replay(Light& light, const Scene& sc, const NeonLook& look, const Polyline& rim) {
      for (const Glow& g : sc.glows) light::glowStroke(light, g.pts, look.colors[0], g.alpha, g.width);
      for (const Beam& b : sc.beams) {
        if (b.mid > 0) light::beam(light, b.s, b.h, b.c, b.tailA, b.headA, {{b.wide, 0.18}, {b.mid, 0.55}, {b.thin, 1.0}});
        else light::beam(light, b.s, b.h, b.c, b.tailA, b.headA, {{b.wide, 0.25}, {b.thin, 1.0}});
      }
      if (sc.tubeFade > 0) light::tubeStroke(light, {&sc.tubeA, &sc.tubeB}, rim, look.colors[0], sc.tubeFade);
      for (const Flare& f : sc.flares) light::flare(light, f.at, f.c, f.size, f.alpha);
    }
  }  // namespace

  double neonLit(double reveal) { return ease((reveal - NEON_LIGHT.from) / NEON_LIGHT.span); }

  // The accent, kept readable over its face (lifted on dark, deepened on light), and two neighbours turned ±36° about the
  // grey axis, or ice blue and lilac for a hueless accent; browser neon.js neonColors.
  NeonLook neonLook(const QColor& accent, double radius, bool dark) {
    const QColor raw = accent.isValid() ? accent : QColor(0x7c, 0x3a, 0xed);
    const auto mixTo = [](const QColor& c, const QColor& to, double t) {
      const auto ch = [t](int a, int b) { return int(std::lround(a + (b - a) * t)); };
      return QColor(ch(c.red(), to.red()), ch(c.green(), to.green()), ch(c.blue(), to.blue()));
    };
    const double l = (0.2126 * raw.red() + 0.7152 * raw.green() + 0.0722 * raw.blue()) / 255;
    const QColor base = dark && l < 0.32 ? mixTo(raw, Qt::white, 0.62) : !dark && l > 0.72 ? mixTo(raw, Qt::black, 0.48) : raw;
    if (std::max({raw.red(), raw.green(), raw.blue()}) - std::min({raw.red(), raw.green(), raw.blue()}) < 28)
      return {{base, mixTo(base, QColor(96, 190, 250), 0.6), base, mixTo(base, QColor(196, 140, 252), 0.6)}, radius};
    const auto turn = [&](double deg) {
      const double c = std::cos(deg * M_PI / 180), s = std::sin(deg * M_PI / 180), k = (1 - c) / 3, q = std::sqrt(1.0 / 3) * s;
      const double m[3] = {c + k, k - q, k + q};
      const double r = base.red(), g = base.green(), b = base.blue();
      const auto ch = [](double v) { return int(std::lround(std::clamp(v / 255.0, 0.0, 1.0) * 255)); };
      return QColor(ch(r * m[0] + g * m[1] + b * m[2]), ch(r * m[2] + g * m[0] + b * m[1]), ch(r * m[1] + g * m[2] + b * m[0]));
    };
    return {{base, turn(36), base, turn(-36)}, radius};
  }

  QVector<QPointF> neonRim(const QRectF& win, Side side, double radius) {
    const double l = win.left(), t = win.top(), r = win.right(), b = win.bottom();
    const double k = std::min({radius, win.width() / 2, win.height() / 2});
    QVector<QPointF> pts;
    const auto arc = [&](double cx, double cy, double a0) {
      for (int i = 0; i <= 4; ++i) { const double a = a0 + i / 4.0 * M_PI / 2; pts.push_back({cx + k * std::cos(a), cy + k * std::sin(a)}); }
    };
    pts.push_back({(l + r) / 2, t}); arc(r - k, t + k, -M_PI / 2); pts.push_back({r, (t + b) / 2}); arc(r - k, b - k, 0);
    pts.push_back({(l + r) / 2, b}); arc(l + k, b - k, M_PI / 2); pts.push_back({l, (t + b) / 2}); arc(l + k, t + k, M_PI);
    const qsizetype start = side == Side::RIGHT ? 6 : side == Side::DOWN ? 12 : side == Side::LEFT ? 18 : 0;
    QVector<QPointF> out = pts.mid(start) + pts.mid(0, start);
    out.push_back(out.front());
    return out;
  }

  QVector<double> rimLengths(const QVector<QPointF>& pts) {
    QVector<double> out{0.0};
    for (qsizetype i = 1; i < pts.size(); ++i) out.push_back(out.back() + std::hypot(pts[i].x() - pts[i - 1].x(), pts[i].y() - pts[i - 1].y()));
    return out;
  }

  QPointF rimPoint(const QVector<QPointF>& pts, const QVector<double>& lens, double s, qsizetype* after) {
    qsizetype i = 1;
    while (i < lens.size() - 1 && lens[i] < s) ++i;
    const double seg = lens[i] - lens[i - 1] > 0 ? lens[i] - lens[i - 1] : 1.0;
    if (after) *after = i;
    return lerp(pts[i - 1], pts[i], (s - lens[i - 1]) / seg);
  }

  QVector<QPointF> rimSpan(const QVector<QPointF>& pts, const QVector<double>& lens, double a, double b) {
    qsizetype i0 = 0, i1 = 0;
    const QPointF p0 = rimPoint(pts, lens, a, &i0), p1 = rimPoint(pts, lens, b, &i1);
    QVector<QPointF> out{p0};
    for (qsizetype i = i0; i < i1; ++i) out.push_back(pts[i]);
    out.push_back(p1);
    return out;
  }

  void paintNeon(QPainter& painter, const QPixmap& shot, const QRectF& win, const QRectF& icon, Side side,
                 double p, const NeonLook& look, light::Buffers& buffers) {
    const double reveal = 1 - p;
    const QVector<QPointF> rim = neonRim(win, side, look.radius);
    const QVector<double> lens = rimLengths(rim);
    const double total = lens.back();
    const QPointF origin = icon.center();
    painter.setRenderHint(QPainter::Antialiasing, true);
    paintPicture(painter, shot, win, side, reveal);
    Scene sc;
    addSeam(sc, win, side, reveal);
    addBeams(sc, rim, lens, origin, look, reveal);
    const double f = ease((reveal - NEON_FRAME.from) / NEON_FRAME.span);
    const double fade = 1 - ease((reveal - NEON_FRAME.fade) / (1 - NEON_FRAME.fade));
    if (f > 0 && fade > 0) {
      const double half = f * total / 2;
      sc.tubeA = rimSpan(rim, lens, 0, half);
      sc.tubeB = rimSpan(rim, lens, total - half, total);
      sc.tubeFade = fade;
      light::tubeCoat(painter, rim, look.colors[0], fade, f);
      if (f < 1) addTracers(sc, origin, {sc.tubeA.back(), sc.tubeB.front()}, look, 1 - ease((f - 0.85) / 0.15));
    }
    light::warmFlares({look.colors[0], look.colors[1], look.colors[2], look.colors[3]});
    const QRectF area = win.united(icon).adjusted(-NEON_PAD_PX, -NEON_PAD_PX, NEON_PAD_PX, NEON_PAD_PX);
    light::Frame frame(area, buffers);
    if (buffers.stamp != p || buffers.stampArea != area) {
      frame.paint([&](Light& light) { replay(light, sc, look, rim); });
      buffers.stamp = p;
      buffers.stampArea = area;
    }
    frame.finish(painter);
  }

}  // namespace stencil::support::genie
