#pragma once
#include "cropGeometry.hpp"  // CropRect
#include "models.hpp"
#include "turnGeometry.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

// Snapshot undo/redo. Port of browser/js/core/historyStack.js, down to the "step 0 -> the
// floor, step -1" undo and the redo-branch truncation on push.
namespace stencil::core {

  // One undo step of the editor: the lines and the view they sit on. A step without a view
  // leaves the view as it is; an empty `filter` leaves the filter a live setting.
  struct EditorMemento {
    Lines lines;
    bool hasView = false;
    CropRect crop;  // width 0: no crop yet
    int quarters = 0;
    bool mirrored = false;  // the original is mirrored left-right before the turn
    Turn turn;              // the image turn over the cropped picture
    std::string filter;
    std::string filterColor;
    std::string pageFit;  // the fit the crop was framed for; "" = leave the crop as it is
  };

  template <typename Snapshot>
  class SnapshotHistory {
   public:
    // Depth cap; canon is LIMITS.historyMax in common/config/constants.json, drift-
    // tested in browser/tests/core/history.test.js. cli/pystencil match; bot's 25 is a budget.
    static constexpr std::size_t MAX_STEPS = 64;
    // Points kept across all steps; canon LIMITS.historyPointsMax, drift-tested beside MAX_STEPS.
    // cli and pystencil read both caps through stencil_cli_historyCaps.
    static constexpr std::size_t MAX_POINTS = 2000000;

    // Without `baseStep` the JS default applies: 0 if there are lines, else -1.
    void reset(const Snapshot& s);
    void reset(const Snapshot& s, int baseStep);

    // Past MAX_STEPS, then while the points kept exceed MAX_POINTS, the oldest snapshots drop off
    // the front (never the one pushed) and the cursor shifts down. The rvalue form moves it in.
    void push(const Snapshot& s);
    void push(Snapshot&& s);

    bool canUndo() const;
    bool canRedo() const;

    // nullopt when there is nothing to undo; at step 0 the floor — no lines, on the view of
    // the step the stack starts from — moving to -1.
    std::optional<Snapshot> undo();

    std::optional<Snapshot> redo();

    int step() const { return historyStep; }
    std::size_t size() const { return history.size(); }

   private:
    std::vector<Snapshot> history;
    std::vector<std::size_t> points;  // points[i]: the points of history[i]
    std::size_t totalPoints = 0;      // the sum of `points`
    Snapshot floor{};
    int historyStep = -1;
  };

  using HistoryStack = SnapshotHistory<Lines>;
  using EditorHistory = SnapshotHistory<EditorMemento>;

  extern template class SnapshotHistory<Lines>;
  extern template class SnapshotHistory<EditorMemento>;

}
