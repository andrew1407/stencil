#pragma once
// The Pairing window's page columns, read by the Host and Join pages alike: a page's own column, a row of
// buttons at one gap, and a gapless column whose rows carry their own gaps. Browser twin: browser/css/components/pair/pair.css.
#include "modalChrome.hpp"

#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>
#include <initializer_list>

namespace stencil::gui::pairPage {

  inline constexpr int BUTTON_GAP = 8;   // between buttons on one row, as on an invite card

  inline QVBoxLayout* page(QWidget* w) {
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 14, 0, 0);   // browser .oi-tabs margin-bottom
    v->setSpacing(BODY_SPACING);
    return v;
  }

  inline QHBoxLayout* buttonRow(std::initializer_list<QPushButton*> buttons) {
    auto* row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(BUTTON_GAP);   // a row in a gapless column would inherit its 0
    for (QPushButton* b : buttons) row->addWidget(b);
    row->addStretch(1);
    return row;
  }

  // A column whose rows carry their own gaps: a row sliding shut folds its gap with it.
  inline QVBoxLayout* tight() {
    auto* v = new QVBoxLayout;
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    return v;
  }

}  // namespace stencil::gui::pairPage
