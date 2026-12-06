#pragma once
// A video scrub bar: the player's own progress line, and the play/pause button left of it, shared by
// any surface that picks a frame. Browser twin: .oi-scrub (css/components/openImage.css) over the
// same tokens; the bar's paint is the QSS rule for #oiFrameScrub in resources/qss/app/fields.qss.
#include <QEvent>
#include <QMouseEvent>
#include <QObject>
#include <QSlider>
#include <QString>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QToolButton>

#include "iconSet.hpp"
#include "motionIcons.hpp"   // glyphInk

#include <algorithm>

namespace stencil::gui {

  // A player's bar seeks WHERE YOU TAP; a plain QSlider steps one page. SH_Slider_AbsoluteSetButtons
  // says so, but a per-widget QStyle drops the app stylesheet - so the press is mapped here.
  class ScrubClick : public QObject {
   public:
    using QObject::QObject;

   protected:
    bool eventFilter(QObject* obj, QEvent* ev) override {
      auto* s = qobject_cast<QSlider*>(obj);
      if (s && ev->type() == QEvent::MouseButtonPress) {
        auto* me = static_cast<QMouseEvent*>(ev);
        if (me->button() == Qt::LeftButton) {
          // The travel is the groove less the handle, which straddles the value it marks.
          const int handle = s->style()->pixelMetric(QStyle::PM_SliderLength, nullptr, s);
          const int span = std::max(1, s->width() - handle);
          const int x = int(me->position().x()) - handle / 2;
          s->setValue(QStyle::sliderValueFromPosition(s->minimum(), s->maximum(), x, span));
        }
      }
      return QObject::eventFilter(obj, ev);
    }
  };

  // The frame scrub as a player's progress bar: named for the QSS that paints it
  // (#oiFrameScrub, or another name that rule lists), a pointer cursor QSS cannot give it, and tap-to-seek.
  inline void makeScrubBar(QSlider* s, const QString& name = QStringLiteral("oiFrameScrub")) {
    s->setObjectName(name);
    s->setCursor(Qt::PointingHandCursor);
    s->installEventFilter(new ScrubClick(s));
  }

  // Play or Pause, as a press would do (llm-chat.md §14.6): the glyph, tooltip and accessible name follow
  // the state, and a palette or style change re-inks the glyph, so a theme or skin swap recolours it.
  class PlayButton : public QToolButton {
   public:
    explicit PlayButton(QWidget* parent) : QToolButton(parent) {
      setObjectName(QStringLiteral("clipPlay"));
      setCursor(Qt::PointingHandCursor);
      setIconSize(QSize(ICON_PX, ICON_PX));
      refresh();
    }
    void setPlaying(bool on) {
      if (on == playing) return;
      playing = on;
      refresh();
    }
    bool isPlaying() const { return playing; }

   protected:
    bool event(QEvent* e) override {
      const bool restyled = e->type() == QEvent::PaletteChange || e->type() == QEvent::StyleChange;
      const bool handled = QToolButton::event(e);
      if (restyled) refresh();
      return handled;
    }

   private:
    static constexpr int ICON_PX = 14;   // the scrub row's line height
    void refresh() {
      const QString word = playing ? QStringLiteral("Pause") : QStringLiteral("Play");
      setToolTip(word);
      setAccessibleName(word);
      setIcon(themedIcon(playing ? QStringLiteral("pause") : QStringLiteral("play"), support::glyphInk(this), ICON_PX));
    }
    bool playing = false;
  };

}  // namespace stencil::gui
