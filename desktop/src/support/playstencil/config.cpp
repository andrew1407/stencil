#include "config.hpp"

#include "../webcore/rules.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>

namespace stencil::support {

  namespace {
    constexpr char BLUE_PRESET[] = "#2563eb";   // browser logo.js: the wash without an accent
    constexpr char PALE_INK[] = "#3a3f48";      // logo.js PALE_INK

    PsWave readWave(const QJsonObject& o) {
      return {o.value("amp").toDouble(), o.value("k").toDouble(), o.value("hz").toDouble(), o.value("phase").toDouble()};
    }

    PsRibbon readRibbon(const QJsonObject& o) {
      PsRibbon r;
      r.strands = o.value("strands").toInt();
      r.yShare = o.value("yShare").toDouble(r.yShare);
      r.alpha = o.value("alpha").toDouble();
      r.width = o.value("width").toDouble(r.width);
      for (const QJsonValue& w : o.value("waves").toArray()) r.waves.push_back(readWave(w.toObject()));
      readRange(o, "spreadShare", r.spreadShare);
      r.spread = readWave(o.value("spread").toObject());
      const QJsonObject twist = o.value("twist").toObject(), glow = o.value("glow").toObject();
      r.twistK = twist.value("k").toDouble();
      r.twistHz = twist.value("hz").toDouble();
      r.twistTurns = twist.value("turns").toDouble();
      r.glowWidthShare = glow.value("widthShare").toDouble();
      r.glowAlpha = glow.value("alpha").toDouble();
      return r;
    }

    PsWaveSpec readWaveSpec(const QJsonObject& o) {
      PsWaveSpec w;
      w.steps = o.value("steps").toInt(w.steps);
      w.dprMax = o.value("dprMax").toDouble(w.dprMax);
      for (const QJsonValue& r : o.value("ribbons").toArray()) w.ribbons.push_back(readRibbon(r.toObject()));
      const QJsonObject s = o.value("sparkles").toObject();
      w.sparkles.count = s.value("count").toInt();
      w.sparkles.seed = s.value("seed").toInt();
      readRange(s, "r", w.sparkles.r);
      readRange(s, "alpha", w.sparkles.alpha);
      readRange(s, "hz", w.sparkles.hz);
      w.sparkles.spreadShare = s.value("spreadShare").toDouble();
      w.sparkles.drift = s.value("drift").toDouble();
      return w;
    }

    PlayStencilConfig parse() {
      PlayStencilConfig c;
      QFile file(QStringLiteral(":/config/playstencil.json"));
      if (!file.open(QIODevice::ReadOnly)) return c;
      const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
      c.sceneVersion = root.value("sceneVersion").toInt(c.sceneVersion);
      const QJsonObject pale = root.value("pale").toObject();
      c.paleFloor = pale.value("floor").toInt(c.paleFloor);
      c.paleSpread = pale.value("spread").toInt(c.paleSpread);
      c.wave = readWaveSpec(root.value("wave").toObject());
      const QJsonObject img = root.value("image").toObject();
      c.width = img.value("width").toInt(c.width);
      c.height = img.value("height").toInt(c.height);
      c.imageT = img.value("t").toDouble();
      c.sky = jsonColorStops(img.value("sky").toArray());
      const QJsonObject word = root.value("word").toObject();
      c.word = webcoreWordGlyphs();
      c.word.text = word.value("text").toString();
      readWordGlyphs(word.value("glyphs").toObject(), c.word.glyphs);
      c.wordStyle = jsonWordStyle(word, 0.8, 0.28, 2);
      c.logoInner = root.value("logo").toObject().value("inner").toString();
      readSkinStrings(root, c.offToast, c.projectName, c.imageName);
      return c;
    }

    // [r, g, b] of '#rrggbb', or none.
    bool channels(const QString& hex, int (&out)[3]) {
      static const QRegularExpression SIX(QStringLiteral("^#([0-9a-fA-F]{6})$"));
      const QRegularExpressionMatch m = SIX.match(hex.trimmed());
      if (!m.hasMatch()) return false;
      for (int i = 0; i < 3; ++i) out[i] = m.captured(1).mid(2 * i, 2).toInt(nullptr, 16);
      return true;
    }
  }  // namespace

  const PlayStencilConfig& playStencilConfig() {
    static const PlayStencilConfig c = parse();
    return c;
  }

  QString psGroundHex(const QString& hex) {
    int ch[3];
    return channels(hex, ch) ? hex.trimmed().toLower() : QString();
  }

  bool psIsPale(const QString& hex) {
    int ch[3];
    if (!channels(hex, ch)) return false;
    const auto [lo, hi] = std::minmax({ch[0], ch[1], ch[2]});
    return lo >= playStencilConfig().paleFloor && hi - lo <= playStencilConfig().paleSpread;
  }

  QString playStencilLogoArt(const QString& art, const QString& accent) {
    const QString ground = psGroundHex(accent);
    QString out = art;
    out.replace(QLatin1String("%1"), ground.isEmpty() ? QString::fromLatin1(BLUE_PRESET) : ground);
    return out.replace(QLatin1String("%2"), psIsPale(accent) ? QString::fromLatin1(PALE_INK) : QStringLiteral("#ffffff"));
  }

  QString playStencilLogoSvg(const QColor& accent) {
    return QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">%1</svg>)")
        .arg(playStencilLogoArt(playStencilConfig().logoInner, accent.isValid() ? accent.name() : QString()));
  }

  QVector<WordLine> playStencilWordLines(int w, int h) {
    const PlayStencilConfig& c = playStencilConfig();
    QVector<WordLine> lines = wordLinesOf(w, h, c.word, c.wordStyle);
    lines.erase(std::remove_if(lines.begin(), lines.end(), [](const WordLine& l) { return l.points.isEmpty(); }), lines.end());
    return lines;
  }

}  // namespace stencil::support
