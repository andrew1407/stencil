// MainWindow GUI e2e — the script editor's text under every skin (browser css/components/scriptEditor.css): a layer
// inside its frame in the code's monospace, never a field of its own; a skin's field rim on it drew a second border
// inside the frame on focus, and its face set the code in the skin's lettering (user report).
#include "../../MainWindowMenu.gui.hpp"
#include "../../MainWindowSkin.gui.hpp"
#include <QPlainTextEdit>

namespace sp = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theFocusedCodeHasNoRimOfItsOwnAndStaysMonospace() {
    for (sp::Skin skin : {sp::Skin::FEELSTENCIL, sp::Skin::PLAYSTENCIL, sp::Skin::CREED, sp::Skin::DESTINY, sp::Skin::VICE, sp::Skin::RETROWAVE, sp::Skin::AQUA}) {
      MainWindow win(nullptr, false);
      win.resize(1300, 900);
      QVERIFY(shown(win));
      win.parts.theme.toggleSkin(skin);
      QString edge, face;
      QTimer::singleShot(0, [&] {
        QPlainTextEdit* edit = nullptr;
        for (int i = 0; i < 300 && !edit; ++i) {
          for (QWidget* w : QApplication::topLevelWidgets())
            if (auto* e = w->findChild<QPlainTextEdit*>(QStringLiteral("scriptText")); e && e->isVisible()) edit = e;
          if (!edit) QTest::qWait(10);
        }
        if (!edit) { edge = QStringLiteral("no editor"); return; }
        edit->setFocus();
        QTest::qWait(200);
        const QImage im = edit->grab().toImage();
        const QColor rim = im.pixelColor(im.width() / 2, 0), inside = im.pixelColor(im.width() / 2, 4);
        if (qAbs(rim.lightness() - inside.lightness()) > 24) edge = rim.name() + " over " + inside.name();
        if (!QFontInfo(edit->font()).fixedPitch()) face = QFontInfo(edit->font()).family();
        if (auto* d = qobject_cast<QDialog*>(edit->window())) d->reject(); else edit->window()->close();
      });
      win.acts.script->trigger();
      QTest::qWait(200);
      QVERIFY2(edge.isEmpty(), qPrintable(QStringLiteral("skin %1: a rim inside the frame, %2").arg(int(skin)).arg(edge)));
      QVERIFY2(face.isEmpty(), qPrintable(QStringLiteral("skin %1: the code set in %2").arg(int(skin)).arg(face)));
      win.parts.theme.toggleSkin(skin);
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.scriptSkins.gui.moc"
