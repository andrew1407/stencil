// MainWindow GUI e2e — a reply's clips (llm-chat.md §14.6) and the menu's downloads (§14.2): a GIF stands paused until
// played, play/pause, the scrub bar and the Frame field in step; its buttons and rows act on the frame on show,
// Download writes through the save-file seam, and a clip that will not play is dropped and counted.
#include "replyPicturesGui.hpp"

#include "replyClip.hpp"
#include "replyPictureView.hpp"
#include "scrubBar.hpp"
#include "../../io/quickTimeClip.hpp"
#include "../../support/media/animatedGif.hpp"

#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTemporaryDir>

namespace {
  QFrame* lastAssistant(QWidget* dock) {
    QFrame* card = nullptr;
    for (QFrame* f : dock->findChildren<QFrame*>("chatCardAssistant")) card = f;
    return card;
  }

  // Three frames of 100, 200 and 300 ms: 600 ms, frames 0–17 at 30 a second.
  QByteArray threeFrames() {
    return stencil::testsupport::animatedGif(QSize(40, 30), {Qt::red, Qt::green, Qt::blue}, {10, 20, 30});
  }

  struct Asked {
    QString title, suggested;
  };

  QByteArray fileBytes(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // MainWindow befriends the suite's class, so the window is reached from its members.
  // A reply carrying `images`, with every download answered by `dir`/<suggested> and recorded in `asked`.
  static QFrame* replyWith(MainWindow& win, MockChatTransport& mock, const QStringList& images, const QString& dir,
                           QList<Asked>* asked) {
    useOllama(win.settings, win.parts.chatAppliers.llmClient, mock);
    mock.response = picturedReply("{\"version\":1,\"reply\":\"a clip\",\"actions\":[]}", images);
    win.chatSession->pictureActions.savePath = [dir, asked](const QString& title, const QString& suggested,
                                                            const QString&) {
      if (asked) *asked << Asked{title, suggested};
      return QDir(dir).filePath(suggested);
    };
    auto* dock = openChatDock(win);
    if (!dock) return nullptr;
    win.chatSession->onChatSend("make a clip");
    settle([dock] { return !dock->isBusy(); }, 5000);
    return lastAssistant(dock);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void chatClipFrameControlsStayInStep() {
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 760));
    MockChatTransport mock;
    QFrame* card = replyWith(win, mock, {QString::fromLatin1(threeFrames().toBase64())}, QString(), nullptr);
    QVERIFY(card);
    auto* clip = card->findChild<stencil::gui::ReplyClip*>();
    auto* scrub = card->findChild<QSlider*>("oiFrameScrub");
    auto* frame = card->findChild<QSpinBox*>("chatClipFrame");
    auto* view = static_cast<stencil::gui::ReplyPictureView*>(card->findChild<QWidget*>("chatReplyPicture"));
    auto* play = static_cast<stencil::gui::PlayButton*>(card->findChild<QToolButton*>("clipPlay"));
    QVERIFY(clip && scrub && frame && view && play);
    QCOMPARE(frame->maximum(), 17);
    QCOMPARE(scrub->maximum(), 17);
    settle([] { return false; }, 400);
    const QRect playAt(play->mapTo(card, QPoint()), play->size()), scrubAt(scrub->mapTo(card, QPoint()), scrub->size());
    QVERIFY2(playAt.right() < scrubAt.left() && playAt.top() < scrubAt.bottom() && scrubAt.top() < playAt.bottom(),
             "play/pause stands left of the scrub bar, on its line");
    QVERIFY2(!clip->isPlaying() && view->getImage().pixelColor(20, 15) == QColor(Qt::red) && frame->value() == 0,
             "a clip stands paused on its first frame");
    QCOMPARE(play->toolTip(), QStringLiteral("Play"));
    QCOMPARE(play->accessibleName(), QStringLiteral("Play"));
    play->click();
    QVERIFY(clip->isPlaying());
    QCOMPARE(play->toolTip(), QStringLiteral("Pause"));
    QTRY_VERIFY2(view->getImage().pixelColor(20, 15) != QColor(Qt::red), "played, the GIF steps on through its frames");
    QTRY_VERIFY2(frame->value() > 0 && scrub->value() == frame->value(), "the controls follow it");
    play->click();
    QVERIFY2(!clip->isPlaying() && play->toolTip() == QStringLiteral("Play"), "the button again pauses it");
    const QColor held = view->getImage().pixelColor(20, 15);
    settle([] { return false; }, 400);
    QCOMPARE(view->getImage().pixelColor(20, 15), held);
    play->click();
    QVERIFY(clip->isPlaying());
    frame->setValue(4);   // 133 ms: the second GIF frame
    QCOMPARE(scrub->value(), 4);
    QVERIFY2(!clip->isPlaying() && play->toolTip() == QStringLiteral("Play"), "moving the Frame field pauses the clip");
    QCOMPARE(view->getImage().pixelColor(20, 15), QColor(Qt::green));
    play->click();
    scrub->setValue(12);   // 400 ms: the third
    QVERIFY2(!clip->isPlaying(), "a scrub pauses it too");
    QCOMPARE(frame->value(), 12);
    QCOMPARE(view->getImage().pixelColor(20, 15), QColor(Qt::blue));
    settle([] { return false; }, 500);
    QVERIFY2(frame->value() == 12 && view->getImage().pixelColor(20, 15) == QColor(Qt::blue), "paused, it stays put");
    // A theme swap re-inks the glyph, as the menu's rows are re-inked at each open.
    const QColor ink = glyphInk(play->icon());
    win.parts.theme.toggleTheme();
    settleLayout(card, 150);
    QVERIFY2(glyphInk(play->icon()) != ink, qPrintable("the play glyph kept the old theme's ink " + ink.name()));
    beat();
  }

  void chatClipActsOnTheCurrentFrame() {
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 760));
    MockChatTransport mock;
    QFrame* card = replyWith(win, mock, {QString::fromLatin1(threeFrames().toBase64())}, QString(), nullptr);
    QVERIFY(card);
    card->findChild<QSpinBox*>("chatClipFrame")->setValue(4);
    card->findChild<QPushButton*>("chatPictureOpen")->click();
    QTRY_VERIFY(win.canvas->hasImage());
    QCOMPARE(win.canvas->getOriginalImage().size(), QSize(40, 30));
    QCOMPARE(win.canvas->getOriginalImage().pixelColor(20, 15), QColor(Qt::green));
    beat();
  }

  void chatClipMenuDownloadsTheClipAndItsFrame() {
    QTemporaryDir dir;
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 760));
    MockChatTransport mock;
    QList<Asked> asked;
    const QByteArray gif = threeFrames();
    QFrame* card = replyWith(win, mock, {QString::fromLatin1(gif.toBase64())}, dir.path(), &asked);
    QVERIFY(card);
    QWidget* view = card->findChild<QWidget*>("chatReplyPicture");
    const QStringList rows = menuRows(card, view);
    QVERIFY2(rows.mid(0, 5) == (QStringList{"Download video", "Download current frame", "Save image as project",
                                            "Save image as project and open", "Copy message"}),
             qPrintable(rows.join(" | ")));
    card->findChild<QSpinBox*>("chatClipFrame")->setValue(12);
    QVERIFY(pickCardRow(card, view, "Download video"));
    QTRY_COMPARE(asked.size(), 1);
    QCOMPARE(asked[0].suggested, QStringLiteral("Generated image.gif"));
    QCOMPARE(fileBytes(dir.filePath("Generated image.gif")), gif);
    QVERIFY(pickCardRow(card, view, "Download current frame"));
    QTRY_COMPARE(asked.size(), 2);
    QCOMPARE(asked[1].suggested, QStringLiteral("Generated image.png"));
    const QImage frame = QImage::fromData(fileBytes(dir.filePath("Generated image.png")), "PNG");
    QCOMPARE(frame.size(), QSize(40, 30));
    QCOMPARE(frame.pixelColor(20, 15), QColor(Qt::blue));
    beat();
  }

  void chatPictureMenuDownloadsThePictureAsItCame() {
    QTemporaryDir dir;
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 760));
    MockChatTransport mock;
    QList<Asked> asked;
    const QString png = pngBase64(30, 20, Qt::magenta);
    QFrame* card = replyWith(win, mock, {png}, dir.path(), &asked);
    QVERIFY(card);
    QWidget* view = card->findChild<QWidget*>("chatReplyPicture");
    const QStringList rows = menuRows(card, view);
    QVERIFY2(rows.mid(0, 3) == (QStringList{"Download picture", "Save image as project", "Save image as project and open"}),
             qPrintable(rows.join(" | ")));
    QVERIFY(pickCardRow(card, view, "Download picture"));
    QTRY_COMPARE(asked.size(), 1);
    QCOMPARE(asked[0].title, QStringLiteral("Download picture"));
    QCOMPARE(fileBytes(dir.filePath("Generated image.png")), QByteArray::fromBase64(png.toLatin1()));
    beat();
  }

  // A real clip (Photo-JPEG frames under an isom ftyp, 1 s at 10 fps) loads and is bounded to 30 frames, not dropped.
  // Offscreen never even loads one (AVFoundation stays in LoadingMedia), so there the case says so and skips.
  void chatVideoClipLoadsItsTimeline() {
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 760));
    MockChatTransport mock;
    QByteArray mp4 = stencil::test::quickTimeClip(QSize(64, 48), 10);
    mp4.replace(8, 4, "isom");
    QFrame* card = replyWith(win, mock, {QString::fromLatin1(mp4.toBase64())}, QString(), nullptr);
    QVERIFY(card);
    auto* clip = card->findChild<stencil::gui::ReplyClip*>();
    auto* frame = card->findChild<QSpinBox*>("chatClipFrame");
    QVERIFY(clip && frame);
    settle([&] { return frame->maximum() > 0 || clip->isDropped(); }, 9000);
    if (clip->isDropped()) QSKIP("no clip loads on this platform (offscreen)");
    QCOMPARE(frame->maximum(), 29);
    QCOMPARE(card->findChild<QSlider*>("oiFrameScrub")->maximum(), 29);
    beat();
  }

  // An MP4 by its signature whose body no player reads: dropped at decode, its parts hidden, the line counting it.
  // Cocoa answers InvalidMedia at once; offscreen loads no clip at all, so there the load bound drops it.
  void chatClipThatWillNotPlayIsDroppedAndCounted() {
    MainWindow win(nullptr, false);
    QVERIFY(showSized(win, 1100, 760));
    MockChatTransport mock;
    QByteArray junk = QByteArray::fromHex("0000001866747970697336d000000000");
    junk.replace(8, 4, "isom");
    junk += QByteArray(2048, '\x5a');
    QFrame* card = replyWith(win, mock, {QString::fromLatin1(junk.toBase64())}, QString(), nullptr);
    QVERIFY(card);
    QWidget* view = card->findChild<QWidget*>("chatReplyPicture");
    auto* clip = card->findChild<stencil::gui::ReplyClip*>();
    QVERIFY(view && clip);
    QTRY_VERIFY_WITH_TIMEOUT(clip->isDropped(), 15000);
    QVERIFY(view->isHidden());
    QVERIFY(!card->findChild<QSlider*>("oiFrameScrub")->isVisible());
    QVERIFY(card->findChild<QPushButton*>("chatPictureOpen")->isHidden());
    const QString shown = displayedCards(card->parentWidget()).join('\n');
    QVERIFY2(shown.contains("a clip\n⚠ 1 picture from the model was dropped (unsupported or too large)"),
             qPrintable(shown));
    beat();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chatReplyClips.gui.moc"
