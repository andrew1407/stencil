#include "revealRow.hpp"
#include "../WrapRow.hpp"
#include "../../easeWindowHeight.hpp"   // reaskUp

#include <QLayout>
#include <QPointer>
#include <QVariantAnimation>
#include <QVector>
#include <algorithm>

namespace stencil::gui::ctl {

  // A group in a toolbar row: the row laid out top-down now, from the WrapRow to the group's parent. Left to the
  // queued requests the parent lays it out first, at the width it had a step ago, and squeezes the opener to fit
  // (user report: the fields over the f(x,y) pill's right half). False outside a WrapRow.
  bool layOutRow(QWidget* g) {
    QVector<QWidget*> chain;
    for (QWidget* p = g ? g->parentWidget() : nullptr; p && !p->isWindow() && p->layout(); p = p->parentWidget()) {
      chain.push_back(p);
      auto* row = dynamic_cast<WrapRow*>(p);
      if (!row) continue;
      support::reaskUp(g, row->parentWidget());
      for (auto it = chain.rbegin(); it != chain.rend(); ++it) (*it)->layout()->activate();
      row->remeasure();
      return true;
    }
    return false;
  }

  // The group's natural box, laid out at it, and where it lands: in a row, its slot's left with the cap still at 0
  // (rows pack left); elsewhere its slot with the cap lifted.
  QSize measureOpening(QWidget* g, int savedMax, QPoint* landing) {
    const bool inRow = layOutRow(g);
    if (inRow) *landing = g->mapTo(g->window(), QPoint(0, 0));
    g->setMaximumWidth(savedMax);
    QSize natural = g->sizeHint().expandedTo(QSize(1, g->height()));
    // An expanding group is wider than its hint: its slot is read with the cap lifted.
    if (!inRow || (g->sizePolicy().horizontalPolicy() & QSizePolicy::ExpandFlag))
      if (QWidget* p = g->parentWidget(); p && p->layout()) {
        p->layout()->activate();
        natural.setWidth(std::max(natural.width(), g->width()));
      }
    if (!inRow) *landing = g->mapTo(g->window(), QPoint(0, 0));
    natural.setWidth(std::min(natural.width(), savedMax));
    if (g->size() != natural) g->resize(natural);
    return natural;
  }

  // Each step of a slot's slide lays its row out at once, top-down (layOutRow).
  void followRow(QVariantAnimation* slide, QWidget* g) {
    QPointer<QWidget> guard(g);
    QObject::connect(slide, &QVariantAnimation::valueChanged, g, [guard] { if (guard) layOutRow(guard); });
  }

}  // namespace stencil::gui::ctl
