#pragma once
// A session skin painted by one application-wide filter (retrowave/frames.hpp, vice/frames.hpp): on, its look and
// the filter go in; off, both leave and every window repaints bare.
#include "SkinLookStrategy.hpp"

#include <QApplication>
#include <QPointer>
#include <QWidget>

namespace stencil::support {

  // The filter of type `Frames` now installed, or null.
  template <typename Frames>
  QPointer<Frames>& skinFrames() {
    static QPointer<Frames> frames;
    return frames;
  }

  template <typename Frames>
  void applyFramedLook(const SkinLookStrategy* look, bool isOn) {
    QPointer<Frames>& frames = skinFrames<Frames>();
    if (isOn) {
      installSkinLook(look);
      if (!frames && qApp) {
        frames = new Frames(qApp);
        qApp->installEventFilter(frames);
      }
      return;
    }
    installSkinLook(nullptr);
    if (frames) {
      qApp->removeEventFilter(frames);
      delete frames.data();
    }
    if (qApp)
      for (QWidget* top : QApplication::topLevelWidgets()) top->update();
  }

}  // namespace stencil::support
