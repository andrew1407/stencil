// MainWindow GUI e2e — Page fit: the Edit row's two combos, the crop button they hide, the picture
// they frame (crop cuts it to the page, any other fit keeps all of it) and every page number they re-map.
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "ChatPlanTarget.hpp"

#include <cmath>

using namespace stencil;
using stencil::gui::fileStore::buildLayoutJson;

namespace {
  bool near(double got, double want) { return std::fabs(got - want) < 1e-9; }

  void pick(QComboBox* combo, const char* key) {
    const int i = combo->findData(QString::fromLatin1(key));
    QVERIFY2(i >= 0, key);
    combo->setCurrentIndex(i);
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // The landscape-shaped picture on A4: crop cuts it to the page lying on its side; every other fit shows
  // all of it, a portrait fit stretching each axis onto the standing page, a place fit at its anchor.
  void pageFitRemapsThePageAndFramesThePicture() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    // A4 before the picture opens, so its crop is A4's default whatever page a previous run left saved.
    pick(win.units.pageSize, "A4");
    pick(win.tools.pageFit, "crop");
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    win.settings.allowFormulas = false;
    QCOMPARE(win.settings.pageFit, QStringLiteral("crop"));
    const double cw = win.canvas->imageWidth(), ch = win.canvas->imageHeight();
    QVERIFY(cw > ch);
    const core::Point crop = win.pageCoords(120, 80);
    const core::Point raw = core::pixelToPageRaw(120, 80, {29.7, 21.0}, int(cw), int(ch));
    QVERIFY2(crop.x == raw.x && crop.y == raw.y, "crop is today's mapping, bit for bit");

    pick(win.tools.pageFit, "fitPortrait");
    QCOMPARE(win.settings.pageFit, QStringLiteral("fitPortrait"));
    const QSize whole = win.canvas->effectiveOriginalImage().size();
    const double iw = whole.width(), ih = whole.height();
    QVERIFY2(win.canvas->imageWidth() == iw && win.canvas->imageHeight() == ih, "a fit shows the whole picture");
    QVERIFY(near(win.currentPageDimensions().width, 21.0) && near(win.currentPageDimensions().height, 29.7));
    QVERIFY2(near(win.pageCoords(120, 80).x, 21.0 / iw * 120) && near(win.pageCoords(120, 80).y, 29.7 / ih * 80),
             "a fit stretches each axis onto the standing page");

    pick(win.tools.pageFit, "placePortrait");
    pick(win.tools.pageAnchor, "topLeft");
    QVERIFY(win.canvas->imageWidth() == iw && win.canvas->imageHeight() == ih);
    const double s = std::min(21.0 / iw, 29.7 / ih);
    QVERIFY2(near(win.pageCoords(120, 80).x, s * 120) && near(win.pageCoords(120, 80).y, s * 80),
             "a place fit keeps one scale, flush with the top-left anchor");
    pick(win.tools.pageAnchor, "bottomRight");
    QCOMPARE(win.settings.pageAnchor, QStringLiteral("bottomRight"));
    QVERIFY2(near(win.pageCoords(0, 0).x, 21.0 - iw * s) && near(win.pageCoords(0, 0).y, 29.7 - ih * s),
             "…and the bottom-right anchor puts the leftover page before it");

    pick(win.tools.pageFit, "crop");
    QVERIFY2(win.canvas->imageWidth() == cw && win.canvas->imageHeight() == ch, "back to crop cuts it again");
    pick(win.tools.pageAnchor, "center");
  }

  // Crop shows the crop button, a place fit swaps the anchor combo in its place, a fit shows neither.
  void theCropButtonAndTheAnchorFollowTheFit() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    QVERIFY(win.tools.cropBtn && win.tools.pageFit && win.tools.pageAnchor);
    QCOMPARE(win.tools.pageFit->count(), 5);
    QCOMPARE(win.tools.pageAnchor->count(), 9);
    QCOMPARE(win.tools.pageFit->itemText(1), QStringLiteral("Fit portrait"));
    QCOMPARE(win.tools.pageAnchor->itemText(1), QStringLiteral("Bottom left"));
    QVERIFY(!win.tools.pageFit->itemIcon(0).isNull());
    QVERIFY2(win.tools.pageFit->x() > win.tools.imageFilter->x(), "after the image filter");

    pick(win.tools.pageFit, "crop");
    QTRY_VERIFY(win.tools.cropBtn->isVisible());
    QVERIFY(!win.tools.pageAnchor->isVisible());
    pick(win.tools.pageFit, "placeLandscape");
    QTRY_VERIFY(win.tools.pageAnchor->isVisible());
    QTRY_VERIFY(!win.tools.cropBtn->isVisible());
    pick(win.tools.pageFit, "fitLandscape");
    QTRY_VERIFY(!win.tools.pageAnchor->isVisible());
    QVERIFY(!win.tools.cropBtn->isVisible());
    win.refreshActions();   // a later refresh keeps the rule
    QVERIFY(!win.tools.cropBtn->isVisible());
    pick(win.tools.pageFit, "crop");
    QTRY_VERIFY(win.tools.cropBtn->isVisible());
  }

  // The fit rides every layout the window writes; a layout sets what it names and keeps the rest.
  void theFitRidesTheLayout() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    pick(win.tools.pageFit, "crop");
    pick(win.tools.pageAnchor, "center");
    QJsonObject plain = buildLayoutJson(10, 10, {}, "none", "#000000", {}, 0, win.currentLayoutMeta());
    QCOMPARE(plain.value("pageFit").toString(), QStringLiteral("crop"));   // export 14 / 15, always supplied
    QCOMPARE(plain.value("pageAnchor").toString(), QStringLiteral("center"));

    pick(win.tools.pageFit, "placeLandscape");
    pick(win.tools.pageAnchor, "leftCenter");
    const QJsonObject placed = buildLayoutJson(10, 10, {}, "none", "#000000", {}, 0, win.currentLayoutMeta());
    QCOMPARE(placed.value("pageFit").toString(), QStringLiteral("placeLandscape"));
    QCOMPARE(placed.value("pageAnchor").toString(), QStringLiteral("leftCenter"));

    win.projectHost.flows.adoptServerLayoutMeta(QJsonObject{{"pageSize", "A4"}});
    QVERIFY2(win.settings.pageFit == "placeLandscape" && win.settings.pageAnchor == "leftCenter",
             "a layout naming neither (an older writer) leaves the fit as it is");
    win.projectHost.flows.adoptServerLayoutMeta(QJsonObject{{"pageFit", "crop"}, {"pageAnchor", "center"}});
    QCOMPARE(win.settings.pageFit, QStringLiteral("crop"));
    QCOMPARE(win.tools.pageFit->currentData().toString(), QStringLiteral("crop"));
    win.projectHost.flows.adoptServerLayoutMeta(QJsonObject{{"pageFit", "PLACELANDSCAPE"}});
    QVERIFY2(win.settings.pageFit == "placeLandscape" && win.settings.pageAnchor == "center",
             "a layout with no page size still sets the fit, in any case, and only what it names");
    win.projectHost.flows.adoptServerLayoutMeta(QJsonObject{{"pageAnchor", "leftcenter"}});
    QCOMPARE(win.tools.pageAnchor->currentData().toString(), QStringLiteral("leftCenter"));
    QTRY_VERIFY(win.tools.pageAnchor->isVisible());

    pick(win.tools.pageFit, "crop");
    pick(win.tools.pageAnchor, "center");
  }

  // `/fit` lists with the current starred, sets through the combos, and refuses an unknown word unchanged.
  void theConsoleFitRow() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    pick(win.tools.pageFit, "crop");
    QString err;
    const QStringList listed = win.parts.console.fit({}, &err);
    QVERIFY(err.isEmpty() && listed.size() == 3);
    QVERIFY(listed[1].startsWith("fits: *crop fitPortrait") && listed[2].contains("*center"));
    QCOMPARE(win.parts.console.fit({"placeLandscape", "topRight"}, &err), QStringList{"page fit set to placeLandscape at topRight"});
    QCOMPARE(win.tools.pageFit->currentData().toString(), QStringLiteral("placeLandscape"));
    QTRY_VERIFY(win.tools.pageAnchor->isVisible());
    QCOMPARE(win.parts.console.fit({"fitportrait"}, &err), QStringList{"page fit set to fitPortrait"});
    QCOMPARE(win.settings.pageAnchor, QStringLiteral("topRight"));   // an omitted anchor keeps the current
    QVERIFY(win.parts.console.fit({"sideways"}, &err).isEmpty() && !err.isEmpty());
    QVERIFY(win.parts.console.fit({"crop", "up"}, &err).isEmpty() && err.contains("anchor"));
    QCOMPARE(win.settings.pageFit, QStringLiteral("fitPortrait"));
    win.parts.console.fit({"crop", "center"}, &err);
  }

  // `.stc` `@fit <mode> [anchor]` and the assistant's pageFit op land on the same state; an omitted anchor keeps the current one.
  void theScriptFitDirective() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    pick(win.tools.pageFit, "crop");
    pick(win.tools.pageAnchor, "center");
    const auto run = [&win](const char* text) {
      bool ok = false, ran = false;
      win.parts.console.runScript(QString::fromLatin1(text), [&](const support::ConsoleOutput& out) {
        ran = true;
        ok = out.lines.isEmpty() || out.lines.first().kind != support::ConsoleKind::ERROR;
      });
      return QTest::qWaitFor([&ran] { return ran; }, 3000) && ok;
    };
    QVERIFY(run("@fit place-portrait bottom-left\n"));
    QCOMPARE(win.settings.pageFit, QStringLiteral("placePortrait"));
    QCOMPARE(win.settings.pageAnchor, QStringLiteral("bottomLeft"));
    QCOMPARE(win.tools.pageAnchor->currentData().toString(), QStringLiteral("bottomLeft"));
    QVERIFY(run("@fit fit-landscape\n"));
    QCOMPARE(win.settings.pageFit, QStringLiteral("fitLandscape"));
    QCOMPARE(win.settings.pageAnchor, QStringLiteral("bottomLeft"));
    QVERIFY2(!run("@fit sideways\n"), "an unknown fit is a script error");
    QCOMPARE(win.settings.pageFit, QStringLiteral("fitLandscape"));
    stencil::gui::ChatPlanTarget(win).setPageFit("placeLandscape", "");   // the assistant's pageFit op
    QVERIFY(win.settings.pageFit == "placeLandscape" && win.settings.pageAnchor == "bottomLeft");
    pick(win.tools.pageFit, "crop");
    pick(win.tools.pageAnchor, "center");
  }

  // The page combo is as wide as its longest label in every unit (user report: "a3 (11.69 × 16.54)" was cut at a
  // fixed 11 characters). 1px: the advance counts the last glyph's trailing bearing, which paints nothing.
  void thePageSizeComboFitsItsLongestLabel() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.show();
    QComboBox* page = win.units.pageSize;
    page->setStyleSheet(QStringLiteral("font-size: 20px;"));   // past the old 150px cap whatever this platform's font
    for (const char* unit : {"cm", "in", "mm"}) {
      pick(win.units.unitCombo, unit);
      QTest::qWait(20);
      int widest = 0;
      for (int i = 0; i < page->count(); ++i)
        widest = std::max(widest, page->fontMetrics().horizontalAdvance(page->itemText(i)));
      QStyleOptionComboBox o;
      o.initFrom(page);
      const QRect field = page->style()->subControlRect(QStyle::CC_ComboBox, &o, QStyle::SC_ComboBoxEditField, page);
      QVERIFY2(field.width() + 1 >= widest, qPrintable(QStringLiteral("%1: field %2 < label %3").arg(unit).arg(field.width()).arg(widest)));
    }
    pick(win.units.unitCombo, "cm");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.pageFit.gui.moc"
