// The chat's dock zones (app/meta/dockZoneRule.hpp) over the shared corpus common/fixtures/chat/dockZones.json,
// which the browser's dockZoneFor walks too; then the overlay arming a band the dragged window overlaps with the
// cursor outside it, and of two bands the one nearer the cursor.
#include "dockZoneRule.hpp"
#include "DockZonesOverlay.hpp"

#include <QApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "../../support/check.hpp"

using namespace stencil::gui;

namespace {
  int zoneIndex(const QJsonValue& v) {
    const QString s = v.toString();
    return s == "left" ? 0 : s == "right" ? 1 : s == "top" ? 2 : s == "bottom" ? 3 : -1;
  }
  void walkCorpus() {
    QFile f(QStringLiteral(STENCIL_CORPUS_DIR "/chat/dockZones.json"));
    check(f.open(QIODevice::ReadOnly), "the dock-zone corpus opens");
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    const double band = root["band"].toDouble();
    const QSizeF area(root["area"]["w"].toDouble(), root["area"]["h"].toDouble());
    const QJsonArray cases = root["cases"].toArray();
    check(band == 72 && cases.size() >= 10, "the corpus holds the 72 px band and its cases");
    for (const QJsonValue& v : cases) {
      const QJsonObject c = v.toObject();
      std::optional<QRectF> win;
      if (c["window"].isObject()) {
        const QJsonObject r = c["window"].toObject();
        win = QRectF(r["x"].toDouble(), r["y"].toDouble(), r["w"].toDouble(), r["h"].toDouble());
      }
      const QPointF cursor(c["cursor"]["x"].toDouble(), c["cursor"]["y"].toDouble());
      const QByteArray name = c["name"].toString().toUtf8();
      check(dockZoneFor(win, cursor, area, band) == zoneIndex(c["zone"]), name.constData());
    }
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  walkCorpus();

  QWidget window;
  window.setGeometry(100, 100, 1000, 800);
  auto* zones = new DockZonesOverlay(&window);
  zones->setGeometry(0, 0, 1000, 800);
  const QPoint o = window.mapToGlobal(QPoint(0, 0));
  const QRect overLeft = QRect(40, 200, 360, 300).translated(o);
  check(zones->zoneFor(o + QPoint(220, 214), overLeft) == 0, "a window over the left band arms it, the cursor outside");
  check(zones->zoneAt(o + QPoint(220, 214)) == -1, "an icon drag at the same point arms nothing");
  const QRect leftAndBottom = QRect(50, 600, 360, 180).translated(o);
  check(zones->zoneFor(o + QPoint(300, 700), leftAndBottom) == 3, "over left and bottom: the bottom, nearer the cursor");
  check(zones->zoneFor(o + QPoint(60, 610), leftAndBottom) == 0, "…and the left once the cursor is nearer it");
  return failures ? 1 : 0;
}
