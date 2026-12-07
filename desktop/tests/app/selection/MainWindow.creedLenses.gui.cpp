// MainWindow GUI e2e — creed's round panel keys (browser css/creed/tiles.css #toggle-coord-panel): the points panel's fold
// chevron and its floating reopen key wear the keycap's fill inside the rim, with no dark line against the ring at
// rest or hovered, at 1x or 2x (user report: a near-black disc behind the chevron).
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

#include <QDir>

#include <cmath>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  // The darkest pixel in the band just inside the rim, and where it lies.
  struct Dark { int luma = 255; QPointF at; };
  static Dark darkestBand(QToolButton* b, qreal dpr, bool hot, const QString& shot) {
    b->setAttribute(Qt::WA_UnderMouse, hot);
    QImage img(b->size() * dpr, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(QColor(32, 64, 64));   // a mid sea under the key: its own dark shows against it
    b->render(&img, QPoint(), QRegion(), QWidget::DrawChildren);   // as on screen: the panel's own ground under the key
    b->setAttribute(Qt::WA_UnderMouse, false);
    if (const QString dir = qEnvironmentVariable("STENCIL_TIP_SHOTS"); !dir.isEmpty()) img.save(QDir(dir).filePath(shot));
    Dark out;
    const QPointF mid(b->width() / 2.0, b->height() / 2.0);
    // The rim is 2 px inside the 28 px key; the band is the 2.5 px of fill just inside it.
    const qreal outer = b->width() / 2.0 - 2.5, inner = outer - 2.5;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) {
        const QPointF p((x + 0.5) / dpr, (y + 0.5) / dpr);
        const qreal r = std::hypot(p.x() - mid.x(), p.y() - mid.y());
        if (r < inner || r >= outer) continue;
        if (const int l = qGray(img.pixel(x, y)); l < out.luma) out = {l, p};
      }
    return out;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (support::isCreed()) { support::setSkin(support::Skin::DEFAULT); support::applyCreedLook(false); }
    stencil::gui::fileStore::saveSkin({});
  }

  void creedsRoundPanelKeysHaveNoDarkBandInsideTheirRim() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    stencil::core::Line line;
    line.points = {{20, 20}, {60, 20}};
    openLoaded(win)->setLines({line});
    win.canvas->selectLineByIndex(0);
    win.parts.theme.toggleCreed();
    QVERIFY(support::isCreed());
    for (const bool open : {true, false}) {
      win.acts.panel->setChecked(open);
      settleLayout(&win, 120);
      QToolButton* key = open ? win.selPanel->findChild<QToolButton*>(QStringLiteral("panelCollapseBtn")) : win.tools.panelReopenBtn;
      QVERIFY(key && key->isVisible());
      for (const qreal dpr : {1.0, 2.0})
        for (const bool hot : {false, true}) {
          const QString what = QStringLiteral("%1 %2 @%3x").arg(open ? "fold" : "reopen", hot ? "hovered" : "at rest").arg(dpr);
          const Dark d = darkestBand(key, dpr, hot, QStringLiteral("creed-%1-%2-%3x.png").arg(open ? "fold" : "reopen", hot ? "hot" : "rest").arg(dpr));
          // The keycap's foot (--cr-cap's rgba(4, 10, 11, .92)) reads 13 here; the straight bevel's black foot line, cut
          // across the ring, read 5.
          QVERIFY2(d.luma >= 11, qPrintable(QStringLiteral("%1: a near-black pixel (gray %2) at %3, %4 just inside the rim")
                                                .arg(what).arg(d.luma).arg(d.at.x()).arg(d.at.y())));
        }
    }
    win.parts.theme.toggleCreed();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.creedLenses.gui.moc"
