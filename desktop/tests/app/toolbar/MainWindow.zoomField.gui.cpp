// MainWindow GUI e2e — The zoom % field is a field like Thickness: as tall and in its font size in every skin, as the
// browser's #zoom-input takes the shared input face (app/toolbar/ToolbarBuilderPage.cpp ZoomFieldHeight).
#include "../../MainWindow.gui.hpp"
#include "../../MainWindowSkin.gui.hpp"

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // The zoom % field is a field like Thickness: as tall, with its frame and font size, in every skin (user report).
  void theZoomFieldStandsAsTallAsThickness() {
    MainWindow win(nullptr, false);
    win.resize(1600, 1000);
    QVERIFY(shown(win));
    openLoaded(win);
    QStringList off;
    for (const support::SkinName& n : support::SKIN_NAMES) {
      win.parts.theme.toggleSkin(n.skin);
      QTest::qWait(150);
      const int zoom = win.zoom->height(), thick = win.tools.lineThickness->height();
      const int zf = QFontInfo(win.zoom->lineEdit()->font()).pixelSize();
      const int tf = QFontInfo(win.tools.lineThickness->font()).pixelSize();
      if (zoom != thick || zf != tf) off << QStringLiteral("%1: %2px/%3 vs %4px/%5").arg(n.name).arg(zoom).arg(zf).arg(thick).arg(tf);
      win.parts.theme.toggleSkin(n.skin);
      QTest::qWait(50);
    }
    const int zoom = win.zoom->height(), thick = win.tools.lineThickness->height();
    if (zoom != thick) off << QStringLiteral("default: %1px vs %2px").arg(zoom).arg(thick);
    QVERIFY2(off.isEmpty(), qPrintable(off.join(QStringLiteral("; "))));
  }

};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.zoomField.gui.moc"
