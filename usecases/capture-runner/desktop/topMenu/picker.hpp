// The colour picker worked by the pointer for the top menu clips (clips.cpp): Qt's hue × saturation field pressed
// and dragged to each colour, then its value bar, then OK, every step a real mouse event on the picker's own widgets.
// Browser twin: usecases/capture-runner/browser/toolbarLook/picker.mjs.
#pragma once

#include "../captureStrip.hpp"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QTest>

namespace topMenuPicker {

  inline constexpr int DRAG_STEPS = 14;
  inline constexpr int LUM_INSET = 4;   // px: QColorLuminancePicker's own top and bottom margin (qcolordialog.cpp `coff`)

  inline QWidget* partNamed(QWidget* dlg, const char* cls) {
    for (QWidget* w : dlg->findChildren<QWidget*>())
      if (w->isVisible() && QLatin1String(w->metaObject()->className()).endsWith(QLatin1String(cls))) return w;
    return nullptr;
  }
  // Qt's field: hue falls left to right from 360 to 0, saturation from 255 at the top to 0 at the foot.
  inline QPoint fieldAt(const QWidget* f, const QColor& c) {
    const QRect r = f->contentsRect();
    return r.topLeft() + QPoint((360 - qMax(0, c.hsvHue())) * (r.width() - 1) / 360, (255 - c.hsvSaturation()) * (r.height() - 1) / 255);
  }
  inline QPoint barAt(const QWidget* b, const QColor& c) {
    const int span = b->height() - 2 * LUM_INSET - 1;
    return QPoint(b->width() / 2, LUM_INSET + (255 - c.value()) * span / 255);
  }

  // Pressed on `w` at `from`, dragged a frame a step to `to`, let go; `at` is the drawn pointer's place (global).
  inline void drag(Strip& strip, QPoint& at, QWidget* w, const QPoint& from, const QPoint& to) {
    strip.press(at = w->mapToGlobal(from));
    QTest::mousePress(w, Qt::LeftButton, {}, from);
    strip.frame(2);
    for (int i = 1; i <= DRAG_STEPS; ++i) {
      const double t = double(i) / DRAG_STEPS, ease = t * t * (3 - 2 * t);
      const QPoint p = from + (to - from) * ease;
      QTest::mouseMove(w, p);
      strip.point(at = w->mapToGlobal(p));
      strip.frame();
    }
    QTest::mouseRelease(w, Qt::LeftButton, {}, to);
    pumpFor(100);
    strip.frame(4);
  }

  // Each of `tries` picked in turn, the pointer gliding (`glide`) to where each drag starts; then OK.
  inline void pick(Strip& strip, QPoint& at, QColorDialog* dlg, const QStringList& tries, const std::function<void(const QPoint&)>& glide) {
    QWidget* field = partNamed(dlg, "QColorPicker");
    QWidget* bar = partNamed(dlg, "QColorLuminancePicker");
    for (const QString& hex : tries) {
      const QColor want(hex);
      if (field) {
        const QPoint from = fieldAt(field, dlg->currentColor());
        glide(field->mapToGlobal(from));
        drag(strip, at, field, from, fieldAt(field, want));
      }
      if (bar) {
        const QPoint from = barAt(bar, dlg->currentColor());
        glide(bar->mapToGlobal(from));
        drag(strip, at, bar, from, barAt(bar, want));
      }
      strip.frame(DWELL / 2);
    }
    QAbstractButton* ok = dlg->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
    glide(ok->mapToGlobal(ok->rect().center()));
    strip.press(at);
    QTest::mouseClick(ok, Qt::LeftButton);
    strip.frame(2);
  }

}  // namespace topMenuPicker
