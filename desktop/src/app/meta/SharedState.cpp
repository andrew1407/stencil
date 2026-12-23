#include "SharedState.hpp"
#include "lookFields.hpp"
#include "../../support/look/LookRooms.hpp"
#include "../../support/skinPrefs.hpp"

namespace stencil::gui {

  SharedState& SharedState::instance() {
    static SharedState state;
    return state;
  }

  void SharedState::load() {
    projects = fileStore::loadProjects();
    settings = fileStore::loadSettings();
  }

  void SharedState::saveProjects(QObject* source) {
    fileStore::saveProjects(projects);
    emit projectsChanged(source);
  }

  void SharedState::enter(QObject* window, const Settings& s) {
    if (!held.contains(window)) connect(window, &QObject::destroyed, this, [this, window] { held.remove(window); });
    held.insert(window, s);
    support::LookRooms::setSynced(s.syncVisuals);
  }

  void SharedState::saveSettings(const Settings& s, QObject* source, bool toDisk) {
    const Settings& was = held.contains(source) ? held[source] : settings;
    const bool isChosen = !isSameLook(s, was), isTurnedOn = s.syncVisuals && !settings.syncVisuals;
    if (!toDisk && !s.syncVisuals && !settings.syncVisuals) return;
    Settings next = toDisk ? s : settings;
    next.syncVisuals = s.syncVisuals;
    if (s.syncVisuals) copyLook(next, s);
    else if (!isChosen || !toDisk) copyLook(next, settings);
    if (isTurnedOn) support::LookRooms::uniteAll(source);
    support::LookRooms::setSynced(s.syncVisuals);
    const bool isApart = support::LookRooms::isSplit();
    if (isChosen && toDisk) support::LookRooms::choose(source);
    // The skin is stored as its word is typed; a window with another one choosing its look since makes that the last.
    if (toDisk && (isTurnedOn || (isChosen && isApart))) {
      const support::LookScope scope(source);
      const QString skin = QString::fromLatin1(support::skinName(support::skin()));
      if (skin != fileStore::loadSkin()) fileStore::saveSkin(skin);
    }
    if (source) held[source] = s;
    if (s.syncVisuals) for (Settings& each : held) copyLook(each, s);
    settings = next;
    if (toDisk) fileStore::saveSettings(settings);
    emit settingsChanged(getSettings(), source);
  }

  Settings SharedState::getSettings() const { return settings; }

}  // namespace stencil::gui
