#include "config.hpp"

#include "../webcore/rules.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <utility>

namespace stencil::support {

  namespace {
    constexpr char BLUE_PRESET[] = "#2563eb";   // browser logo.js: the glow's blue without an accent

    CrScatter readScatter(const QJsonObject& o, const char* sizeKey) {
      CrScatter s;
      s.count = o.value("count").toInt();
      s.seed = o.value("seed").toInt();
      readRange(o, sizeKey, s.size);
      readRange(o, "alpha", s.alpha);
      readRange(o, "yShare", s.yShare);
      s.color = QColor(o.value("color").toString());
      return s;
    }

    CreedImage readImage(const QJsonObject& img) {
      CreedImage out;
      out.width = img.value("width").toInt(out.width);
      out.height = img.value("height").toInt(out.height);
      out.sky = jsonColorStops(img.value("sky").toArray());
      out.horizonShare = img.value("horizonShare").toDouble(out.horizonShare);
      out.haze = readScatter(img.value("haze").toObject(), "rShare");
      out.bokeh = readScatter(img.value("bokeh").toObject(), "r");
      const QJsonObject s = img.value("sea").toObject();
      out.sea.count = s.value("count").toInt();
      out.sea.seed = s.value("seed").toInt();
      readRange(s, "depth", out.sea.depth);
      out.sea.spread = s.value("spread").toDouble();
      readRange(s, "size", out.sea.size);
      readRange(s, "alpha", out.sea.alpha);
      out.sea.glow = s.value("glow").toDouble();
      out.sea.glowAlpha = s.value("glowAlpha").toDouble();
      out.sea.colors = jsonColorStops(s.value("colors").toArray());
      const QJsonObject g = img.value("glow").toObject();
      out.glow = {QColor(g.value("color").toString()), g.value("heightShare").toDouble(), g.value("alpha").toDouble(),
                  g.value("lineAlpha").toDouble()};
      return out;
    }

    CreedField readField(const QJsonObject& f) {
      CreedField out;
      out.count = f.value("count").toInt();
      out.seed = f.value("seed").toInt();
      out.sprites = f.value("sprites").toInt(out.sprites);
      const std::pair<const char*, double*> keys[] = {
          {"spread", &out.spread}, {"eye", &out.eye}, {"horizonShare", &out.horizonShare}, {"focalShare", &out.focalShare},
          {"speed", &out.speed}, {"drift", &out.drift}, {"slab", &out.slab}, {"fadeFar", &out.fadeFar}, {"fadeNear", &out.fadeNear},
          {"softPx", &out.softPx}, {"softAlpha", &out.softAlpha}, {"dprMax", &out.dprMax}};
      for (const auto& [key, at] : keys)
        *at = f.value(QLatin1String(key)).toDouble(*at);
      readRange(f, "depth", out.depth);
      readRange(f, "size", out.size);
      readRange(f, "alpha", out.alpha);
      for (const QJsonValue& v : f.value("waves").toArray()) {
        const QJsonObject w = v.toObject();
        out.waves.push_back({w.value("amp").toDouble(), w.value("kx").toDouble(), w.value("kz").toDouble(), w.value("hz").toDouble()});
      }
      const QJsonObject swell = f.value("swell").toObject(), bob = f.value("bob").toObject();
      out.swellPx = swell.value("px").toDouble();
      out.swellLength = swell.value("length").toDouble(1);
      out.swellHz = swell.value("hz").toDouble();
      out.bobPx = bob.value("px").toDouble();
      out.bobHz = bob.value("hz").toDouble();
      out.colors = jsonColorStops(f.value("colors").toArray());
      return out;
    }

    CreedConfig parse() {
      CreedConfig c;
      QFile file(QStringLiteral(":/config/creed.json"));
      if (!file.open(QIODevice::ReadOnly)) return c;
      const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
      c.sceneVersion = root.value("sceneVersion").toInt(c.sceneVersion);
      const QJsonObject motes = root.value("motes").toObject(), d = motes.value("drift").toObject();
      c.moteColor = QColor(motes.value("color").toString());
      c.drift.tile = d.value("tile").toInt(c.drift.tile);
      c.drift.count = d.value("count").toInt();
      c.drift.seed = d.value("seed").toInt();
      readRange(d, "r", c.drift.r);
      readRange(d, "alpha", c.drift.alpha);
      c.drift.blur = d.value("blur").toDouble();
      c.image = readImage(root.value("image").toObject());
      c.field = readField(root.value("field").toObject());
      c.word = jsonWordStyle(root.value("word").toObject(), 0.5, 0.1, 2);
      const QJsonObject logo = root.value("logo").toObject();
      c.crest = jsonStrings(logo.value("crest").toArray());
      c.logoInner = logo.value("inner").toString();
      readSkinStrings(root, c.offToast, c.projectName, c.imageName);
      return c;
    }
  }  // namespace

  const CreedConfig& creedConfig() {
    static const CreedConfig c = parse();
    return c;
  }

  QString creedCrestPaths() {
    QString out;
    for (const QString& d : creedConfig().crest) out += QStringLiteral(R"(<path d="%1"/>)").arg(d);
    return out;
  }

  QString creedLogoArt(const QString& art, const QColor& accent) {
    QString out = art;
    out.replace(QLatin1String("%1"), accent.isValid() ? accent.name() : QString::fromLatin1(BLUE_PRESET));
    return out.replace(QLatin1String("%2"), creedCrestPaths());
  }

  QString creedLogoSvg(const QColor& accent) {
    return QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">%1</svg>)")
        .arg(creedLogoArt(creedConfig().logoInner, accent));
  }

  QVector<WordLine> creedWordLines(int w, int h) { return wordLinesOf(w, h, webcoreWordGlyphs(), creedConfig().word); }

}  // namespace stencil::support
