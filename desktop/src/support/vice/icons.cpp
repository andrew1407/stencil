#include "icons.hpp"

#include "inks.hpp"
#include "../LruCache.hpp"
#include "../skin/silhouette.hpp"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QSvgRenderer>

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    struct ViceArt {
      int grid = 32;
      QString ink, shine;
      double rim = 3.2, shineW = 1.4, shineA = 0.85;
      QJsonArray sheen;
      QHash<QString, QJsonArray> icons;
    };
    constexpr int RASTERS_KEPT = 128;

    const ViceArt& art() {
      static const ViceArt a = [] {
        ViceArt out;
        QFile f(QStringLiteral(":/config/iconsVice.json"));
        if (!f.open(QIODevice::ReadOnly)) return out;
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        out.grid = root.value("size").toInt(out.grid);
        const QJsonArray outline = root.value("outline").toArray(), shine = root.value("shine").toArray();
        out.ink = outline.at(0).toString();
        out.rim = outline.at(1).toDouble(out.rim);
        out.shine = shine.at(0).toString();
        out.shineW = shine.at(1).toDouble(out.shineW);
        out.shineA = shine.at(2).toDouble(out.shineA);
        out.sheen = root.value("sheen").toArray();
        const QJsonObject icons = root.value("icons").toObject();
        for (auto it = icons.begin(); it != icons.end(); ++it) out.icons.insert(it.key(), it.value().toArray());
        return out;
      }();
      return a;
    }

    // A number as JS prints it: no trailing zeros.
    QString num(double v) { return QString::number(v, 'g', 12); }
    double round2(double v) { return std::round(v * 100) / 100; }

    // glyphs.css svg.ic-more, svg.ic-dots: the two glyphs that wear the accent's pink in every state.
    bool isDots(const QString& name) { return name == QLatin1String("more") || name == QLatin1String("dots"); }

    // The gradient in the stops a tile's state sets (--vc-g1..3), the table's own where empty.
    QString sheen(const QString& id, const ViceSheen& stops) {
      QString out = QStringLiteral(R"vc(<defs><linearGradient id="%1" gradientUnits="userSpaceOnUse" x1="0" y1="3" x2="0" y2="29">)vc").arg(id);
      const QString over[3] = {stops.g1, stops.g2, stops.g3};
      for (int i = 0; i < art().sheen.size(); ++i) {
        const QJsonArray stop = art().sheen.at(i).toArray();
        const QString hex = i < 3 && !over[i].isEmpty() ? over[i] : stop.at(1).toString();
        out += QStringLiteral(R"vc(<stop offset="%1" stop-color="%2"/>)vc").arg(stop.at(0).toString(), hex);
      }
      return out + QStringLiteral("</linearGradient></defs>");
    }

    // JS truthiness: the table marks a flag 1 as often as true.
    bool truthy(const QJsonValue& v) {
      return v.isBool() ? v.toBool() : v.isDouble() ? v.toDouble() != 0 : v.isString() ? !v.toString().isEmpty() : v.isObject() || v.isArray();
    }
    QString fillRule(const QJsonObject& p) { return truthy(p.value("fr")) ? QStringLiteral(R"vc( fill-rule="evenodd")vc") : QString(); }
    double tubeW(const QJsonObject& p) { return p.value("w").toDouble(4); }

    // A part's outlines (its solids, flat pieces and tubes, each widened by the rim), then its bodies over them.
    QString outlines(const QJsonObject& p) {
      const ViceArt& a = art();
      QString out;
      if (p.contains("s"))
        out += QStringLiteral(R"vc(<g fill="%1" stroke="%1" stroke-width="%2"%3>%4</g>)vc").arg(a.ink, num(a.rim), fillRule(p), p.value("s").toString());
      for (const QJsonValue& c : p.value("c").toArray())
        out += QStringLiteral(R"vc(<g fill="%1" stroke="%1" stroke-width="%2">%3</g>)vc").arg(a.ink, num(a.rim), c.toArray().at(0).toString());
      if (p.contains("t"))
        out += QStringLiteral(R"vc(<g fill="none" stroke="%1" stroke-width="%2">%3</g>)vc").arg(a.ink, num(tubeW(p) + a.rim), p.value("t").toString());
      return out;
    }

    // A tube's shine is the tube itself, thin and nudged up-left, so it stays on the tube's lit side.
    QString tubeShine(const QJsonObject& p) {
      const ViceArt& a = art();
      if (!p.contains("t") || truthy(p.value("ns")) || tubeW(p) < 3.4) return QString();
      return QStringLiteral(R"vc(<g fill="none" stroke="%1" stroke-width="%2" opacity="%3" transform="translate(-0.5 -1)">%4</g>)vc")
          .arg(a.shine, num(round2(a.shineW * tubeW(p) / 4)), num(a.shineA), p.value("t").toString());
    }

    QString bodies(const QJsonObject& p, const QString& fill) {
      const ViceArt& a = art();
      QString out;
      if (p.contains("s")) out += QStringLiteral(R"vc(<g fill="%1"%2>%3</g>)vc").arg(fill, fillRule(p), p.value("s").toString());
      for (const QJsonValue& c : p.value("c").toArray())
        out += QStringLiteral(R"vc(<g fill="%1">%2</g>)vc").arg(c.toArray().at(1).toString(), c.toArray().at(0).toString());
      if (p.contains("t"))
        out += QStringLiteral(R"vc(<g fill="none" stroke="%1" stroke-width="%2">%3</g>)vc").arg(fill, num(tubeW(p)), p.value("t").toString());
      out += tubeShine(p);
      if (p.contains("k"))
        out += QStringLiteral(R"vc(<g fill="none" stroke="%1" stroke-width="%2">%3</g>)vc").arg(a.ink, num(p.value("kw").toDouble(1.6)), p.value("k").toString());
      if (p.contains("kf")) out += QStringLiteral(R"vc(<g fill="%1">%2</g>)vc").arg(a.ink, p.value("kf").toString());
      for (const QJsonValue& gv : p.value("g").toArray()) {
        const QJsonArray g = gv.toArray();
        const QString cls = g.at(3).toString();
        out += QStringLiteral(R"vc(<g%1 fill="none" stroke="%2" stroke-width="%3">%4</g>)vc")
                   .arg(cls.isEmpty() ? QString() : QStringLiteral(R"vc( class="%1")vc").arg(cls), g.at(1).toString(), num(g.at(2).toDouble()), g.at(0).toString());
      }
      if (p.contains("h")) {
        QString strokes;
        for (const QJsonValue& h : p.value("h").toArray()) strokes += h.toString();
        out += QStringLiteral(R"vc(<g fill="none" stroke="%1" stroke-width="%2" opacity="%3">%4</g>)vc").arg(a.shine, num(a.shineW), num(a.shineA), strokes);
      }
      return out;
    }
  }  // namespace

  bool hasViceIcon(const QString& name) { return art().icons.contains(name); }

  QString viceIconArt(const QString& name, const QString& id, const ViceSheen& stops) {
    const auto it = art().icons.constFind(name);
    if (it == art().icons.cend()) return QString();
    const QString fill = QStringLiteral("url(#%1)").arg(id);
    QString out = sheen(id, stops) + QStringLiteral(R"vc(<g class="vc-card" stroke-linecap="round" stroke-linejoin="round">)vc");
    for (const QJsonValue& v : *it) {
      const QJsonObject p = v.toObject();
      const QString cls = p.value("cls").toString();
      out += QStringLiteral("<g%1>%2%3</g>").arg(cls.isEmpty() ? QString() : QStringLiteral(R"vc( class="%1")vc").arg(cls), outlines(p), bodies(p, fill));
    }
    return out + QStringLiteral("</g>");
  }

  // Each document is rendered on its own, so one fixed gradient id never collides.
  QString viceIconSvg(const QString& name, const ViceSheen& stops) {
    const QString inner = viceIconArt(name, QStringLiteral("vc"), isDots(name) ? viceDotsSheen(viceTokensNow().pink) : stops);
    if (inner.isEmpty()) return QString();
    const QString side = QString::number(art().grid);
    return QStringLiteral(R"vc(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %1 %1" width="%1" height="%1">%2</svg>)vc").arg(side, inner);
  }

  // Rasterised once per name and scale, and per pink for the dots: the idle card asks for its glyph every paint.
  QImage viceIconImage(const QString& name, int scale) {
    static stencil::gui::LruCache<std::pair<QString, quint64>, QImage> rasters(RASTERS_KEPT);
    const std::pair<QString, quint64> key{name, (quint64(scale) << 32) | (isDots(name) ? viceTokensNow().pink.rgb() : 0u)};
    if (const QImage* hit = rasters.find(key)) return *hit;
    const QString doc = viceIconSvg(name);
    if (doc.isEmpty() || scale <= 0) return QImage();
    QSvgRenderer renderer(doc.toUtf8());
    QImage img(QSize(16, 16) * scale, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    renderer.render(&p);
    p.end();
    return rasters.insert(key, img);
  }

  ViceSheen viceDotsSheen(const QColor& pink) {
    const auto mix = [&pink](const QColor& with, double share) {
      return QColor::fromRgbF(float(pink.redF() * share + with.redF() * (1 - share)), float(pink.greenF() * share + with.greenF() * (1 - share)),
                              float(pink.blueF() * share + with.blueF() * (1 - share))).name();
    };
    return {mix(Qt::white, 0.55), pink.name(), mix(Qt::black, 0.8)};
  }

  ViceSheen viceChosenSheen(const QColor& pink) { return {QString(), QStringLiteral("#8fe6ff"), pink.name()}; }

  QPixmap viceIconPixmap(const QString& name, int size, qreal dpr, int gap, const ViceSheen& stops, bool dropped) {
    const QString doc = viceIconSvg(name, stops);
    if (doc.isEmpty() || size <= 0) return QPixmap();
    QImage glyph(QSize(size, size) * dpr, QImage::Format_ARGB32_Premultiplied);
    glyph.fill(Qt::transparent);
    {
      QPainter p(&glyph);
      p.setRenderHint(QPainter::Antialiasing, true);
      QSvgRenderer(doc.toUtf8()).render(&p, QRectF(glyph.rect()));
    }
    QImage out(QSize(size + std::max(0, gap), size) * dpr, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    if (dropped) p.drawImage(QPointF(0, dpr), silhouetteOf(glyph, QColor(0, 0, 0, 115)));   // its own shape, 1px down at 45% black
    p.drawImage(QPointF(0, 0), glyph);
    p.end();
    QPixmap pm = QPixmap::fromImage(out);
    pm.setDevicePixelRatio(dpr);
    return pm;
  }

  bool addViceIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap) {
    if (!icon || !hasViceIcon(name)) return false;
    const QPixmap rest = viceIconPixmap(name, size, dpr, gap, {}, true);
    const QPixmap chosen = viceIconPixmap(name, size, dpr, gap, viceChosenSheen(viceTokensNow().pink), true);
    const QPixmap dead = viceIconPixmap(name, size, dpr, gap, VICE_DEAD_SHEEN, false);
    for (const QIcon::Mode mode : {QIcon::Normal, QIcon::Active, QIcon::Selected}) {
      icon->addPixmap(rest, mode, QIcon::Off);
      icon->addPixmap(chosen, mode, QIcon::On);
    }
    icon->addPixmap(dead, QIcon::Disabled, QIcon::Off);
    icon->addPixmap(dead, QIcon::Disabled, QIcon::On);
    return true;
  }

}  // namespace stencil::support
