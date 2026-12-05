// MainWindow GUI e2e — the context menu's checkbox and radio glyphs are files its stylesheet points
// at: they live in the window's own temp folder, not at a fixed name in the shared temp dir, and
// closing the window removes them.
#include "../../MainWindow.gui.hpp"
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theToggleGlyphsLeaveWithTheWindow() {
    auto* win = new MainWindow(nullptr, false);
    win->show();
    QVERIFY(QTest::qWaitForWindowExposed(win));
    QCheckBox* box = win->ctxMenu.tooltipEnableCheck;
    QVERIFY(box);
    static const QRegularExpression url(QStringLiteral("url\\(\"([^\"]+)\"\\)"));
    QStringList files;
    for (auto it = url.globalMatch(box->styleSheet()); it.hasNext();) files << it.next().captured(1);
    QCOMPARE(files.size(), 2);
    for (const QString& f : files) {
      QVERIFY2(QFileInfo::exists(f), qPrintable(f));
      QVERIFY2(QFileInfo(f).absolutePath() != QDir(QDir::tempPath()).absolutePath(),
               "a glyph at a fixed name in the shared temp dir");
    }
    delete win;
    for (const QString& f : files) QVERIFY2(!QFileInfo::exists(f), qPrintable("left behind: " + f));
    beat();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.themeGlyphFiles.gui.moc"
