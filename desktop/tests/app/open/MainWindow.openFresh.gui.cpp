// MainWindow GUI e2e — A picture opened into the editor starts a fresh one (browser newEditor + settle.js):
// a blank page before it leaves no blank mark on it, a server project before it is left behind, and a
// failed open leaves no destination for the next one; a local file past the shared decode cap is refused,
// and a blank past 8192 px a side is clamped.
#include "../../MainWindow.gui.hpp"

#include "RemoteSession.hpp"

#include <QThreadPool>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QImage photo() {
    QImage img(300, 200, QImage::Format_RGB32);
    img.fill(QColor("#336699"));
    return img;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // A recolour fills a blank with its colour and writes it back: on a photo marked blank it would
  // paint the photo over (and, path-backed, the user's own file).
  void aPictureOpenedAfterABlankIsNoBlank() {
    for (const bool previewed : {false, true}) {
      MainWindow win(nullptr, false);
      win.resize(1000, 760);
      win.show();
      QVERIFY(QTest::qWaitForWindowExposed(&win));
      win.parts.sourceOpener.createBlankImage(QColor("#00ff00"), 200, 150);
      QVERIFY(!win.projectHost.docSource.blankColor.isEmpty());
      if (previewed)
        win.parts.sourceOpener.openPreviewedImageHere(photo(), QString(), QString(), false, false, false, QString());
      else
        win.parts.sourceOpener.onLaunchImageLoaded(photo(), QString());   // a URL, link or OS open landing
      const char* how = previewed ? "Open here" : "a launch load";
      QVERIFY2(win.projectHost.docSource.blankColor.isEmpty(), how);
      const stencil::gui::Project* pr = win.projectHost.findProject(win.projectHost.activeProjectId.toStdString());
      QVERIFY2(pr, how);
      QVERIFY2(!pr->meta.blank, how);
    }
  }

  // "Open here" over a server project unbinds it, so no push writes the new picture into that project,
  // and the picture is filed as a local project of its own.
  void openHereLeavesTheServerProject() {
    MainWindow win(nullptr, false);
    QVERIFY(openLoaded(win)->hasImage());
    win.projectHost.activeProjectId.clear();
    win.remote.session->getLink().bind(QStringLiteral("http://127.0.0.1:1"), QStringLiteral("s1"),
                                       QStringLiteral("Shared"), QString(), 3);
    win.parts.sourceOpener.openPreviewedImageHere(photo(), QString(), QString(), false, false, false, QString());
    QVERIFY(win.remote.session->getLink().address.isEmpty());
    QVERIFY(win.remote.session->getLink().id.isEmpty());
    QVERIFY(!win.projectHost.activeProjectId.isEmpty());
  }

  // A file that fails to open drops the "Save to" answer it was given, or the next picture that lands
  // (an OS open, a Links load) is created there with no question.
  void aFailedOpenForgetsWhereItWasToGo() {
    MainWindow win(nullptr, false);
    QVERIFY(openLoaded(win)->hasImage());
    const QString junk = QDir(stencil::gui::fileStore::stateDir()).filePath(QStringLiteral("not-a-picture.png"));
    QFile f(junk);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("not a picture");
    f.close();
    win.projectHost.docSource.pendingServerTarget = QStringLiteral("http://127.0.0.1:1");
    win.parts.sourceOpener.openImageHere(junk, false);
    QTRY_VERIFY(win.projectHost.docSource.pendingServerTarget.isEmpty());
    QFile::remove(junk);
  }

  // LIMITS.imageMaxSide holds for a local file as for a URL (decodeCapped): a 1 px tall strip past it
  // is refused, whatever was opened before.
  void aLocalFilePastTheDecodeCapIsRefused() {
    MainWindow win(nullptr, false);
    QVERIFY(openLoaded(win)->hasImage());
    const QString strip = QDir(stencil::gui::fileStore::stateDir()).filePath(QStringLiteral("too-wide.png"));
    QImage img(16385, 1, QImage::Format_RGB32);
    img.fill(Qt::black);
    QVERIFY(img.save(strip, "PNG"));
    win.parts.sourceOpener.openImageHere(strip, false);
    QThreadPool::globalInstance()->waitForDone();   // the pool decode, then its answer's turn here
    QCoreApplication::processEvents();
    QVERIFY(win.canvas->getOriginalImage().width() != 16385);
    QFile::remove(strip);
  }

  // A blank asked past 8192 px a side (the console's `/blank <w> <h>`, the assistant's newBlank) is clamped
  // there, as the browser's createBlankImage and the Open dialog's boxes clamp it.
  void aBlankPastTheSideCapIsClamped() {
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.parts.sourceOpener.createBlankImage(Qt::white, 9000, 6364);
    QVERIFY(win.canvas->hasImage());
    const QSize made = win.canvas->getOriginalImage().size();
    QVERIFY2(made.width() <= 8192 && made.height() <= 8192,
             qPrintable(QString("%1x%2").arg(made.width()).arg(made.height())));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.openFresh.gui.moc"
