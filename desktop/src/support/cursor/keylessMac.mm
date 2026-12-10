#include "keyless.hpp"

#include <Qt>

#import <AppKit/AppKit.h>

namespace stencil::gui {

  // The shapes a chat key or edge wears; any other is left to Qt.
  void setKeylessCursor(Qt::CursorShape shape) {
    NSCursor* cursor = nil;
    switch (shape) {
      case Qt::ArrowCursor: cursor = NSCursor.arrowCursor; break;
      case Qt::PointingHandCursor: cursor = NSCursor.pointingHandCursor; break;
      case Qt::IBeamCursor: cursor = NSCursor.IBeamCursor; break;
      case Qt::OpenHandCursor: cursor = NSCursor.openHandCursor; break;
      case Qt::ClosedHandCursor: cursor = NSCursor.closedHandCursor; break;
      case Qt::SizeHorCursor: case Qt::SplitHCursor: cursor = NSCursor.resizeLeftRightCursor; break;
      case Qt::SizeVerCursor: case Qt::SplitVCursor: cursor = NSCursor.resizeUpDownCursor; break;
      default: return;
    }
    [cursor set];
  }

}  // namespace stencil::gui
