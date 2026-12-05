#pragma once
// The meta dialog suites' common ground (the description and keywords editors): a pump, a button
// by its text, the header's glyph, and a key pressed and released.
#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include "../../support/pump.hpp"
#include "../../support/findButton.hpp"

namespace metatest {

  using ::btnByText;

  inline bool headerHasGlyph(QWidget* root) {
    for (QLabel* l : root->findChildren<QLabel*>())
      if (!l->pixmap().isNull()) return true;
    return false;
  }

  inline void pressKey(QWidget* w, Qt::Key key, Qt::KeyboardModifiers mods = Qt::NoModifier) {
    QKeyEvent down(QEvent::KeyPress, key, mods);
    QApplication::sendEvent(w, &down);
    QKeyEvent up(QEvent::KeyRelease, key, mods);
    QApplication::sendEvent(w, &up);
  }

}  // namespace metatest

using namespace metatest;
