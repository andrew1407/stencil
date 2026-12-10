#include "skinTable.hpp"

#include <algorithm>
#include <cmath>

namespace stencil::support {

  QStringList jsonStrings(const QJsonArray& a) {
    QStringList out;
    for (const QJsonValue& v : a) out << v.toString();
    return out;
  }

  void readTokens(const QJsonObject& o, QHash<QString, QColor>& into) {
    for (auto it = o.begin(); it != o.end(); ++it) into.insert(it.key(), QColor(it.value().toString()));
  }

  void readWordGlyphs(const QJsonObject& glyphs, QHash<QChar, QVector<QPointF>>& into) {
    for (auto it = glyphs.begin(); it != glyphs.end(); ++it) {
      QVector<QPointF> poly;
      for (const QJsonValue& p : it.value().toArray()) {
        const QJsonArray xy = p.toArray();
        if (xy.size() == 2) poly.push_back(QPointF(xy.at(0).toDouble(), xy.at(1).toDouble()));
      }
      if (!it.key().isEmpty()) into.insert(it.key().at(0), poly);
    }
  }

  void readRange(const QJsonObject& o, const char* key, double (&into)[2]) {
    const QJsonArray a = o.value(QLatin1String(key)).toArray();
    into[0] = a.at(0).toDouble();
    into[1] = a.at(1).toDouble();
  }

  WordStyle jsonWordStyle(const QJsonObject& w, double widthShare, double centerYShare, double thickness) {
    return WordStyle{w.value("widthShare").toDouble(widthShare), w.value("centerYShare").toDouble(centerYShare),
                     jsonStrings(w.value("colors").toArray()), w.value("stroke").toString(), w.value("thickness").toDouble(thickness)};
  }

  void readSkinStrings(const QJsonObject& root, QString& offToast, QString& projectName, QString& imageName) {
    const QJsonObject s = root.value("strings").toObject();
    offToast = s.value("off").toString();
    projectName = s.value("project").toString();
    imageName = s.value("imageName").toString();
  }

  double round2(double v) { return std::round(v * 100) / 100; }

  ColorStops jsonColorStops(const QJsonArray& a) {
    ColorStops out;
    for (const QJsonValue& v : a) {
      const QJsonArray pair = v.toArray();
      const bool hexFirst = pair.at(0).isString();
      out.push_back({pair.at(hexFirst ? 0 : 1).toString(), pair.at(hexFirst ? 1 : 0).toDouble()});
    }
    return out;
  }

  QString colorAt(const ColorStops& stops, double t) {
    if (stops.isEmpty()) return QString();
    const int last = int(stops.size()) - 1;
    int k = 0;
    while (k < last && stops[k + 1].second < t) ++k;
    const auto& [c0, s0] = stops[k];
    const auto& [c1, s1] = stops[std::min(k + 1, last)];
    const double u = s1 > s0 ? std::clamp((t - s0) / (s1 - s0), 0.0, 1.0) : 0;
    const QColor a(c0), b(c1);
    const auto ch = [u](int x, int y) { return int(std::floor(x + (y - x) * u + 0.5)); };
    return QColor(ch(a.red(), b.red()), ch(a.green(), b.green()), ch(a.blue(), b.blue())).name();
  }

  QVector<CellRun> runsOf(int cols, int rows, const std::function<QString(int, int)>& colorAt) {
    QVector<CellRun> runs;
    for (int cy = 0; cy < rows; ++cy) {
      int start = 0;
      QString color = colorAt(0, cy);
      for (int cx = 1; cx <= cols; ++cx) {
        const QString c = cx < cols ? colorAt(cx, cy) : QString();
        if (c == color) continue;
        runs.push_back({start, cy, cx - start, 1, color});
        start = cx;
        color = c;
      }
    }
    return runs;
  }

  QVector<WordLine> wordLinesOf(int w, int h, const WordGlyphs& word, const WordStyle& style) {
    const int n = static_cast<int>(word.text.size());
    const int totalCells = n * word.gridW + (n - 1) * word.gapCells;
    const double cellPx = (w * style.widthShare) / totalCells;
    const double left = (w - totalCells * cellPx) / 2;
    const double top = h * style.centerYShare - (word.gridH * cellPx) / 2;
    QVector<WordLine> out;
    for (int i = 0; i < n; ++i) {
      WordLine line;
      for (const QPointF& p : word.glyphs.value(word.text.at(i)))
        line.points.push_back(QPointF(round2(left + (i * (word.gridW + word.gapCells) + p.x()) * cellPx),
                                      round2(top + p.y() * cellPx)));
      line.color = style.stroke;
      line.fillColor = style.colors.isEmpty() ? QString() : style.colors.at(i % style.colors.size());
      line.thickness = style.thickness;
      out.push_back(line);
    }
    return out;
  }

}  // namespace stencil::support
