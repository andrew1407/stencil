#include "words.hpp"

#include "inks.hpp"
#include "../skin/widgetKind.hpp"

#include <QAbstractButton>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QRadioButton>

namespace stencil::support {

  namespace {
    // --ps-drop: 0 1px 3px rgba(0,0,0,.4); the pale pick's light face 0 1px 0 rgba(255,255,255,.75).
    QVector<TextShadow> drop(const PsTokens& t) {
      if (t.pale && !t.dark) return {{QPointF(0, 1), 0, QColor(255, 255, 255, 191)}};
      return {{QPointF(0, 1), 3, QColor(0, 0, 0, 102)}};
    }
    // --ps-shine: 0 0 6px rgba(255,255,255,.75), 0 1px 2px rgba(0,0,0,.35); the pale light face's 0 0 6px rgba(255,255,255,.95).
    QVector<TextShadow> shine(const PsTokens& t) {
      if (t.pale && !t.dark) return {{QPointF(), 6, QColor(255, 255, 255, 242)}};
      return {{QPointF(0, 1), 2, QColor(0, 0, 0, 89)}, {QPointF(), 6, QColor(255, 255, 255, 191)}};
    }

    bool inMenu(const QWidget* w) {
      for (const QWidget* p = w->parentWidget(); p; p = p->parentWidget())
        if (qobject_cast<const QMenu*>(p) || isNamed(p, {"accentPopover"})) return true;
      return false;
    }

    QVector<TextShadow> ofButton(const QAbstractButton* b, const PsTokens& t) {
      if (b->property("menuRowHot").toBool()) return shine(t);   // windows.css .ctx-radio-item:hover, .ctx-checkbox-item:hover
      if (!b->isEnabled() || b->text().isEmpty() || inMenu(b) || b->property("kwChipX").toBool() || b->property("swatchColor").isValid()) return {};
      if (isNamed(b, {"modalClosePill"})) return b->underMouse() ? shine(t) : QVector<TextShadow>{};   // windows.css .app-modal-close:hover
      if ((qobject_cast<const QCheckBox*>(b) || qobject_cast<const QRadioButton*>(b)) && !isNamed(b, {"formulaPill"})) return {};
      const bool lit = b->underMouse() || (b->isCheckable() && b->isChecked()) || b->property("primaryCta").toBool() ||
                       b->property("drawToggle").toString() == QLatin1String("on");
      return lit ? shine(t) : drop(t);
    }
  }  // namespace

  QVector<TextShadow> playStencilShine() { return shine(playStencilTokensNow()); }

  QVector<TextShadow> playStencilWordShadow(const QWidget* w) {
    const PsTokens& t = playStencilTokensNow();
    if (const auto* b = qobject_cast<const QAbstractButton*>(w)) return ofButton(b, t);
    if (const auto* c = qobject_cast<const QComboBox*>(w)) return c->isEditable() || !c->isEnabled() || inMenu(c) ? QVector<TextShadow>{} : drop(t);
    if (qobject_cast<const QLineEdit*>(w)) return isNamed(w, {"projectNameField"}) ? drop(t) : QVector<TextShadow>{};
    if (!qobject_cast<const QLabel*>(w)) return {};
    if (isNamed(w, {"modalTitle", "chatHeaderTitle"})) return shine(t);
    if (isNamed(w, {"sectionLabel", "tlSectionTitle", "modalSection", "panelSectionHeader", "coordStatus", "imageSizeInfo", "dropHintLabel", "modalEmpty"}))
      return drop(t);
    return {};
  }

}  // namespace stencil::support
