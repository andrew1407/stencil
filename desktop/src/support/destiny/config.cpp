#include "config.hpp"

#include "../webcore/rules.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace stencil::support {

  namespace {
    constexpr char CRIMSON_PRESET[] = "#be123c";   // browser logo.js: the orb's red without an accent

    void readEmbers(const QJsonObject& o, DsEmberSpec& e) {
      e.count = o.value("count").toInt();
      e.seed = o.value("seed").toInt();
      readRange(o, "length", e.length);
      readRange(o, "width", e.width);
      readRange(o, "alpha", e.alpha);
      e.colors = jsonColorStops(o.value("colors").toArray());
    }

    DestinyImage readImage(const QJsonObject& img) {
      DestinyImage out;
      out.width = img.value("width").toInt(out.width);
      out.height = img.value("height").toInt(out.height);
      out.background = QColor(img.value("background").toString());
      const QJsonObject b = img.value("burst").toObject();
      readEmbers(b, out.burst);
      out.burst.cxShare = b.value("cxShare").toDouble();
      out.burst.cyShare = b.value("cyShare").toDouble();
      out.burst.rShare = b.value("rShare").toDouble();
      out.burst.innerShare = b.value("innerShare").toDouble();
      out.burst.swirl = b.value("swirl").toDouble();
      out.burst.jitter = b.value("jitter").toDouble();
      out.burst.glow = b.value("glow").toDouble();
      out.burst.glowAlpha = b.value("glowAlpha").toDouble();
      const QJsonObject s = img.value("sigil").toObject();
      out.sigil.rShare = s.value("rShare").toDouble();
      out.sigil.bandShare = s.value("bandShare").toDouble();
      out.sigil.dropShare = s.value("dropShare").toDouble();
      out.sigil.rim = QColor(s.value("rim").toString());
      out.sigil.rimWidth = s.value("rimWidth").toDouble();
      out.sigil.fill = jsonColorStops(s.value("fill").toArray());
      out.sigil.glow = QColor(s.value("glow").toString());
      out.sigil.glowShare = s.value("glowShare").toDouble();
      readEmbers(s.value("swirl").toObject(), out.sigil.swirl);
      const QJsonObject h = img.value("halo").toObject();
      out.halo.rShare = h.value("rShare").toDouble();
      out.halo.alpha = h.value("alpha").toDouble();
      out.halo.colors = jsonColorStops(h.value("colors").toArray());
      return out;
    }

    DestinyConfig parse() {
      DestinyConfig c;
      QFile f(QStringLiteral(":/config/destiny.json"));
      if (!f.open(QIODevice::ReadOnly)) return c;
      const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
      c.sceneVersion = root.value("sceneVersion").toInt(c.sceneVersion);
      c.image = readImage(root.value("image").toObject());
      c.word = jsonWordStyle(root.value("word").toObject(), 0.5, 0.1, 2);
      c.logoInner = root.value("logo").toObject().value("inner").toString();
      const QJsonObject icons = root.value("icons").toObject();
      c.icons.rim = icons.value("rim").toDouble(c.icons.rim);
      c.icons.cut = icons.value("cut").toDouble(c.icons.cut);
      c.icons.ink = icons.value("ink").toString();
      c.icons.sheen = jsonColorStops(icons.value("sheen").toArray());
      readSkinStrings(root, c.offToast, c.projectName, c.imageName);
      return c;
    }
  }  // namespace

  const DestinyConfig& destinyConfig() {
    static const DestinyConfig c = parse();
    return c;
  }

  QString destinyLogoArt(const QString& art, const QColor& accent) {
    QString out = art;
    return out.replace(QLatin1String("%1"), accent.isValid() ? accent.name() : QString::fromLatin1(CRIMSON_PRESET));
  }

  QString destinyLogoSvg(const QColor& accent) {
    return QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">%1</svg>)")
        .arg(destinyLogoArt(destinyConfig().logoInner, accent));
  }

  QVector<WordLine> destinyWordLines(int w, int h) { return wordLinesOf(w, h, webcoreWordGlyphs(), destinyConfig().word); }

}  // namespace stencil::support
