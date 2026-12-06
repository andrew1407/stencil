// MainWindow GUI e2e — a GIF in the Open Image dialog is a video source (llm-chat.md §14.6): the Frame row and the
// scrub bar count its frames at 30 a second over its delays; it stands paused until played, and the open captures
// the frame they chose.
// Shared ground: openImageGui.hpp; the GIF is made in memory (tests/support/media/animatedGif.hpp).
#include "../../MainWindow.gui.hpp"

#include "openImageGui.hpp"
#include "scrubBar.hpp"
#include "../../support/media/animatedGif.hpp"

#include <QSlider>
#include <QToolButton>
#include <QSpinBox>
#include <QTemporaryDir>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aGifIsAVideoSourceAndOpensTheChosenFrame() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("clip.gif"));
    const QByteArray gif =
        stencil::testsupport::animatedGif(QSize(40, 30), {Qt::red, Qt::green, Qt::blue}, {10, 20, 30});
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write(gif) == gif.size());
    f.close();
    MainWindow win(nullptr, false);
    QVERIFY(showForOpenImage(win));
    int last = -1, sliderAt = -1;
    bool frameRowShown = false, scrubShown = false, startsPaused = false, played = false, moved = false, editPaused = false;
    QColor chosen;
    QTimer::singleShot(0, &win, [&] {
      auto* dlg = qobject_cast<OpenImageDialog*>(QApplication::activeModalWidget());
      if (!dlg) return;
      previewByUrl(dlg, path);
      auto* scrub = dlg->findChild<QSlider*>(QStringLiteral("oiFrameScrub"));
      QSpinBox* frame = nullptr;
      for (QSpinBox* s : dlg->findChildren<QSpinBox*>())
        if (s->isVisible() && s->maximum() > 0 && s->parentWidget() && s->parentWidget()->isVisible()) frame = s;
      if (!scrub || !frame) { dlg->reject(); return; }
      scrubShown = scrub->isVisible();
      frameRowShown = frame->isVisible();
      last = frame->maximum();
      auto* play = static_cast<stencil::gui::PlayButton*>(dlg->findChild<QToolButton*>(QStringLiteral("clipPlay")));
      settle([] { return false; }, 400);
      startsPaused = play && play->isVisible() && !play->isPlaying() && play->toolTip() == QLatin1String("Play") &&
                     frame->value() == 0 && dlg->previewedImage().pixelColor(20, 15) == QColor(Qt::red);
      if (!play) { dlg->reject(); return; }
      play->click();
      played = play->isPlaying() && play->toolTip() == QLatin1String("Pause");
      settle([&] { return dlg->previewedImage().pixelColor(20, 15) != QColor(Qt::red); }, 2000);
      moved = dlg->previewedImage().pixelColor(20, 15) != QColor(Qt::red);
      frame->setValue(12);   // 400 ms in: the third GIF frame
      sliderAt = scrub->value();
      editPaused = !play->isPlaying() && play->toolTip() == QLatin1String("Play");
      settle([&] { return dlg->previewedImage().pixelColor(20, 15) == QColor(Qt::blue); }, 2000);
      chosen = dlg->previewedImage().pixelColor(20, 15);
      if (const QString shots = qEnvironmentVariable("STENCIL_PICTURE_SHOTS"); !shots.isEmpty())
        dlg->grab().save(shots + QStringLiteral("/openimage-gif.png"));
      for (QPushButton* b : dlg->findChildren<QPushButton*>())
        if (b->text() == QLatin1String("Open here")) { b->click(); return; }
      dlg->reject();
    });
    win.parts.sourceOpener.openImage();
    QVERIFY2(frameRowShown && scrubShown, "a GIF shows the Frame row and the scrub bar");
    QCOMPARE(last, 17);
    QVERIFY2(startsPaused, "the GIF stands paused on its first frame, the button offering Play");
    QVERIFY2(played && moved, "Play runs it");
    QVERIFY2(editPaused, "a typed frame pauses it");
    QCOMPARE(sliderAt, 12);
    QCOMPARE(chosen, QColor(Qt::blue));
    QTRY_VERIFY(win.canvas->hasImage());
    QCOMPARE(win.canvas->getOriginalImage().pixelColor(20, 15), QColor(Qt::blue));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.openImageGif.gui.moc"
