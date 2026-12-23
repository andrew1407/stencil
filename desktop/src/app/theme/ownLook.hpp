#pragma once
// A settings pass about to move what its look holds for every window sharing it: the window first takes a look of its own
// (support/look/LookRooms.hpp), so the pass that follows is this window's alone. Nothing is taken while all are synced.
#include "fileStore.hpp"
#include "../../support/console/consolePace.hpp"
#include "../../support/look/LookRooms.hpp"
#include "../../support/motionPrefs.hpp"

namespace stencil::gui {

  inline bool movesLook(const Settings& s) {
    const support::WornSheet& worn = support::lookSlot<support::WornSheet>();
    return (!worn.sheet.isEmpty() && (worn.accent != s.accentColor || worn.themeMode != s.themeMode)) ||
           support::storedMotionMode() != support::motionModeFromKey(s.motionMode) ||
           support::storedDrawingStyle() != support::drawingStyleFromKey(s.drawingAnimations) ||
           support::motionSpeed() != support::clampMotionSpeed(s.motionSpeed) ||
           support::consoleSpeed() != support::clampConsoleSpeed(s.consoleSpeed) ||
           support::multiWindow() != s.multiWindow || support::hoverPreview() != s.hoverPreview;
  }

  // `isPrivate`: an incognito window (LookRooms::own). `isSaved`: the pass ends in SharedState::saveSettings.
  inline void ownMovedLook(const QObject* window, const Settings& s, bool isPrivate, bool isSaved) {
    if (s.syncVisuals && isSaved && !support::LookRooms::isSynced()) {   // on with a change riding it: every window's
      support::LookRooms::uniteAll(window);
      support::LookRooms::setSynced(true);
    }
    if (!s.syncVisuals) support::LookRooms::setSynced(false);   // off with a change riding it: that change is this window's
    if (movesLook(s)) support::LookRooms::own(window, isPrivate);
  }

}  // namespace stencil::gui
