#include "map.hpp"

#include "../webcore/rules.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>

namespace stencil::support {

  namespace {
    constexpr char PINK_PRESET[] = "#ec4899";   // browser logo.js: the S's pink without an accent

    ViceConfig parse() {
      ViceConfig c;
      QFile f(QStringLiteral(":/config/vice.json"));
      if (!f.open(QIODevice::ReadOnly)) return c;
      const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
      c.sceneVersion = root.value("sceneVersion").toInt(c.sceneVersion);
      const QJsonObject img = root.value("image").toObject();
      c.width = img.value("width").toInt(c.width);
      c.height = img.value("height").toInt(c.height);
      c.src = img.value("src").toString();
      c.sea = QColor(img.value("sea").toString());
      const QJsonObject w = root.value("word").toObject();
      c.word = WordStyle{w.value("widthShare").toDouble(0.5), w.value("centerYShare").toDouble(0.06),
                         jsonStrings(w.value("colors").toArray()), w.value("stroke").toString(), w.value("thickness").toDouble(2)};
      c.logoInner = root.value("logo").toObject().value("inner").toString();
      const QJsonObject s = root.value("strings").toObject();
      c.offToast = s.value("off").toString();
      c.projectName = s.value("project").toString();
      c.imageName = s.value("imageName").toString();
      return c;
    }
  }  // namespace

  const ViceConfig& viceConfig() {
    static const ViceConfig c = parse();
    return c;
  }

  QString viceLogoArt(const QString& art, const QColor& accent) {
    QString out = art;
    return out.replace(QLatin1String("%1"), accent.isValid() ? accent.name() : QString::fromLatin1(PINK_PRESET));
  }

  QString viceLogoSvg(const QColor& accent) {
    return QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">%1</svg>)")
        .arg(viceLogoArt(viceConfig().logoInner, accent));
  }

  QVector<WordLine> viceWordLines(int w, int h) { return wordLinesOf(w, h, webcoreWordGlyphs(), viceConfig().word); }

  QImage paintViceSea() {
    const ViceConfig& c = viceConfig();
    QImage img(c.width, c.height, QImage::Format_RGB32);
    img.fill(c.sea);
    return img;
  }

  QImage paintViceImage() {
    QImage map(QStringLiteral(":/vice/map.jpg"));
    if (map.isNull()) return paintViceSea();
    return map.convertToFormat(QImage::Format_RGB32);
  }

}  // namespace stencil::support
