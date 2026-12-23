#pragma once
#include "fileStore.hpp"
#include <QHash>
#include <QObject>
#include <vector>

namespace stencil::gui {

  // The one project registry and Settings every window of the process reads: loaded once, written
  // only from here, so a window never serialises a sibling's stale copy. Browser twin: the storage
  // every tab shares (js/core/storage/storage.js); a sibling window re-applies on `changed`.
  class SharedState : public QObject {
    Q_OBJECT
   public:
    static SharedState& instance();

    // Reads both files; the first window of a process calls it, a sibling never does.
    void load();
    std::vector<Project>& getProjects() { return projects; }
    Settings getSettings() const;

    // The registry as it is now; `source` is the window that changed it, which skips its own echo.
    void saveProjects(QObject* source);
    // With syncVisuals off the look fields (lookFields.hpp) stay `source`'s: the file keeps the look last chosen, and
    // each window reading `settingsChanged` its own. `toDisk` false is an incognito window: only a synced look, or the
    // switch itself, reaches the others, and nothing is written.
    void saveSettings(const Settings& s, QObject* source, bool toDisk = true);
    // A window opened holding `s`: what its next save is told apart from.
    void enter(QObject* window, const Settings& s);

   signals:
    void projectsChanged(QObject* source);
    void settingsChanged(const Settings& s, QObject* source);

   private:
    std::vector<Project> projects;
    Settings settings;
    QHash<const QObject*, Settings> held;   // what each window last saved or was given
  };

}  // namespace stencil::gui
