// MainWindow GUI e2e — a CTA's glyph wears its own label's ink under every skin and accent: a light accent turns the
// label near-black while the glyph stayed white, and webcore's and aqua's raised faces set dark labels beside white
// glyphs (user report). A neon skin lights its glyphs apart from the label on purpose, so it is left out.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "../../../src/support/icon/iconSet.hpp"
#include "../../../src/support/icon/motionIcons.hpp"

#include <QComboBox>
#include <QPushButton>

namespace sp = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  // The ink the glyph was asked for: a skin with its own art (webcore's pixel glyphs) colours it from there. A skin that
  // re-inks it as it paints (feelstencil's tile engine) has no request: the mean of the pixels its line-art covers.
  static QColor glyphInk(const QPushButton* b) {
    stencil::gui::IconRequest req;
    if (stencil::gui::iconRequestForKey(b->icon().cacheKey(), &req)) return req.color;
    const QImage im = b->icon().pixmap(QSize(15, 15), 1.0).toImage();
    long r = 0, g = 0, bl = 0, n = 0;
    for (int y = 0; y < im.height(); ++y)
      for (int x = 0; x < im.width(); ++x) {
        const QColor c = im.pixelColor(x, y);
        if (c.alpha() > 200) { r += c.red(); g += c.green(); bl += c.blue(); ++n; }
      }
    return n ? QColor(int(r / n), int(g / n), int(bl / n)) : QColor();
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // A sheet gives a selector another text colour while its window is inactive, as every window is until it is activated.
  void aSelectorsGlyphInkIsTheActiveWindowsBeforeItIsActive() {
    QComboBox box;
    QPalette p;
    p.setColor(QPalette::Active, QPalette::Text, Qt::green);
    p.setColor(QPalette::Inactive, QPalette::Text, Qt::red);
    p.setColor(QPalette::Disabled, QPalette::Text, Qt::blue);
    box.setPalette(p);
    box.show();
    QWidget front;
    front.show();
    front.activateWindow();
    QTRY_COMPARE(box.palette().currentColorGroup(), QPalette::Inactive);
    QCOMPARE(sp::glyphInk(&box), QColor(Qt::green));
    box.setEnabled(false);
    QCOMPARE(sp::glyphInk(&box), QColor(Qt::blue));
  }

  void resetAllGlyphWearsItsLabelInk() {
    for (sp::Skin skin : {sp::Skin::DEFAULT, sp::Skin::WEBCORE, sp::Skin::AQUA, sp::Skin::DESTINY, sp::Skin::CREED,
                          sp::Skin::PLAYSTENCIL, sp::Skin::FEELSTENCIL}) {
      for (const QString& accent : {QStringLiteral("violet"), QStringLiteral("yellow")}) {
        MainWindow win(nullptr, false);
        QVERIFY(shown(win));
        if (skin != sp::Skin::DEFAULT) win.parts.theme.toggleSkin(skin);
        auto s = win.settings;
        s.accentColor = accent;
        win.applySettings(s, /*persist=*/false);
        QString why;
        bool looked = false;
        QTimer poll;   // the dialog runs its own loop: look as soon as it stands
        poll.setInterval(20);
        QObject::connect(&poll, &QTimer::timeout, &win, [&] {
          for (QWidget* top : QApplication::topLevelWidgets()) {
            if (!top->isVisible() || !top->inherits("stencil::gui::SettingsDialog")) continue;
            poll.stop();
            for (QPushButton* b : top->findChildren<QPushButton*>()) {
              if (b->text() != QLatin1String("Reset All") || sp::skinTraits().hasNeonGlyphs) continue;
              looked = true;
              const QColor label = b->palette().color(QPalette::Active, QPalette::ButtonText), ink = glyphInk(b);
              const int d = qAbs(label.red() - ink.red()) + qAbs(label.green() - ink.green()) + qAbs(label.blue() - ink.blue());
              if (!ink.isValid() || d > 40) why = QStringLiteral("glyph %1 beside label %2").arg(ink.name(), label.name());
            }
            static_cast<QDialog*>(top)->reject();
          }
        });
        poll.start();
        win.acts.settings->trigger();
        QVERIFY2(looked, qPrintable(QStringLiteral("skin %1: no Reset All").arg(int(skin))));
        QVERIFY2(why.isEmpty(), qPrintable(QStringLiteral("skin %1, accent %2: %3").arg(int(skin)).arg(accent, why)));
        if (skin != sp::Skin::DEFAULT) win.parts.theme.toggleSkin(skin);
      }
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.ctaGlyphInk.gui.moc"
