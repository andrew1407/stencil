#pragma once
// The layout a skin re-spaces the editor by (SkinTraits pagePadPx …): the page inset from the window, the toolbar
// row's inner panel and the image line's own height (browser .container, .controls, #image-info), each widget's
// plain margins kept on first touch and put back when the skin leaves or fullscreen runs to the edge.
#include "SkinLookStrategy.hpp"

#include <QLabel>
#include <QLayout>
#include <QWidget>

namespace stencil::support {

  namespace detail {
    // `on`: `skinned`, else what `margins` held before the skin first touched it (kept on `owner`).
    template <typename Get, typename Set>
    void swapMargins(QObject* owner, bool on, const QMargins& skinned, Get get, Set set) {
      if (!owner->property("plainMargins").isValid()) owner->setProperty("plainMargins", QVariant::fromValue(get()));
      const QMargins want = on ? skinned : owner->property("plainMargins").value<QMargins>();
      if (get() != want) set(want);
    }
    inline void swapLayoutMargins(QWidget* w, bool on, const QMargins& skinned) {
      if (w && w->layout())
        swapMargins(w, on, skinned, [w] { return w->layout()->contentsMargins(); }, [w](const QMargins& m) { w->layout()->setContentsMargins(m); });
    }
  }  // namespace detail

  // The gap under the canvas's read-out: none where the page pad already rings the editor (browser .coord-status sits on the panel's foot).
  inline int canvasFootGap() { return skinTraits().pagePadPx > 0 ? 0 : 14; }

  // Re-run on every theme pass and fullscreen flip (fsEditor: no inset, the canvas runs to the edge).
  inline void applySkinMetrics(QWidget* editor) {
    if (!editor) return;
    const SkinTraits& t = skinTraits();
    const int pad = editor->property("fsEditor").toBool() ? 0 : t.pagePadPx;
    if (editor->contentsMargins() != QMargins(pad, pad, pad, pad)) editor->setContentsMargins(pad, pad, pad, pad);
    const bool on = pad > 0;
    if (QWidget* foot = editor->findChild<QWidget*>(QStringLiteral("canvasFoot")); foot && foot->parentWidget() && foot->parentWidget()->layout()) {
      QLayout* central = foot->parentWidget()->layout();
      QMargins m = central->contentsMargins();
      m.setBottom(editor->property("fsEditor").toBool() ? 0 : canvasFootGap());
      if (m != central->contentsMargins()) central->setContentsMargins(m);
    }
    detail::swapLayoutMargins(editor->findChild<QWidget*>(QStringLiteral("toolWrapRow")), on,
                              QMargins(t.controlsPadX, 0, t.controlsPadX, t.controlsPadBottom));
    // #image-info: 27px tall (14px type on a 27px line); its gap above is the wrapper's own (DockChrome::setInfoGap).
    if (QWidget* bar = editor->findChild<QWidget*>(QStringLiteral("imageInfoBar"))) {
      const QList<QLabel*> labels = bar->findChildren<QLabel*>(Qt::FindDirectChildrenOnly);   // the size, then incognito
      for (int i = 0; i < labels.size(); ++i) {
        QLabel* l = labels[i];
        detail::swapMargins(l, on, QMargins(i ? 0 : 10, 5, 10, 6), [l] { return l->contentsMargins(); },
                            [l](const QMargins& m) { l->setContentsMargins(m); });
      }
    }
  }

}  // namespace stencil::support
