// MainWindow GUI e2e — FeelStencil's pictograms on its green keys: the Start ▶ and the page-fit glyph take the tile's
// white, as the browser's tiles do, never the page's dark ink; so does a window's ✕ Close.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/modal/modalChrome.hpp"

#include <QDialog>
#include <QPushButton>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // The glyph's ink in the key's left `span` px: white strokes, and none of the page's dark.
  static void checkWhiteGlyph(QWidget* key, int span, const char* what) {
    const QImage img = key->grab().toImage().scaled(key->size());
    int white = 0, dark = 0;
    for (int y = 4; y < img.height() - 4; ++y)
      for (int x = 4; x < std::min(span, img.width()); ++x) {
        const QColor c = img.pixelColor(x, y);
        if (std::min({c.red(), c.green(), c.blue()}) > 225) ++white;
        if (std::max({c.red(), c.green(), c.blue()}) < 70) ++dark;
      }
    QVERIFY2(white > 8 && dark == 0, qPrintable(QString("%1: %2 white, %3 dark px").arg(what).arg(white).arg(dark)));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); stencil::gui::fileStore::saveSkin(QString(), nullptr); }
  void cleanup() {
    if (support::isFeelStencil()) { support::setSkin(support::Skin::DEFAULT); support::applyFeelStencilLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  void theGreenKeysWearWhiteGlyphs() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    type(win, QStringLiteral("feelstencil"));
    QVERIFY(support::isFeelStencil());
    QTest::qWait(600);
    checkWhiteGlyph(win.tools.startDrawBtn, 34, "Start");
    checkWhiteGlyph(win.tools.pageFit, 40, "page fit");
    QDialog dlg(&win);
    stencil::gui::installModalChrome(&dlg, QString(), QStringLiteral("About"));
    dlg.resize(360, 200);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    auto* close = dlg.findChild<QPushButton*>(QStringLiteral("modalClosePill"));
    QVERIFY(close);
    checkWhiteGlyph(close, 26, "Close");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.feelKeyGlyphs.gui.moc"
