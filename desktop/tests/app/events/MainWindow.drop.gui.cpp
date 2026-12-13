// MainWindow GUI e2e — a browser drag dropped on the window: the bitmap it carries opens, a link alone is refused,
// and a web URL it names is the page's choice, fetched at the strict tier (no loopback).
// The ranking itself (wrapped avatar, escaped src, moz-url, UTF-16 html, gallery) is dropSources.headless.
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "notificationsParts.hpp"

namespace {
  const QString LINK = QStringLiteral("https://github.com/account");
  const QSize BITMAP_SIZE{37, 23};

  // What Chrome hands over beside the urls: the picture it already rendered. An odd size, so
  // the canvas can only be carrying THIS one.
  QImage dragBitmap() {
    QImage img(BITMAP_SIZE, QImage::Format_RGB32);
    img.fill(Qt::red);
    return img;
  }

  bool isBitmapSource(const QString& s) {
    return s.startsWith(QStringLiteral("data:image/png;base64,"));
  }

  // Opening auto-crops to the page aspect, so the width shifts: the height and the fill are
  // what say the canvas is carrying the dragged bitmap and not something fetched.
  bool carriesTheDragBitmap(const CanvasWidget* canvas) {
    const QImage img = canvas ? canvas->getImage() : QImage();
    return img.height() == BITMAP_SIZE.height() && img.pixelColor(0, 0) == QColor(Qt::red);
  }

  // Qt routes a drag to the WINDOW, which picks the child under the point and forwards: a drop
  // sent straight to a widget is discarded, and only this path can be taken by the chat dock.
  void dragTo(MainWindow& win, const QMimeData& mime, const QPoint& at, QEvent::Type type) {
    QDragMoveEvent ev(QPointF(at), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier, type);
    QApplication::sendEvent(win.windowHandle(), &ev);
  }

  void dropOn(MainWindow& win, const QMimeData& mime, const QPoint& at) {
    dragTo(win, mime, at, QEvent::DragEnter);   // the enter is what makes the window a drag target
    QDropEvent ev(QPointF(at), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(win.windowHandle(), &ev);
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // A logged-in avatar is wrapped in an <a>, so nothing in the drag NAMES an image — but Chrome
  // handed over the picture itself, and that beats fetching the account page behind it.
  void aDraggedBitmapBeatsAUrlThatNamesNoImage() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));

    QMimeData mime;
    mime.setUrls({QUrl(LINK)});
    mime.setText(LINK);
    mime.setImageData(dragBitmap());
    dropOn(win, mime, QPoint(120, 300));
    QVERIFY2(win.mediaLoader, "the drop never reached the media loader");
    const QStringList ranked = win.mediaLoader->rankedSources();
    QVERIFY2(isBitmapSource(ranked.value(0)),
             qPrintable(QStringLiteral("head is %1").arg(ranked.value(0).left(64))));
    QVERIFY2(ranked.contains(LINK), "the link stays on as a fallback");
    CanvasWidget* canvas = win.findChild<CanvasWidget*>();
    QTRY_VERIFY2_WITH_TIMEOUT(carriesTheDragBitmap(canvas), "the dragged bitmap never opened", 5000);
    for (const QLabel* toast : win.findChildren<QLabel*>())
      QVERIFY2(!toast->text().contains(QStringLiteral("Not a readable")),
               qPrintable(toast->text()));
  }

  // Preview and a raw pixel paste carry a bitmap and nothing else; it takes the same one path.
  void aBitmapOnlyDragStillOpens() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));

    QMimeData mime;
    mime.setImageData(dragBitmap());
    dropOn(win, mime, QPoint(120, 300));
    QVERIFY2(win.mediaLoader, "a raw pixel drop must take the media loader path too");
    CanvasWidget* canvas = win.findChild<CanvasWidget*>();
    QTRY_VERIFY2_WITH_TIMEOUT(carriesTheDragBitmap(canvas), "a raw pixel drop must still open", 5000);
  }

  // Chrome publishes only the wrapper link for an image behind an <a>, so nothing that crossed
  // is a picture. The toast must blame the DRAG, not an image it never had.
  void aLinkOnlyDropSaysTheDragCarriedALink() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));

    QMimeData mime;
    mime.setUrls({QUrl(LINK)});
    mime.setText(LINK);
    dropOn(win, mime, QPoint(120, 300));
    QTest::qWait(50);

    QVERIFY2(!win.mediaLoader, "a link-only drop must open nothing");
    bool said = false;
    for (const QLabel* toast : win.findChildren<QLabel*>()) {
      if (!toast->text().contains(QStringLiteral("carried a link"))) {
        QVERIFY2(!toast->text().contains(QStringLiteral("Not a readable")),
                 qPrintable(toast->text()));
        continue;
      }
      said = true;
      // A refused drop reads as a failure, not a notice (browser: notify(..., 'fail')).
      for (const QWidget* w = toast; w; w = w->parentWidget()) {
        const QVariant lvl = w->property(stencil::gui::LEVEL_PROPERTY);
        if (!lvl.isValid()) continue;
        QCOMPARE(lvl.toInt(), static_cast<int>(stencil::gui::Notifications::Level::ERROR));
        break;
      }
    }
    QVERIFY2(said, "the toast must say the drag carried a link");
  }

  // A page can name the user's own localhost in a drag; the drop fetches it strict, as a link's source.
  void aDroppedWebUrlIsFetchedStrict() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));

    const QString local = QStringLiteral("http://127.0.0.1:9/pic.png");
    QMimeData mime;
    mime.setUrls({QUrl(local)});
    mime.setText(local);
    dropOn(win, mime, QPoint(120, 300));
    QVERIFY2(win.mediaLoader, "the drop never reached the media loader");
    QString failed;
    connect(win.mediaLoader, &stencil::gui::MediaLoader::failed, this, [&failed](const QString& m) { failed = m; });
    QTRY_VERIFY_WITH_TIMEOUT(!failed.isEmpty(), 5000);
    QVERIFY2(failed.contains(QStringLiteral("internal/blocked host")), qPrintable(failed));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.drop.gui.moc"
