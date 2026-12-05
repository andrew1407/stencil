// MainWindow GUI e2e — The selected line's colour swatches keep their own 46x26 through every skin round trip: a skin
// sheet's min-height floors them while worn, and Qt leaves that floor behind when it goes (support/sheets/pinnedSize).
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"

#include <QDir>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QStringList sizes(MainWindow& win) {
    QStringList out;
    for (const char* name : {"selectedLineColorSwatch", "selectedLinePointSwatch", "selectedLineFillSwatch"})
      for (QWidget* s : win.findChildren<QWidget*>(QLatin1String(name)))
        out << QStringLiteral("%1 min %2x%3 max %4x%5").arg(name).arg(s->minimumWidth()).arg(s->minimumHeight())
                   .arg(s->maximumWidth()).arg(s->maximumHeight());
    return out;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::gui::fileStore::saveSkin({}); }

  void swatchesKeepTheirSizeThroughEverySkin() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    const QStringList before = sizes(win);
    QCOMPARE(before.size(), 3);
    QWidget* swatch = win.findChild<QWidget*>(QStringLiteral("selectedLineColorSwatch"));
    const QImage was = swatch->grab().toImage();
    auto& t = win.parts.theme;
    for (auto toggle : {&stencil::gui::ThemePainter::toggleWebcore, &stencil::gui::ThemePainter::toggleAqua,
                        &stencil::gui::ThemePainter::toggleRetrowave, &stencil::gui::ThemePainter::toggleVice}) {
      (t.*toggle)(false);
      QTest::qWait(30);
      (t.*toggle)(false);
      QTest::qWait(30);
      QCOMPARE(sizes(win), before);
    }
    const QString dir = qEnvironmentVariable("STENCIL_TIP_SHOTS");
    if (!dir.isEmpty()) {
      was.save(QDir(dir).filePath("swatch-before-desktop.png"));
      swatch->grab().save(QDir(dir).filePath("swatch-after-round-trips-desktop.png"));
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.swatchSkinSize.gui.moc"
