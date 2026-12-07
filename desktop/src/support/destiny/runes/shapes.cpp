#include "shapes.hpp"

#include <algorithm>
#include <cmath>

namespace stencil::support::runes {

  namespace {
    constexpr double PI = 3.14159265358979323846;
    double rad(double deg) { return deg * PI / 180; }
    Piece piece(QVector<QPointF> p, bool hole = false) { return {std::move(p), hole}; }

    double area(const QVector<QPointF>& p) {
      double s = 0;
      for (int i = 0; i < p.size(); ++i) {
        const QPointF& a = p[i];
        const QPointF& b = p[(i + 1) % p.size()];
        s += a.x() * b.y() - b.x() * a.y();
      }
      return s;
    }

    QVector<QPointF> circle(double cx, double cy, double r, int n = 28) {
      QVector<QPointF> pts;
      for (int i = 0; i < n; ++i) pts.push_back({cx + r * std::cos(2 * PI * i / n), cy + r * std::sin(2 * PI * i / n)});
      return pts;
    }

    QVector<QPointF> octagon(double x, double y, double w, double h, double c) {
      return {{x + c, y}, {x + w - c, y}, {x + w, y + c}, {x + w, y + h - c}, {x + w - c, y + h}, {x + c, y + h}, {x, y + h - c}, {x, y + c}};
    }

    QVector<QPointF> stadiumPts(QPointF a, QPointF b, double r, int n = 12) {
      const double d = std::atan2(b.y() - a.y(), b.x() - a.x());
      QVector<QPointF> pts;
      for (int i = 0; i <= n; ++i) { const double t = d - PI / 2 + PI * i / n; pts.push_back({b.x() + r * std::cos(t), b.y() + r * std::sin(t)}); }
      for (int i = 0; i <= n; ++i) { const double t = d + PI / 2 + PI * i / n; pts.push_back({a.x() + r * std::cos(t), a.y() + r * std::sin(t)}); }
      return pts;
    }

    QVector<QPointF> lensPts(QPointF a, QPointF b, double hw, int n = 16) {
      const double L = std::hypot(b.x() - a.x(), b.y() - a.y()), ux = (b.x() - a.x()) / L, uy = (b.y() - a.y()) / L;
      const auto side = [&](int s) {
        QVector<QPointF> out;
        for (int i = 0; i <= n; ++i) {
          const double t = s > 0 ? double(i) / n : 1 - double(i) / n, h = hw * std::sin(PI * t) * s;
          out.push_back({a.x() + ux * L * t - uy * h, a.y() + uy * L * t + ux * h});
        }
        return out;
      };
      QVector<QPointF> pts = side(1);
      const QVector<QPointF> back = side(-1);
      for (int i = 1; i < back.size() - 1; ++i) pts.push_back(back[i]);
      return pts;
    }
  }  // namespace

  Part part(Pieces s, const QString& cls, Pieces i, QVector<Cut> k) { return {std::move(s), std::move(i), std::move(k), 0, cls}; }

  Pieces all(std::initializer_list<Pieces> lists) {
    Pieces out;
    for (const Pieces& l : lists) out += l;
    return out;
  }

  QString num(double v) {
    const double r = std::floor(v * 100 + 0.5) / 100;
    QString s = QString::number(r == 0 ? 0.0 : r, 'f', 2);
    while (s.endsWith('0')) s.chop(1);
    if (s.endsWith('.')) s.chop(1);
    return s;
  }

  QString pathOf(const Pieces& polys) {
    QString out;
    for (const Piece& pc : polys) {
      QVector<QPointF> pts = pc.p;
      if ((area(pts) > 0) != !pc.hole) std::reverse(pts.begin(), pts.end());
      out += 'M';
      for (int i = 0; i < pts.size(); ++i) out += (i ? "L" : "") + num(pts[i].x()) + ' ' + num(pts[i].y());
      out += 'Z';
    }
    return out;
  }

  QString linesOf(const QVector<Cut>& lines) {
    QString out;
    for (const Cut& c : lines)
      out += 'M' + num(c.first.x()) + ' ' + num(c.first.y()) + 'L' + num(c.second.x()) + ' ' + num(c.second.y());
    return out;
  }

  Pieces poly(std::initializer_list<QPointF> pts) { return {piece(QVector<QPointF>(pts))}; }
  Pieces polyOf(const QVector<QPointF>& pts) { return {piece(pts)}; }

  Pieces blade(QPointF a, QPointF b, double w, double ta, double tb) {
    const double L = std::hypot(b.x() - a.x(), b.y() - a.y()), ux = (b.x() - a.x()) / L, uy = (b.y() - a.y()) / L;
    const double nx = -uy * w / 2, ny = ux * w / 2;
    const auto at = [&](double t, double s) { return QPointF(a.x() + ux * L * t + nx * s, a.y() + uy * L * t + ny * s); };
    QVector<QPointF> p;
    if (ta > 0) p.push_back(a);
    p << at(ta, 1) << at(1 - tb, 1);
    if (tb > 0) p.push_back(b);
    p << at(1 - tb, -1) << at(ta, -1);
    return {piece(p)};
  }
  Pieces bar(QPointF a, QPointF b, double w) { return blade(a, b, w, 0, 0); }

  Pieces diamond(double cx, double cy, double rx, double ry) {
    if (ry < 0) ry = rx;
    return poly({{cx, cy - ry}, {cx + rx, cy}, {cx, cy + ry}, {cx - rx, cy}});
  }
  Pieces holeDiamond(double cx, double cy, double rx, double ry) {
    if (ry < 0) ry = rx;
    return {piece({{cx, cy - ry}, {cx + rx, cy}, {cx, cy + ry}, {cx - rx, cy}}, true)};
  }

  Pieces disc(double cx, double cy, double r) { return {piece(circle(cx, cy, r))}; }
  Pieces ring(double cx, double cy, double r, double w) {
    return {piece(circle(cx, cy, r + w / 2)), piece(circle(cx, cy, r - w / 2), true)};
  }

  Pieces arc(double cx, double cy, double r, double w, double a0, double a1, double ta, double tb, int n) {
    QVector<QPointF> outer, inner;
    for (int i = 0; i <= n; ++i) {
      const double t = double(i) / n, a = rad(a0 + (a1 - a0) * t);
      const double k = std::min({1.0, ta > 0 ? t / ta : 1, tb > 0 ? (1 - t) / tb : 1});
      const double hw = w / 2 * std::max(k, 0.04);
      outer.push_back({cx + (r + hw) * std::cos(a), cy + (r + hw) * std::sin(a)});
      inner.push_back({cx + (r - hw) * std::cos(a), cy + (r - hw) * std::sin(a)});
    }
    std::reverse(inner.begin(), inner.end());
    return {piece(outer + inner)};
  }

  Pieces arrowHead(QPointF tip, double deg, double len, double wid, double notch) {
    const double ux = std::cos(rad(deg)), uy = std::sin(rad(deg)), nx = -uy, ny = ux;
    const double tx = tip.x(), ty = tip.y(), bx = tx - ux * len, by = ty - uy * len;
    return poly({{tx, ty}, {bx + nx * wid / 2, by + ny * wid / 2}, {tx - ux * len * (1 - notch), ty - uy * len * (1 - notch)},
                 {bx - nx * wid / 2, by - ny * wid / 2}});
  }

  Pieces arcArrow(double cx, double cy, double r, double w, double a0, double a1, double len, double wid) {
    const double a = rad(a1), s = a1 > a0 ? 1 : a1 < a0 ? -1 : 0;
    const double tx = -std::sin(a) * s, ty = std::cos(a) * s;
    const double ex = cx + r * std::cos(a), ey = cy + r * std::sin(a);
    const double deg = std::atan2(ty, tx) * 180 / PI;
    return arc(cx, cy, r, w, a0, a1, 0.35, 0) + arrowHead({ex + tx * len * 0.7, ey + ty * len * 0.7}, deg, len, wid);
  }

  Pieces vee(QPointF a, QPointF b, QPointF c, double w) {
    return blade(a, b, w, 0.3, 0) + blade(b, c, w, 0, 0.3) + diamond(b.x(), b.y(), w * 0.72);
  }

  Pieces plate(double x, double y, double w, double h, double c) { return {piece(octagon(x, y, w, h, c))}; }
  Pieces frame(double x, double y, double w, double h, double t, double c) {
    return {piece(octagon(x, y, w, h, c)), piece(octagon(x + t, y + t, w - 2 * t, h - 2 * t, std::max(c - t * 0.6, 0.3)), true)};
  }

  Pieces page(double x0, double y0, double x1, double y1, double fold, double t) {
    return {piece({{x0, y0}, {x1 - fold, y0}, {x1, y0 + fold}, {x1, y1}, {x0, y1}}),
            piece({{x0 + t, y0 + t}, {x1 - fold - t * 0.4, y0 + t}, {x1 - fold - t * 0.4, y0 + fold + t * 0.4},
                   {x1 - t, y0 + fold + t * 0.4}, {x1 - t, y1 - t}, {x0 + t, y1 - t}}, true)};
  }

  Pieces stadium(QPointF a, QPointF b, double r, double w) {
    if (w > 0) return {piece(stadiumPts(a, b, r + w / 2)), piece(stadiumPts(a, b, r - w / 2), true)};
    return {piece(stadiumPts(a, b, r))};
  }

  Pieces lens(QPointF a, QPointF b, double hw, double w) {
    if (!(w > 0)) return {piece(lensPts(a, b, hw))};
    const double L = std::hypot(b.x() - a.x(), b.y() - a.y()), ux = (b.x() - a.x()) / L, uy = (b.y() - a.y()) / L, inset = w * 1.8;
    const QPointF a2(a.x() + ux * inset, a.y() + uy * inset), b2(b.x() - ux * inset, b.y() - uy * inset);
    return {piece(lensPts(a, b, hw)), piece(lensPts(a2, b2, hw - w), true)};
  }

  Pieces star(double cx, double cy, double r, double ri, int n, double rot) {
    QVector<QPointF> pts;
    for (int i = 0; i < n * 2; ++i) {
      const double a = rad(rot + 180.0 / n * i), rr = i % 2 ? ri : r;
      pts.push_back({cx + rr * std::cos(a), cy + rr * std::sin(a)});
    }
    return {piece(pts)};
  }

  Pieces gear(double cx, double cy, double r, int teeth) {
    Pieces out = ring(cx, cy, r * 0.72, r * 0.5);
    for (int i = 0; i < teeth; ++i) {
      const double a = 2 * PI * i / teeth, c = std::cos(a), s = std::sin(a);
      out += blade({cx + c * r * 0.8, cy + s * r * 0.8}, {cx + c * r * 1.42, cy + s * r * 1.42}, r * 0.5, 0, 0.3)[0];
    }
    return out;
  }

  Pieces holes(Pieces pieces) {
    for (Piece& p : pieces) p.hole = true;
    return pieces;
  }

  Rune mirror(const Rune& parts) {
    const auto flip = [](const QPointF& q) { return QPointF(24 - q.x(), q.y()); };
    const auto flipAll = [&](const Pieces& ps) {
      Pieces out;
      for (const Piece& pc : ps) {
        QVector<QPointF> pts;
        for (const QPointF& q : pc.p) pts.push_back(flip(q));
        out.push_back(piece(pts, pc.hole));
      }
      return out;
    };
    Rune out;
    for (const Part& p : parts) {
      Part m = p;
      m.s = flipAll(p.s);
      m.i = flipAll(p.i);
      for (Cut& c : m.k) c = {flip(c.first), flip(c.second)};
      out.push_back(m);
    }
    return out;
  }

}  // namespace stencil::support::runes
