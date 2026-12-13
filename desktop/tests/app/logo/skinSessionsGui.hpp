#pragma once
// Ground for MainWindow.skinSessions.gui: the skin headers, the shape of one session-word row (its looks before and
// after, what the hold and loadSkin record) and the row list. The rows themselves reach MainWindow's private parts, so
// they are built in the suite's class, MainWindow's friend.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "iconSet.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/retrowave/config.hpp"
#include "../../../src/support/retrowave/frames.hpp"
#include "../../../src/support/retrowave/sheet.hpp"
#include "../../../src/support/vice/map.hpp"
#include "../../../src/support/vice/frames.hpp"
#include "../../../src/support/vice/icons.hpp"
#include "../../../src/support/vice/sheet.hpp"
#include "../../../src/support/destiny/config.hpp"
#include "../../../src/support/destiny/frames.hpp"
#include "../../../src/support/destiny/icons.hpp"
#include "../../../src/support/destiny/sheet.hpp"
#include "../../../src/support/creed/config.hpp"
#include "../../../src/support/creed/frames.hpp"
#include "../../../src/support/creed/sheet.hpp"
#include "../../../src/support/playstencil/config.hpp"
#include "../../../src/support/playstencil/frames.hpp"
#include "../../../src/support/playstencil/sheet.hpp"
#include "../../../src/support/feelstencil/config.hpp"
#include "../../../src/support/feelstencil/frames.hpp"
#include "../../../src/support/feelstencil/lift.hpp"
#include "../../../src/support/feelstencil/sheet.hpp"

#include <QToolBar>
#include <QToolButton>

namespace skinsessions {
  namespace support = stencil::support;
  using namespace stencil::guitest;

  struct Look { QString theme, motion, drawing, accent; };
  // One word as the cases drive it. `before` is the user's look the word replaces; `after` the look it stores;
  // heldOff is the show the hold plays one setting short ("" = any but heldOn); sceneKey/sceneVersion what loadSkin
  // records ("" / 0 = not pinned for this word); `dressed` the word's own checks while it is on.
  struct Session {
    QString name, word, heldOff, heldOn, sceneKey;
    Look before, after;
    QSize picture;
    int lines, sceneVersion;
    std::function<bool()> on, frames;
    std::function<QString(bool, const QString&)> sheet;
    std::function<void(MainWindow&)> toggle, dressed;
  };
  inline void rows(bool grounded = false) {
    QTest::addColumn<QString>("skin");
    for (const char* s : {"retrowave", "vice", "destiny", "creed", "playstencil", "feelstencil"})
      if (!grounded || (qstrcmp(s, "retrowave") && qstrcmp(s, "vice"))) QTest::newRow(s) << QString::fromLatin1(s);
  }
  // Retrowave's tube burns in violet neon over the night; vice's legend tiles stand in their deep blue.
  inline int litSamples(const QImage& shot, bool neon) {
    int n = 0;
    for (int y = 0; y < shot.height(); y += 3)
      for (int x = 0; x < shot.width(); x += 3) {
        const QColor c = shot.pixelColor(x, y);
        n += neon ? (c.red() > 120 && c.blue() > 200 && c.green() < 120) : c == QColor("#1c5583");
      }
    return n;
  }

}  // namespace skinsessions
