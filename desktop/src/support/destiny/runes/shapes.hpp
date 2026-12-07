#pragma once
// The destiny glyphs' geometry on the line-art's 24 grid: blades, diamonds, crescents and frames as polygons, a solid
// wound one way and a hole the other, so a part's pieces fuse under nonzero fill. Twin of
// browser/js/ui/destiny/runes/shapes.js, point for point; a path's numbers print as its R and template literals do.
#include <QPointF>
#include <QString>
#include <QVector>

#include <initializer_list>
#include <utility>

namespace stencil::support::runes {

  struct Piece { QVector<QPointF> p; bool hole = false; };
  using Pieces = QVector<Piece>;
  using Cut = std::pair<QPointF, QPointF>;

  // One hook's shapes: `s` the silver solids, `i` the ink inlays, `k` the cuts (`kw` wide, 0 = the table's), `cls` its hook.
  struct Part {
    Pieces s, i;
    QVector<Cut> k;
    double kw = 0;
    QString cls;
  };
  using Rune = QVector<Part>;

  Part part(Pieces s, const QString& cls = QString(), Pieces i = {}, QVector<Cut> k = {});
  Pieces all(std::initializer_list<Pieces> lists);

  // A number as R(v) prints in a template literal: rounded half up to 2 places, no trailing zeros, never -0.
  QString num(double v);
  QString pathOf(const Pieces& polys);
  QString linesOf(const QVector<Cut>& lines);

  Pieces poly(std::initializer_list<QPointF> pts);
  Pieces polyOf(const QVector<QPointF>& pts);
  Pieces blade(QPointF a, QPointF b, double w, double ta = 0.25, double tb = 0.25);
  Pieces bar(QPointF a, QPointF b, double w);
  Pieces diamond(double cx, double cy, double rx, double ry = -1);
  Pieces holeDiamond(double cx, double cy, double rx, double ry = -1);
  Pieces disc(double cx, double cy, double r);
  Pieces ring(double cx, double cy, double r, double w);
  Pieces arc(double cx, double cy, double r, double w, double a0, double a1, double ta = 0, double tb = 0, int n = 28);
  Pieces arrowHead(QPointF tip, double deg, double len, double wid, double notch = 0.3);
  Pieces arcArrow(double cx, double cy, double r, double w, double a0, double a1, double len = 6, double wid = 7);
  Pieces vee(QPointF a, QPointF b, QPointF c, double w);
  Pieces plate(double x, double y, double w, double h, double c = 2);
  Pieces frame(double x, double y, double w, double h, double t = 2, double c = 2.5);
  Pieces page(double x0, double y0, double x1, double y1, double fold = 6, double t = 2);
  Pieces stadium(QPointF a, QPointF b, double r, double w = 0);
  Pieces lens(QPointF a, QPointF b, double hw, double w = 0);
  Pieces star(double cx, double cy, double r, double ri, int n = 4, double rot = -90);
  Pieces gear(double cx, double cy, double r, int teeth = 8);
  Pieces holes(Pieces pieces);
  // A part list mirrored across the grid's vertical centre line.
  Rune mirror(const Rune& parts);

}  // namespace stencil::support::runes
