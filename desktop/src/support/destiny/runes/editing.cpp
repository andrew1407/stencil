#include "tables.hpp"

#include <cmath>
#include <functional>
#include <tuple>

namespace stencil::support::runes {

  namespace {
    constexpr double PI = 3.14159265358979323846;

    // A quill on one curved shaft (a quadratic from its nib, in the bottle's mouth, bending to its tip at the top
    // right): a bare stem, then the vane hung mostly below the shaft, tapering to the tip, a tuft of down at its foot.
    const QPointF Q0(5.8, 15.6), Q1(8.2, 6.2), Q2(22.6, 1.6);
    constexpr double VANE = 0.28;
    QPointF quillAt(double t, double off = 0) {
      const double u = 1 - t;
      const double x = u * u * Q0.x() + 2 * u * t * Q1.x() + t * t * Q2.x(), y = u * u * Q0.y() + 2 * u * t * Q1.y() + t * t * Q2.y();
      const double dx = 2 * u * (Q1.x() - Q0.x()) + 2 * t * (Q2.x() - Q1.x()), dy = 2 * u * (Q1.y() - Q0.y()) + 2 * t * (Q2.y() - Q1.y());
      const double L = std::hypot(dx, dy);
      return {x + (-dy / L) * off, y + (dx / L) * off};
    }
    double vaneWidth(double t) { return std::sin(PI * std::pow((t - VANE) / (1 - VANE), 0.75)); }
    QVector<double> along(double t0, double t1, int n = 14) {
      QVector<double> out;
      for (int i = 0; i <= n; ++i) out.push_back(t0 + (t1 - t0) * i / n);
      return out;
    }
    Pieces quillVane() {
      const QVector<double> ts = along(VANE, 1);
      QVector<QPointF> pts;
      for (const double t : ts) pts.push_back(quillAt(t, 4.6 * vaneWidth(t)));
      for (int i = int(ts.size()) - 2; i >= 1; --i) pts.push_back(quillAt(ts[i], -1.9 * vaneWidth(ts[i])));
      return polyOf(pts);
    }
    Pieces quillStem() {
      const QVector<double> ts = along(0, VANE + 0.05, 6).mid(1);
      Pieces out;
      for (int i = 0; i < ts.size(); ++i) out += blade(quillAt(i ? ts[i - 1] : 0), quillAt(ts[i]), 1.4, 0, 0);
      return out;
    }
    Pieces quillDown() {
      Pieces out;
      for (const auto& [t, off, t2] : {std::tuple{0.31, -2.0, 0.28}, {0.34, -1.8, 0.37}, {0.33, 2.2, 0.3}})
        out += blade(quillAt(t), quillAt(t2, off), 0.9, 0, 0.5);
      return out;
    }
    QVector<Cut> quillCuts() {
      const QVector<double> ts = along(VANE, 0.97, 8).mid(1);
      QVector<Cut> out;
      for (int i = 0; i < ts.size(); ++i) out.push_back({quillAt(i ? ts[i - 1] : VANE), quillAt(ts[i])});
      out.push_back({quillAt(0.56, 4.6 * vaneWidth(0.56)), quillAt(0.48, 1.4)});
      out.push_back({quillAt(0.78, 4.6 * vaneWidth(0.78)), quillAt(0.71, 1.2)});
      return out;
    }

    Rune turn(const Rune& parts, const std::function<QPointF(const QPointF&)>& f) {
      Rune out = parts;
      for (Part& p : out)
        for (Piece& pc : p.s)
          for (QPointF& q : pc.p) q = f(q);
      return out;
    }

    Rune plusBlades(double cx, double cy, double r, double w) {
      return {part(blade({cx, cy - r}, {cx, cy + r}, w, 0.16, 0.16), "ic-stroke"),
              part(blade({cx - r, cy}, {cx + r, cy}, w, 0.16, 0.16), "ic-stroke")};
    }
    Rune dots(const QStringList& classes) {
      Rune out;
      for (int i = 0; i < classes.size(); ++i) out.push_back(part(diamond(5 + 7 * i, 12, 2.3), classes[i]));
      return out;
    }
  }  // namespace

  RuneTable editingRunes() {
    const Rune chevronUp = {part(all({vee({5, 15.5}, {12, 8.5}, {19, 15.5}, 3.2), diamond(12, 19, 1.6)}))};
    const Rune line = {part(blade({4.5, 19.5}, {19.5, 4.5}, 2.4, 0.15, 0.15), "ic-stroke"),
                       part(diamond(4.5, 19.5, 3.1), "ic-handle"), part(diamond(19.5, 4.5, 3.1), "ic-handle")};
    const Rune rect = {part(frame(4.5, 4.5, 15, 15, 2.1, 2.2), "ic-box"), part(diamond(4.5, 19.5, 3.1), "ic-handle"),
                       part(diamond(19.5, 4.5, 3.1), "ic-handle")};
    const Rune undo = {part(arrowHead({2, 9}, 180, 6.5, 8.5), "ic-head"),
                       part(all({bar({6.5, 9}, {15, 9}, 2.8), arc(15, 14, 5, 2.8, -90, 90), blade({15, 19}, {9, 19}, 2.8, 0, 0.45)}), "ic-shaft")};
    RuneTable t;
    t["chevron-up"] = chevronUp;
    t["chevron-down"] = turn(chevronUp, [](const QPointF& q) { return QPointF(q.x(), 24 - q.y()); });
    t["chevron-right"] = turn(chevronUp, [](const QPointF& q) { return QPointF(24 - q.y(), q.x()); });
    t["chevron-left"] = turn(chevronUp, [](const QPointF& q) { return QPointF(q.y(), q.x()); });
    t["pencil"] = {part(all({quillVane(), quillStem(), quillDown()}), {}, {}, quillCuts()),
                   part(all({plate(1.6, 16.8, 8.4, 6.4, 1.4), plate(3.2, 14.6, 5.2, 2.4, 0.5)}), {}, plate(2.5, 18.8, 6.6, 3.6, 0.8),
                        {{{3.6, 15.3}, {8, 15.3}}})};
    t["check"] = {part(all({blade({3, 12}, {9, 18}, 3.4, 0.35, 0), blade({9, 18}, {21, 5}, 3.6, 0, 0.35), diamond(9, 17.4, 2.3)}), "ic-tick")};
    t["x"] = {part(blade({19.5, 4.5}, {4.5, 19.5}, 3.2, 0.16, 0.16), "ic-stroke"),   // the line-art's order: slash first
              part(blade({4.5, 4.5}, {19.5, 19.5}, 3.2, 0.16, 0.16), "ic-stroke")};
    t["crop"] = {part(all({blade({6, 1}, {6, 18}, 2.6, 0.25, 0), blade({6, 18}, {23, 18}, 2.6, 0, 0.25), diamond(6, 18, 1.9)}), "ic-crop-bl"),
                 part(all({blade({1, 6}, {18, 6}, 2.6, 0.25, 0), blade({18, 6}, {18, 23}, 2.6, 0, 0.25), diamond(18, 6, 1.9)}), "ic-crop-tr")};
    t["rotate-ccw"] = {part(arcArrow(12, 12.5, 8, 2.8, 160, -130, 6, 7.5))};
    t["rotate-cw"] = {part(arcArrow(12, 12.5, 8, 2.8, 20, 310, 6, 7.5))};
    t["flip-horizontal"] = {part(poly({{2.5, 6}, {9.5, 12}, {2.5, 18}, {4.4, 12}}), "ic-half-l"),
                            part(poly({{21.5, 6}, {14.5, 12}, {21.5, 18}, {19.6, 12}}), "ic-half-r"),
                            part(all({diamond(12, 3, 1, 1.9), diamond(12, 9, 1, 1.9), diamond(12, 15, 1, 1.9), diamond(12, 21, 1, 1.9)}))};
    t["play"] = {part(poly({{5.5, 3}, {21, 12}, {5.5, 21}, {8.5, 12}}), {}, {}, {{{8.5, 12}, {17.5, 12}}})};
    t["stop"] = {part(plate(5, 5, 14, 14, 3.5), {}, diamond(12, 12, 2.6))};
    t["pause"] = {part(plate(5.5, 4.5, 5, 15, 1.6)), part(plate(13.5, 4.5, 5, 15, 1.6))};
    t["line"] = line;
    t["rect"] = rect;
    t["rect-filled"] = {part(plate(3.5, 6, 17, 12, 3), {}, diamond(12, 12, 2.4))};
    t["eraser"] = {part(bar({5, 18.5}, {17.5, 6}, 8.6), "ic-body", {}, {{{6, 11.3}, {12.3, 17.6}}}),
                   part(blade({7, 21.6}, {22.5, 21.6}, 1.7, 0.1, 0.35), "ic-baseline")};
    t["undo"] = undo;
    t["redo"] = mirror(undo);
    t["dots"] = dots({"ic-dot", "ic-dot", "ic-dot"});
    t["more"] = dots({"ic-dot-l", QString(), "ic-dot-r"});
    t["plus"] = plusBlades(12, 12, 8.5, 3.4);
    t["minus"] = {part(blade({3.5, 12}, {20.5, 12}, 3.2, 0.12, 0.12))};
    t["plus-circle"] = Rune{part(arc(12, 12, 9.2, 2, 0, 360))} + plusBlades(12, 12, 5, 2.4);
    t["swap"] = {part(all({blade({2.5, 6}, {16.5, 6}, 2.6, 0.2, 0), arrowHead({22, 6}, 0, 6.5, 7.5)}), "ic-arrow-top"),
                 part(all({blade({21.5, 18}, {7.5, 18}, 2.6, 0.2, 0), arrowHead({2, 18}, 180, 6.5, 7.5)}), "ic-arrow-bot")};
    t["compare"] = {part(frame(3, 3, 18, 18, 2.1, 2.5), "ic-box"), part(blade({19.5, 4.5}, {4.5, 19.5}, 2.3, 0.15, 0.15), "ic-stroke")};
    t["draw-mode-line"] = line;
    t["draw-mode-rect"] = rect;
    return t;
  }

}  // namespace stencil::support::runes
