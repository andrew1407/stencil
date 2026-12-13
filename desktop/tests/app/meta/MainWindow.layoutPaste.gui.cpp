// MainWindow GUI e2e — the layout clipboard and import (app/meta/DataExportController), each outcome said
// in its own words: nothing to copy, nothing loaded, a clipboard holding no layout or one too large, a paste that loads, one
// that combines with the lines already drawn, and one the user cancels at the replace or the size question.
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../support/recordingSink.hpp"
#include "lineUnion.hpp"

#include <QClipboard>
#include <QGuiApplication>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // Every notice the window raised, newest last: a repeat is a new entry, where a toast would coalesce.
  static stencil::test::RecordingSink* record(MainWindow& w) {
    auto owned = std::make_unique<stencil::test::RecordingSink>();
    stencil::test::RecordingSink* sink = owned.get();
    w.notify->setSystemSink(std::move(owned));
    w.notify->setChannel(stencil::gui::NotifyChannel::SYSTEM);
    return sink;
  }

  static QString layoutText(int width, int height, int lines) {
    stencil::core::Lines ls;
    for (int i = 0; i < lines; ++i) {
      stencil::core::Line l;
      l.points = {{2.0, 2.0 + i}, {10.0, 2.0 + i}};
      ls.push_back(l);
    }
    const QJsonObject o = stencil::gui::fileStore::buildLayoutJson(width, height, ls, "none", stencil::gui::DEFAULT_ACCENT_HEX);
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void eachClipboardOutcomeSaysWhatHappened() {
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    stencil::test::RecordingSink* said = record(win);
    const auto last = [said] { return said->shown.isEmpty() ? QString() : said->shown.last(); };
    auto* data = win.dataExport.get();
    QVERIFY(data);
    QClipboard* clip = QGuiApplication::clipboard();

    clip->setText(layoutText(10, 10, 1));
    data->pasteLayout();
    QCOMPARE(last(), QStringLiteral("Load an image first"));
    data->copyLayout();
    QCOMPARE(last(), QStringLiteral("No layout to copy"));

    win.openPathFromOS(guiTestImage());
    QTRY_VERIFY(win.canvas->hasImage());
    const int w = win.canvas->imageWidth(), h = win.canvas->imageHeight();
    for (const QString& junk : {QString(), QStringLiteral("not json"), QStringLiteral("{\"lines\":3}"), QStringLiteral("[]")}) {
      clip->setText(junk);
      const qsizetype before = said->shown.size();
      data->pasteLayout();
      QCOMPARE(said->shown.size(), before + 1);
      QCOMPARE(last(), QStringLiteral("Clipboard has no layout JSON"));
      QVERIFY(win.canvas->allLines().empty());
    }

    clip->setText(QString(qsizetype(stencil::model::layoutBytesMax()) + 1, QLatin1Char(' ')));   // past LIMITS.layoutBytesMax
    data->pasteLayout();
    QCOMPARE(last(), QStringLiteral("Layout is too large (over 64 MiB)"));
    QVERIFY(win.canvas->allLines().empty());

    clip->setText(layoutText(w + 7, h, 1));   // another picture's size: asked about, and declined
    dismissModal("Cancel");
    data->pasteLayout();
    QCOMPARE(last(), QStringLiteral("Import canceled"));
    QVERIFY(win.canvas->allLines().empty());

    clip->setText(layoutText(w, h, 2));
    data->pasteLayout();
    QCOMPARE(last(), QStringLiteral("Layout loaded"));
    QCOMPARE(int(win.canvas->allLines().size()), 2);

    clip->setText(layoutText(w, h, 3));
    dismissModal("Cancel");
    data->pasteLayout();
    QCOMPARE(last(), QStringLiteral("Import canceled"));
    QCOMPARE(int(win.canvas->allLines().size()), 2);

    dismissModal("Combine");
    data->pasteLayout();
    QCOMPARE(last(), QStringLiteral("Layout loaded (combined)"));
    QCOMPARE(int(win.canvas->allLines().size()), 5);

    data->copyLayout();
    QCOMPARE(last(), QStringLiteral("Layout JSON copied"));
    const QJsonObject copied = QJsonDocument::fromJson(clip->text().toUtf8()).object();
    QCOMPARE(copied.value("lines").toArray().size(), 5);
    beat();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.layoutPaste.gui.moc"
