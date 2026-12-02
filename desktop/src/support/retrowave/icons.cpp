#include "icons.hpp"

#include "config.hpp"
#include "iconSet.hpp"

#include <QHash>
#include <QRegularExpression>

#include <cmath>

namespace stencil::support {

  namespace {
    // A path's own stroke-width (the mic's, of the line-art's 2) scaled to the layer, or it would override the layer's;
    // a solid shape (the "more" dots) made a tube too, or every layer drew it the same speck (browser icons.js layer).
    QString layer(QString shape, double width) {
      static const QRegularExpression own(QStringLiteral(R"re(stroke-width="([\d.]+)")re"));
      shape.remove(QStringLiteral(R"( fill="currentColor" stroke="none")"));
      QString out;
      qsizetype from = 0;
      for (auto it = own.globalMatch(shape); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        out += shape.mid(from, m.capturedStart() - from);
        const double w = std::round(m.captured(1).toDouble() / 2 * width * 100) / 100;
        out += QStringLiteral("stroke-width=\"%1\"").arg(w);
        from = m.capturedEnd();
      }
      return out + shape.mid(from);
    }
  }  // namespace

  QString retrowaveIconMarkup(const QString& name, bool dark, const QColor& inkLine) {
    // Kept per face and rim, a glyph per icons.json name: a miming glyph asks for its art twice a frame.
    static QHash<QString, QString> kept;
    static QRgb keptRim = 0;
    static int keptFace = -1;
    if (keptFace != int(dark) || keptRim != inkLine.rgba()) { kept.clear(); keptFace = int(dark); keptRim = inkLine.rgba(); }
    if (const auto it = kept.constFind(name); it != kept.constEnd()) return *it;
    const QString shape = stencil::gui::lineArtMarkup(name);
    if (shape.isEmpty()) return QString();
    const RetrowaveConfig& c = retrowaveConfig();
    // tiles.css by day: the halo layer becomes the rim, 3.6 wide at 0.9.
    const QString haloStroke = dark ? QStringLiteral("currentColor") : inkLine.name();
    const double haloW = dark ? c.haloWidth : 3.6, haloA = dark ? c.haloAlpha : 0.9;
    return *kept.insert(name,
        QStringLiteral(R"(<g class="rw-neon" fill="none" stroke-linecap="round" stroke-linejoin="round">)") +
        QStringLiteral(R"(<g stroke="%1" stroke-width="%2" opacity="%3">%4</g>)").arg(haloStroke).arg(haloW).arg(haloA).arg(layer(shape, haloW)) +
        QStringLiteral(R"(<g stroke="currentColor" stroke-width="%1">%2</g>)").arg(c.tubeWidth).arg(layer(shape, c.tubeWidth)) +
        QStringLiteral(R"(<g stroke="#ffffff" stroke-width="%1" opacity="%2">%3</g></g>)")
            .arg(c.coreWidth).arg(c.coreAlpha).arg(layer(shape, c.coreWidth)));
  }

}  // namespace stencil::support
