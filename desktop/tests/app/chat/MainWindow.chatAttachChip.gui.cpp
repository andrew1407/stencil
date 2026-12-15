// MainWindow GUI e2e — a queued picture's chip and its hover preview in every skin (browser composer.css
// .chat-attach-chip, narrow.css .chat-thumb-preview): a 22px cropped thumbnail, the name, the skin's × key, and a
// card 10px over the thumbnail at its left holding the picture and its name.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/llm/dock/ChatDock.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

#include <QPainter>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QImage picture() {
    QImage img(558, 130, QImage::Format_ARGB32);
    img.fill(QColor(59, 90, 154));
    QPainter p(&img);
    p.setPen(Qt::white);
    p.setFont(QFont(QStringLiteral("Arial"), 30));
    p.drawText(QPoint(20, 80), QStringLiteral("Crop 10% off every edge"));
    return img;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); stencil::gui::fileStore::saveSkin(QString(), nullptr); }
  void cleanup() {
    support::applyWebcoreLook(false), support::applyAquaLook(false), support::applyRetrowaveLook(false), support::applyViceLook(false);
    support::applyDestinyLook(false), support::applyCreedLook(false), support::applyPlayStencilLook(false), support::applyFeelStencilLook(false);
    support::setSkin(support::Skin::DEFAULT);
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  void theChipAndItsPreviewAreTheBrowsers_data() {
    QTest::addColumn<QString>("word");
    for (const char* w : {"", "playstencil", "feelstencil", "lookofdestiny", "bewisenovice", "stencilcreed", "retrowave", "webcore", "somefruitcompany"})
      QTest::newRow(*w ? w : "plain") << QString::fromLatin1(w);
  }
  void theChipAndItsPreviewAreTheBrowsers() {
    QFETCH(QString, word);
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 900);
    QVERIFY(shown(win));
    dress(win, word.toLatin1().constData());
    auto* chat = win.findChild<QAction*>("actChat");
    QVERIFY(chat);
    chat->setChecked(true);
    auto* dock = win.findChild<stencil::gui::ChatDock*>();
    QVERIFY(dock);
    QTRY_VERIFY(dock->isVisible());
    dock->addAttachmentImage(picture());
    QFrame* chip = nullptr;
    QTRY_VERIFY([&] {
      for (QFrame* f : dock->findChildren<QFrame*>("chatAttachChip")) if (f->isVisible()) chip = f;
      return chip != nullptr;
    }());
    auto* thumb = chip->findChild<QLabel*>("chatAttachThumb");
    QVERIFY(thumb);
    QCOMPARE(thumb->size(), QSize(22, 22));
    bool named = false;
    for (QLabel* l : chip->findChildren<QLabel*>()) named = named || l->text() == QLatin1String("image.png");
    QVERIFY(named);
    const QPoint at = chip->mapTo(&win, QPoint(-10, -10));
    keepForCompare(win.grab(QRect(at, chip->size() + QSize(20, 20))).toImage(), QStringLiteral("chip_%1.png").arg(word.isEmpty() ? "plain" : word));
    QEnterEvent in(QPointF(5, 5), QPointF(5, 5), thumb->mapToGlobal(QPointF(5, 5)));
    QCoreApplication::sendEvent(thumb, &in);
    QWidget* preview = nullptr;
    QTRY_VERIFY([&] {
      for (QWidget* w : QApplication::topLevelWidgets()) if (w->objectName() == QLatin1String("chatThumbPreview") && w->isVisible()) preview = w;
      return preview != nullptr;
    }());
    const QRect r(thumb->mapToGlobal(QPoint(0, 0)), thumb->size());
    QCOMPARE(preview->geometry().bottom() + 1 + 10, r.top());   // 10px over it
    QCOMPARE(preview->x(), std::max(r.left(), win.mapToGlobal(QPoint(8, 0)).x()));
    qWarning("CHIP %s chip %dx%d preview %dx%d", qPrintable(word), chip->width(), chip->height(), preview->width(), preview->height());
    keepForCompare(preview->grab().toImage(), QStringLiteral("preview_%1.png").arg(word.isEmpty() ? "plain" : word));
    // An Alt press re-measures the preview once, though the key passes the app's filters once per ancestor.
    QTest::keyPress(thumb, Qt::Key_Alt);
    int previews = 0;
    for (QWidget* w : QApplication::topLevelWidgets()) previews += w->objectName() == QLatin1String("chatThumbPreview");
    QCOMPARE(previews, 2);   // the one it replaced, until its deleteLater runs, and the new one
    QTest::keyRelease(thumb, Qt::Key_Alt);
    QEvent out(QEvent::Leave);
    QCoreApplication::sendEvent(thumb, &out);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chatAttachChip.gui.moc"
