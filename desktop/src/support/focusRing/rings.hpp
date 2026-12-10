#pragma once
// The browser's :focus-visible outline for the skins that draw one (css/feelstencil/tiles.css, css/playstencil/tiles.css):
// a text field shows it on any focus, any other control only on a focus the keyboard moved (Tab, Backtab, a shortcut),
// never the canvas. Qt has no outline, so one mouse-transparent layer over each window strokes it, `offset` px clear of
// the widget, its corner the widget's own radius plus the offset, as Chrome bends an outline round a border-radius.
#include "../cssShadow/box.hpp"
#include <QColor>
#include <QHash>
#include <QObject>
#include <QPointer>

#include <functional>

class QFocusEvent;
class QWidget;

namespace stencil::support {

  // A box the user types in: a line, a text area, a spin box or an editable selector.
  bool isTextField(const QWidget* w);
  // The widget a focus outlines: a spin box's or a selector's own frame, not the line inside it.
  QWidget* ringHolder(QWidget* w);
  // What a focus event does to the outline: show it on the event's widget, take it off, or leave it as it is (a
  // window losing or regaining focus, a popup opening over it).
  enum class RingMove { SHOW, CLEAR, KEEP };
  RingMove ringMoveOf(const QWidget* w, const QFocusEvent* e);
  // A widget the outline may wrap: in an ordinary window, never the canvas or a skin's own layer.
  // A layer inside a frame that lights for it (the script editor's text: browser .script-editor-wrap:focus-within).
  inline constexpr const char* FRAME_LIT_PROPERTY = "stencilFrameLit";
  bool isRingable(const QWidget* w);

  // `glow` lies round the widget's own box under the outline (playstencil's --ps-glow); width 0 strokes no outline.
  struct RingStyle { double width = 1; double offset = 2; QColor color; double radius = 0; CssShadow glow{}; };

  class FocusRings : public QObject {
   public:
    using StyleOf = std::function<RingStyle(const QWidget*)>;
    FocusRings(QObject* parent, StyleOf style);
    ~FocusRings() override;

    void onFocus(QWidget* w, QFocusEvent* e);
    // A widget moved or resized: the window's layer follows it, the ring its widget.
    void onGeometry(QWidget* w);
    // A frame lit by hover or a focus inside it (browser .script-editor-wrap): its glow alone, one a window.
    void setLit(QWidget* w, bool on);
    // A key under the pointer and its glow (playstencil's :hover --ps-glow); off clears it only if it is still `w`'s.
    void setHovered(QWidget* w, bool on, const CssShadow& glow = {});
    QWidget* ringOf(QWidget* window) const;
    int layerCount() const;

   private:
    StyleOf style;
    QHash<QWidget*, QPointer<QWidget>> layers;   // one a window, made at its first outline
  };

}  // namespace stencil::support
