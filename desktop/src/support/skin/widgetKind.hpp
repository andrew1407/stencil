#pragma once
// What a framed skin's painters see a widget as (browser css/retrowave/backdrop.css, tiles.css; css/vice/ground.css):
// its object name, the editor's ground, the header-and-toolbar box over it, the role the app gives it, and the
// tile, field, frame or window it is lit as. Retrowave and vice classify by these alike.
#include <QRect>
#include <QWidget>

#include <algorithm>
#include <initializer_list>

class QToolBar;

namespace stencil::support {

  // The dynamic property the app names a widget's role by, where a class name would tie support/ to app/.
  inline constexpr const char* ROLE_PROPERTY = "stencilRole";
  inline constexpr const char* POINTS_PANEL_ROLE = "pointsPanel";   // the selection panel (backdrop.css .coordinates-panel)
  inline bool isPointsPanel(const QWidget* w) { return w->property(ROLE_PROPERTY).toString() == QLatin1String(POINTS_PANEL_ROLE); }

  // A tile is a button or a selector, a field a text box, a frame one of the app's big tubes (the toolbar, the
  // canvas, the panels, the status lines) and a window a dialog, a menu, a tip or a notice.
  enum class WidgetKind { NONE, TILE, FIELD, FRAME, WINDOW };

  // `w`'s objectName is one of `names`.
  inline bool isNamed(const QWidget* w, std::initializer_list<const char*> names) {
    const QString n = w->objectName();
    return std::any_of(names.begin(), names.end(), [&n](const char* x) { return n == QLatin1String(x); });
  }
  // A window's or the chat's title, which a skin may set in capitals (skinFont.hpp setCapsTitle).
  bool isCapsTitle(const QWidget* w);
  // The editor's ground: the inner QMainWindow, a plain widget (app/setup/WindowAssembly.cpp groundedEditor).
  bool isGround(const QWidget* w);

  inline constexpr int WRAP_GAP = 12;   // px under the box before the image line (.controls-wrapper margin-bottom)
  // The header bar or the toolbar, outside fullscreen (where each hangs over the canvas in its own tube).
  bool isWrapperPart(const QWidget* w);
  // The box's two bars as shown now (null: hidden, or hung over the canvas in fullscreen), looked up once a paint.
  struct WrapperParts { const QToolBar* header; const QToolBar* controls; };
  WrapperParts wrapperParts(const QWidget* ground);
  // The box in the ground's coordinates: the shown bars' union less the gap below; empty with neither shown.
  QRect wrapperBoxOf(const WrapperParts& parts);
  inline QRect wrapperBox(const QWidget* ground) { return wrapperBoxOf(wrapperParts(ground)); }
  // A skin that frames the box (SkinTraits::isWrapperClipped) clips the folding toolbar to it: its captions peeked under the frame as
  // it closed (user report; the browser's wrapper is overflow: hidden).
  void clipToWrapperBox(QWidget* bar);

  // Lit only under the pointer (the project name's chips, a keyword chip): kept by its host, asked again as it paints.
  bool isLitOnHover(const QWidget* w);
  // What `w` is lit as, or nothing: a control with a sheet of its own draws itself.
  WidgetKind widgetKindOf(const QWidget* w);
  // A tile the browser's skin rule insets (tiles.css box-shadow: inset), which QSS cannot draw: its frame filter does.
  bool isInsetTile(const QWidget* w);
  // The box a framed widget's tube runs round, in its own coordinates: the selection panel's title and card together
  // (the dock's stretch under them is bare page), any other widget its rect.
  QRect frameBoxOf(const QWidget* w);

}  // namespace stencil::support
