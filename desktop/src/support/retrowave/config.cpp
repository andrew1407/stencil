#include "config.hpp"

#include "../theme/accentDefaults.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace stencil::support {

  namespace {
    RwStops stopsOf(const QJsonArray& a) {
      RwStops out;
      for (const QJsonValue& v : a) out.push_back({QColor(v.toArray().at(0).toString()), v.toArray().at(1).toDouble()});
      return out;
    }

    QVector<QPointF> pointsOf(const QJsonArray& a) {
      QVector<QPointF> out;
      for (const QJsonValue& v : a) out.push_back(QPointF(v.toArray().at(0).toDouble(), v.toArray().at(1).toDouble()));
      return out;
    }

    RwRidges ridgesOf(const QJsonObject& o) {
      RwRidges r{QColor(o.value("fill").toString()), QColor(o.value("edge").toString()), QColor(o.value("wire").toString()), {}};
      for (const QJsonValue& v : o.value("ridges").toArray()) r.ridges.push_back(pointsOf(v.toArray()));
      return r;
    }

    void readSun(const QJsonObject& s, RetrowaveImage& m) {
      m.sunCx = s.value("cxShare").toDouble(m.sunCx);
      m.sunCy = s.value("cyShare").toDouble(m.sunCy);
      m.sunR = s.value("rShare").toDouble(m.sunR);
      m.sunStops = stopsOf(s.value("stops").toArray());
      m.sunGlow = QColor(s.value("glow").toString());
      m.sunGlowShare = s.value("glowShare").toDouble(m.sunGlowShare);
      m.sunBands = s.value("bands").toInt();
      m.bandFromShare = s.value("bandFromShare").toDouble();
      m.bandMinShare = s.value("bandMinShare").toDouble();
      m.bandMaxShare = s.value("bandMaxShare").toDouble();
    }

    void readGround(const QJsonObject& i, RetrowaveImage& m) {
      const QJsonObject palm = i.value("palm").toObject();
      m.palmColor = QColor(palm.value("color").toString());
      m.fronds = palm.value("fronds").toInt(m.fronds);
      m.frondShare = palm.value("frondShare").toDouble(m.frondShare);
      for (const QJsonValue& v : i.value("palms").toArray()) {
        const QJsonObject p = v.toObject();
        m.palms.push_back({p.value("xShare").toDouble(), p.value("yShare").toDouble(), p.value("hShare").toDouble(),
                           p.value("lean").toDouble()});
      }
      const QJsonObject tri = i.value("triangles").toObject();
      m.triColor = QColor(tri.value("color").toString());
      m.triGlow = QColor(tri.value("glow").toString());
      for (const QJsonValue& v : tri.value("shapes").toArray()) m.triangles.push_back(pointsOf(v.toArray()));
      m.floor = stopsOf(i.value("floor").toArray());
      const QJsonObject g = i.value("grid").toObject();
      m.gridColor = QColor(g.value("color").toString());
      m.gridCenter = QColor(g.value("center").toString());
      m.gridGlow = QColor(g.value("glow").toString());
      m.centerRays = g.value("centerRays").toInt(m.centerRays);
      m.rows = g.value("rows").toInt(m.rows);
      m.cols = g.value("cols").toInt(m.cols);
      m.lineWidth = g.value("lineWidth").toDouble(m.lineWidth);
      m.glowWidth = g.value("glowWidth").toDouble(m.glowWidth);
      m.horizon = QColor(i.value("horizon").toString());
    }

    RetrowaveImage imageOf(const QJsonObject& i) {
      RetrowaveImage m;
      m.width = i.value("width").toInt(m.width);
      m.height = i.value("height").toInt(m.height);
      m.horizonShare = i.value("horizonShare").toDouble(m.horizonShare);
      m.sky = stopsOf(i.value("sky").toArray());
      const QJsonObject stars = i.value("stars").toObject();
      m.starCount = stars.value("count").toInt();
      m.starSeed = stars.value("seed").toInt();
      m.starColor = QColor(stars.value("color").toString());
      m.starMaxShare = stars.value("maxShare").toDouble(m.starMaxShare);
      m.sparkles = stars.value("sparkles").toInt();
      readSun(i.value("sun").toObject(), m);
      m.mountains = ridgesOf(i.value("mountains").toObject());
      m.hills = ridgesOf(i.value("hills").toObject());
      readGround(i, m);
      return m;
    }

    RetrowaveConfig parse() {
      RetrowaveConfig c;
      QFile f(QStringLiteral(":/config/retrowave.json"));
      if (!f.open(QIODevice::ReadOnly)) return c;
      const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
      c.sceneVersion = root.value("sceneVersion").toInt(c.sceneVersion);
      c.image = imageOf(root.value("image").toObject());
      const QJsonObject w = root.value("word").toObject();
      c.word = WordStyle{w.value("widthShare").toDouble(0.6), w.value("centerYShare").toDouble(0.12),
                         jsonStrings(w.value("colors").toArray()), w.value("stroke").toString(), w.value("thickness").toDouble(3)};
      c.logoInner = root.value("logo").toObject().value("inner").toString();
      const QJsonObject icons = root.value("icons").toObject();
      const QJsonArray halo = icons.value("halo").toArray(), core = icons.value("core").toArray();
      c.haloWidth = halo.at(0).toDouble(c.haloWidth);
      c.haloAlpha = halo.at(1).toDouble(c.haloAlpha);
      c.tubeWidth = icons.value("tube").toDouble(c.tubeWidth);
      c.coreWidth = core.at(0).toDouble(c.coreWidth);
      c.coreAlpha = core.at(1).toDouble(c.coreAlpha);
      const QJsonObject s = root.value("strings").toObject();
      c.offToast = s.value("off").toString();
      c.projectName = s.value("project").toString();
      c.imageName = s.value("imageName").toString();
      return c;
    }
  }  // namespace

  const RetrowaveConfig& retrowaveConfig() {
    static const RetrowaveConfig c = parse();
    return c;
  }

  QString retrowaveLogoSvg(const QColor& accent) {
    QString inner = retrowaveConfig().logoInner;
    inner.replace(QLatin1String("%1"), accent.isValid() ? accent.name() : QString::fromLatin1(stencil::gui::DEFAULT_ACCENT_HEX));
    return QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">%1</svg>)").arg(inner);
  }

}  // namespace stencil::support
