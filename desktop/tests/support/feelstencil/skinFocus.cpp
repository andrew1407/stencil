// The two skins' outlines, menu rows and open-image tabs (support/focusRing/, cssShadow/label, control/UnderlineTabBar):
// playstencil's 1px ink outline on a field's any focus and a key's keyboard focus only, given back with the skin; the
// hovered menu row alone shadowed; a lit tab's words on --ps-shine; feelstencil's thin tabs and their 500 restored.
#include "../../../src/support/control/UnderlineTabBar.hpp"
#include "../../../src/support/cssShadow/label.hpp"
#include "../../../src/support/focusRing/rings.hpp"
#include "../../../src/support/playstencil/frames.hpp"
#include "../../../src/support/playstencil/inks.hpp"
#include "../../../src/support/playstencil/words.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <QFocusEvent>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <cstdio>

#include "../../support/check.hpp"

using namespace stencil::support;

namespace {
  // Faint pixels round the words: a blurred shine's halo on the black ground.
  int haloIn(const QImage& img, const QRect& r) {
    int n = 0;
    for (int y = r.top(); y <= r.bottom(); ++y)
      for (int x = r.left(); x <= r.right(); ++x) n += img.pixelColor(x, y).lightness() > 8 && img.pixelColor(x, y).lightness() < 90;
    return n;
  }
  // A FocusIn the widget really took: a key focus only counts on a widget that holds it (rings.cpp).
  void send(QWidget* w, QEvent::Type type, Qt::FocusReason why) {
    if (type == QEvent::FocusIn) {
      QApplication::setActiveWindow(w->window());
      w->setFocus(why);
    }
    QFocusEvent e(type, why);
    QCoreApplication::sendEvent(w, &e);
  }
}  // namespace

void checkSkinFocusAndTabs() {
  std::printf("playstencil's outline:\n");
  {
    setSkin(Skin::PLAYSTENCIL);
    applyPlayStencilLook(true);
    QWidget window;
    window.resize(300, 160);
    window.setStyleSheet(QStringLiteral("QWidget { background: #202a40; }"));
    auto* edit = new QLineEdit(&window);
    edit->setGeometry(40, 30, 160, 26);
    auto* key = new QPushButton(QStringLiteral("Open"), &window);
    key->setGeometry(40, 100, 100, 30);
    window.show();
    QApplication::processEvents();
    FocusRings* rings = playStencilFrames()->focusRings();
    send(edit, QEvent::FocusIn, Qt::MouseFocusReason);
    QApplication::processEvents();
    const QColor ring = window.grab().toImage().pixelColor(37, 43);
    std::printf("       ring %s\n", qPrintable(ring.name()));
    const int ground = QColor(0x20, 0x2a, 0x40).lightness();
    check(rings->ringOf(&window) == edit && ring.lightness() > ground + 12 && ring.lightness() < 180,
          "a click in a field: no outline, the field in --ps-glow's soft light");
    send(key, QEvent::FocusIn, Qt::MouseFocusReason);
    check(!rings->ringOf(&window), "a click on a key: none");
    send(key, QEvent::FocusIn, Qt::TabFocusReason);
    check(rings->ringOf(&window) == key && rings->layerCount() == 1, "Tab to the key: outlined, one layer a window");
    send(key, QEvent::FocusOut, Qt::ActiveWindowFocusReason);
    check(rings->ringOf(&window) == key, "the window losing focus keeps it");
    auto* round = new QPushButton(&window);
    round->setObjectName("pointDelBtn");
    round->setGeometry(220, 60, 24, 24);
    round->show();
    send(round, QEvent::FocusIn, Qt::TabFocusReason);
    QApplication::processEvents();
    const QImage shot = window.grab().toImage();
    const QColor top = shot.pixelColor(232, 57), diagonal = shot.pixelColor(221, 61), corner = shot.pixelColor(218, 58);
    std::printf("       round: top %s, on the circle %s, square corner %s\n", qPrintable(top.name()), qPrintable(diagonal.name()),
                qPrintable(corner.name()));
    check(rings->ringOf(&window) == round && top.lightness() > 150 && diagonal.lightness() > 100 && corner.lightness() < 60,
          "a round key (border-radius 50%): a circle 2px off it, its square corners clear");
    applyPlayStencilLook(false);
    setSkin(Skin::DEFAULT);
    check(!playStencilFrames() && !window.findChild<QWidget*>(QStringLiteral("focusRingLayer")), "off, the layer is gone");
  }

  std::printf("the hovered menu row:\n");
  {
    QMenu menu;
    QAction* open = menu.addAction(QStringLiteral("Open"));
    menu.addSeparator();
    QAction* dead = menu.addAction(QStringLiteral("Dead"));
    dead->setEnabled(false);
    menu.ensurePolished();
    check(hotMenuRow(&menu).isEmpty(), "no row hovered: nothing shadowed");
    menu.setActiveAction(open);
    check(hotMenuRow(&menu) == menu.actionGeometry(open), "the hovered row's rect is the one its words take the copies in");
    menu.setActiveAction(dead);
    check(hotMenuRow(&menu).isEmpty(), "…never a dead row's");
  }

  std::printf("the open-image tabs:\n");
  {
    setSkin(Skin::PLAYSTENCIL);
    applyPlayStencilLook(true);
    const auto inks = skinLook().tabInks();
    check(inks && inks->litWords.size() == 2 && inks->litWords.last().blur == 6, "playstencil's lit tab on --ps-shine");
    QWidget host;
    host.setStyleSheet(QStringLiteral("QWidget { background: black; }"));
    host.resize(320, 60);
    auto* bar = new stencil::gui::UnderlineTabBar(&host);
    bar->addTab(QStringLiteral("Chosen"));
    bar->addTab(QStringLiteral("Resting"));
    bar->setGeometry(0, 0, 320, 50);
    host.show();
    QApplication::processEvents();
    const QImage shot = host.grab().toImage();
    const int lit = haloIn(shot, bar->tabRect(0)), rest = haloIn(shot, bar->tabRect(1));
    std::printf("       halo %d chosen, %d resting\n", lit, rest);
    check(lit > rest * 2 + 20, "the chosen tab's words glow, the resting one's do not");
    QImage words(120, 30, QImage::Format_ARGB32_Premultiplied);
    words.fill(Qt::transparent);
    {
      QPainter p(&words);
      drawTextShadow(p, QRectF(10, 0, 100, 30), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Shine"), playStencilShine());
    }
    check(qAlpha(words.pixel(5, 15)) > 0 && qAlpha(words.pixel(5, 15)) < 120, "a label's shine blurs past its words");
    applyPlayStencilLook(false);
    setSkin(Skin::FEELSTENCIL);
    applyFeelStencilLook(true);
    const int thin = bar->tabFont().weight();
    applyFeelStencilLook(false);
    setSkin(Skin::DEFAULT);
    check(thin == 300 && bar->tabFont().weight() == QFont::Medium, "feelstencil's pivots at 300, back to 500 with the skin");
  }
}
