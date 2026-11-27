// The crop's page-size row and its Custom W×H group, each forming and falling on its own
// clock so picking Custom plays independently of the row around it.
#include "OpenImageDialog.hpp"
#include "openImageDialogParts.hpp"
#include "rowDust.hpp"

namespace stencil::gui {

  // Shared by the page-size row and the Custom group: they differ only in which widget and
  // which slide clock they run on.
  void OpenImageDialog::rowChipDust(QWidget* row, QVariantAnimation*& slide, bool arriving) {
    RowDust how;
    how.quiet = motion.quietCrop;
    how.stale = [this, gen = motion.gen] { return gen != motion.gen; };
    how.mover = [this] { return size.anim; };
    how.flightMs = OI_RESIZE_MS;
    how.chip = true;
    how.ownShot = true;
    dustRow(this, row, slide, arriving, how);
  }

  // The page-size row's own arrival/departure — a second widget on its own clock (dust and
  // slide can be mid-flight on both rows at once).
  void OpenImageDialog::cropSizeRowDust(bool arriving) {
    if (arriving == motion.sizeRowShown) return;
    motion.sizeRowShown = arriving;
    rowChipDust(cropSizeRow, motion.sizeRowAnim, arriving);
  }

  // The Custom W×H group's own arrival/departure. Browser twin: openImageModal.js's
  // syncCropSizeCustom.
  void OpenImageDialog::cropSizeCustomDust(bool arriving) {
    if (arriving == motion.sizeCustomShown) return;
    motion.sizeCustomShown = arriving;
    rowChipDust(cropSizeCustomGroup, motion.sizeCustomAnim, arriving);
  }

}  // namespace stencil::gui
