#include "config.hpp"

#include "../webcore/rules.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QRegularExpression>

#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double MIN_WHITE_CONTRAST = 2.2;   // rules.js: white on a tile until it falls under this
    constexpr double ORB_LUMINANCE = 0.73;       // logo.js: the orb's silver (#dcdfe2)
    constexpr double MIN_MARK_CONTRAST = 1.6;
    constexpr char ON_ACCENT_DARK[] = "#1a1a1a";

    FeelStencilConfig parse() {
      FeelStencilConfig c;
      QFile file(QStringLiteral(":/config/feelstencil.json"));
      if (!file.open(QIODevice::ReadOnly)) return c;
      const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
      c.sceneVersion = root.value("sceneVersion").toInt(c.sceneVersion);
      const QJsonObject img = root.value("image").toObject();
      c.width = img.value("width").toInt(c.width);
      c.height = img.value("height").toInt(c.height);
      c.ground = jsonColorStops(img.value("ground").toArray());
      const QJsonArray tile = img.value("tile").toArray();
      c.tile[0] = tile.at(0).toString(), c.tile[1] = tile.at(1).toString();
      c.dark = img.value("dark").toString();
      c.pivots = jsonStrings(img.value("pivots").toArray());
      c.pivotYShare = img.value("pivotYShare").toDouble();
      for (const QJsonValue& v : img.value("tiles").toArray()) {
        const QJsonObject o = v.toObject();
        FlTile t;
        const QJsonArray r = o.value("rect").toArray();
        for (int i = 0; i < 4; ++i) t.rect[i] = r.at(i).toDouble();
        t.label = o.value("label").toString(), t.dark = o.value("dark").toBool(), t.focus = o.value("focus").toBool();
        c.tiles.push_back(t);
      }
      const QJsonObject orb = img.value("orb").toObject(), caption = img.value("caption").toObject();
      c.orbX = orb.value("xShare").toDouble(c.orbX), c.orbY = orb.value("yShare").toDouble(c.orbY), c.orbR = orb.value("rShare").toDouble(c.orbR);
      c.caption = caption.value("text").toString(), c.captionY = caption.value("yShare").toDouble(c.captionY);
      const QJsonObject word = root.value("word").toObject();
      for (const QJsonValue& v : word.value("lines").toArray())
        c.lines.push_back({v.toObject().value("text").toString(), v.toObject().value("centerYShare").toDouble()});
      c.cellShare = word.value("cellShare").toDouble();
      c.word = webcoreWordGlyphs();
      readWordGlyphs(word.value("glyphs").toObject(), c.word.glyphs);
      c.wordStyle = jsonWordStyle(word, 0.8, 0.5, 2);
      c.logoInner = root.value("logo").toObject().value("inner").toString();
      readSkinStrings(root, c.offToast, c.projectName, c.imageName);
      return c;
    }
    double toLinear(double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); }
  }  // namespace

  const FeelStencilConfig& feelStencilConfig() {
    static const FeelStencilConfig c = parse();
    return c;
  }

  QString flTileHex(const QString& hex) {
    static const QRegularExpression SIX(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    const QString s = hex.trimmed();
    return SIX.match(s).hasMatch() ? s.toLower() : QString();
  }

  double flLuminance(const QColor& c) {
    return 0.2126 * toLinear(c.redF()) + 0.7152 * toLinear(c.greenF()) + 0.0722 * toLinear(c.blueF());
  }

  QColor flTileInk(const QString& hex) {
    const QString tile = flTileHex(hex);
    const double l = flLuminance(QColor(tile.isEmpty() ? QString::fromLatin1(FL_DEFAULT_TILE) : tile));
    return 1.05 / (l + 0.05) < MIN_WHITE_CONTRAST ? QColor(ON_ACCENT_DARK) : QColor(Qt::white);
  }

  QVector<FlTileRect> flTileRects(int w, int h) {
    QVector<FlTileRect> out;
    for (const FlTile& t : feelStencilConfig().tiles)
      out.push_back({QRectF(round2(t.rect[0] * w), round2(t.rect[1] * h), round2(t.rect[2] * w), round2(t.rect[3] * h)), t.label, t.dark, t.focus});
    return out;
  }

  QVector<WordLine> feelStencilWordLines(int w, int h) {
    const FeelStencilConfig& c = feelStencilConfig();
    QVector<WordLine> out;
    for (const FlWordLine& line : c.lines) {
      const int n = int(line.text.size());
      WordGlyphs word = c.word;
      word.text = line.text;
      WordStyle style = c.wordStyle;
      style.widthShare = (n * word.gridW + (n - 1) * word.gapCells) * c.cellShare;
      style.centerYShare = line.centerYShare;
      out += wordLinesOf(w, h, word, style);
    }
    return out;
  }

  QString feelStencilLogoArt(const QString& art, const QString& accent) {
    const QString tile = flTileHex(accent).isEmpty() ? QString::fromLatin1(FL_DEFAULT_TILE) : flTileHex(accent);
    const bool melts = (ORB_LUMINANCE + 0.05) / (flLuminance(QColor(tile)) + 0.05) < MIN_MARK_CONTRAST;
    QString out = art;
    return out.replace(QLatin1String("%1"), melts ? QString::fromLatin1(ON_ACCENT_DARK) : tile);
  }

  QString feelStencilLogoSvg(const QColor& accent) {
    return QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">%1</svg>)")
        .arg(feelStencilLogoArt(feelStencilConfig().logoInner, accent.isValid() ? accent.name() : QString()));
  }

}  // namespace stencil::support
