#pragma once
// The rules the skins' tables share (browser js/ui/skin/rules.js): the JSON readers, a picture as same-colour runs
// along its rows, a colour read along stops, and the word as closed, filled lines across the top of an image.
#include <QColor>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QPoint>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>
#include <utility>

namespace stencil::support {

  struct CellRun { int x = 0, y = 0, w = 0, h = 0; QString color; };

  struct WordLine {
    QVector<QPointF> points;
    QString color, fillColor;
    double thickness = 2;
  };

  // The glyph table a word is set in (webcore.json `word`), and the lettering one skin gives it.
  struct WordGlyphs {
    QString text;
    QHash<QChar, QVector<QPointF>> glyphs;
    int gridW = 5, gridH = 7, gapCells = 2;
  };
  struct WordStyle {
    double widthShare = 0.8, centerYShare = 0.28;
    QStringList colors;
    QString stroke;
    double thickness = 2;
  };

  // Colour stops: a hex and where it stands, 0–1.
  using ColorStops = QVector<std::pair<QString, double>>;

  QStringList jsonStrings(const QJsonArray& a);
  // `[[hex, at]…]` or `[[at, hex]…]`, either order per pair.
  ColorStops jsonColorStops(const QJsonArray& a);
  void readTokens(const QJsonObject& o, QHash<QString, QColor>& into);
  // A `word.glyphs` table, each letter a run of [x, y] grid points (a half cell allowed), into `into`, over what it holds.
  void readWordGlyphs(const QJsonObject& glyphs, QHash<QChar, QVector<QPointF>>& into);
  // `o[key]` as a [lo, hi] pair.
  void readRange(const QJsonObject& o, const char* key, double (&into)[2]);
  // A table's `word` lettering, its shares and thickness defaulting to the skin's own.
  WordStyle jsonWordStyle(const QJsonObject& w, double widthShare, double centerYShare, double thickness);
  // A table's `strings`: the toast as the skin goes off, the project's and the image's names.
  void readSkinStrings(const QJsonObject& root, QString& offToast, QString& projectName, QString& imageName);
  double round2(double v);
  // `stops` read at `t` (0–1) as '#rrggbb', each channel rounded half up as JS Math.round.
  QString colorAt(const ColorStops& stops, double t);

  // Same-colour runs along every row of a cols×rows grid, `colorAt(cx, cy)` naming each cell's colour.
  QVector<CellRun> runsOf(int cols, int rows, const std::function<QString(int, int)>& colorAt);
  // The word as closed, filled lines across the top of a w×h image, one colour each.
  QVector<WordLine> wordLinesOf(int w, int h, const WordGlyphs& word, const WordStyle& style);

}  // namespace stencil::support
