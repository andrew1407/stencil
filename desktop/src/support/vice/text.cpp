#include "text.hpp"

#include "inks.hpp"
#include "skinPrefs.hpp"
#include "../skin/widgetKind.hpp"

#include <QAbstractButton>
#include <QChildEvent>
#include <QFontMetricsF>
#include <QPainter>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QRadioButton>
#include <QTabBar>
#include <QToolBar>

namespace stencil::support {

  namespace {
    const QColor HARD_BLACK("#0a0a0c");

    QColor ghostOf(QColor c) {
      c.setAlphaF(0.55f);   // color-mix(in srgb, --vc-black 55%, transparent)
      return c;
    }

    bool inTip(const QWidget* w, const ViceAncestry& up) { return up.tip || isNamed(w, {"stencilAppTooltip"}) || w->inherits("QTipLabel"); }
    bool inConsole(const QWidget* w, const ViceAncestry& up) { return up.console || w->objectName().startsWith(QLatin1String("console")); }

    // The view's own ancestors are its viewport's past the view, which is never a popup's container.
    ViceShadow ofViewport(const QWidget* host, const ViceAncestry& up) {
      if (qobject_cast<const QHeaderView*>(host)) return ViceShadow::DROP;   // ground.css .coordinates-table th
      // A list that drops out of a selector or a search field is a menu (windows.css [role="listbox"]).
      if (isNamed(host, {"searchComboList"}) || up.comboPopup) return ViceShadow::MENU;
      if (isNamed(host, {"pointsTable", "linesList", "projectsList"})) return ViceShadow::DROP;
      return ViceShadow::NONE;
    }

    ViceShadow ofLabel(const QWidget* w, const ViceAncestry& up, bool dark) {
      if (isNamed(w, {"sectionLabel", "tlSectionTitle", "modalSection"})) return ViceShadow::OUTLINE;
      if (isNamed(w, {"modalTitle", "chatHeaderTitle"})) return ViceShadow::HEAD;
      // ground.css: on the day face's sea the two ground lines take a faint light rim instead.
      if (isNamed(w, {"coordStatus", "imageSizeInfo"})) return dark ? ViceShadow::OUTLINE : ViceShadow::DAY_RIM;
      if (isNamed(w, {"dropHintLabel"})) return dark ? ViceShadow::DROP : ViceShadow::DAY_RIM;
      if (isNamed(w, {"statusHint"})) return ViceShadow::DROP;
      if (up.toolbar) return ViceShadow::OUTLINE;   // ground.css .controls label
      if (up.chatCard || up.window) return ViceShadow::DROP;
      return ViceShadow::NONE;
    }

    ViceShadow ofButton(const QAbstractButton* b, const ViceAncestry& up) {
      if (isNamed(b, {"modalClosePill"})) return b->underMouse() && b->isEnabled() ? ViceShadow::MENU : ViceShadow::NONE;
      if (b->property("kwChipX").toBool()) return ViceShadow::NONE;
      if (up.accentPopover) return ViceShadow::MENU;
      const bool caption = (qobject_cast<const QCheckBox*>(b) || qobject_cast<const QRadioButton*>(b)) && !isNamed(b, {"formulaPill"});
      if (caption) return up.toolbar ? ViceShadow::OUTLINE : ViceShadow::DROP;   // a <label>: no tile, never dimmed
      return b->isEnabled() ? ViceShadow::DROP : ViceShadow::NONE;               // tiles.css: a dead tile drops nothing
    }

    ViceShadow byKind(const QWidget* w, const ViceAncestry& up) {
      if (w->objectName() == QLatin1String("qt_scrollarea_viewport") && w->parentWidget()) return ofViewport(w->parentWidget(), up);
      if (qobject_cast<const QMenu*>(w)) return ViceShadow::MENU;
      if (const auto* b = qobject_cast<const QAbstractButton*>(w)) return ofButton(b, up);
      if (const auto* c = qobject_cast<const QComboBox*>(w)) {
        if (isNamed(c, {"zoomCombo"})) return ViceShadow::OUTLINE;
        return c->isEditable() || !c->isEnabled() ? ViceShadow::NONE : ViceShadow::DROP;
      }
      if (qobject_cast<const QTabBar*>(w)) return w->isEnabled() ? ViceShadow::DROP : ViceShadow::NONE;
      if (qobject_cast<const QLineEdit*>(w)) return isNamed(w, {"projectNameField"}) ? ViceShadow::OUTLINE : ViceShadow::NONE;
      if (qobject_cast<const QLabel*>(w)) return ofLabel(w, up, skinDark());
      return ViceShadow::NONE;
    }
  }  // namespace

  const QVector<ViceShadowLayer>& viceShadowLayers(ViceShadow s) {
    static const QVector<ViceShadowLayer> NO_COPIES, DROP{{QPointF(2, 2), QColor(8, 2, 6, 230)}},
        OUTLINE{{QPointF(2, 2), HARD_BLACK}, {QPointF(1, 1), HARD_BLACK}, {QPointF(-1, 1), HARD_BLACK},
                {QPointF(1, -1), HARD_BLACK}, {QPointF(-1, -1), HARD_BLACK}},
        MENU{{QPointF(3, 4), QColor(10, 4, 8, 153)}, {QPointF(2, 3), QColor("#1c0d17")}},
        HEAD{{QPointF(-5, 4), ghostOf(VC_BLACK)}, {QPointF(2, 2), VC_BLACK}}, DAY_RIM{{QPointF(1, 1), QColor(255, 255, 255, 102)}};
    switch (s) {
      case ViceShadow::DROP: return DROP;
      case ViceShadow::OUTLINE: return OUTLINE;
      case ViceShadow::MENU: return MENU;
      case ViceShadow::HEAD: return HEAD;
      case ViceShadow::DAY_RIM: return DAY_RIM;
      case ViceShadow::NONE: break;
    }
    return NO_COPIES;
  }

  ViceAncestry viceAncestryOf(const QWidget* w) {
    ViceAncestry up;
    for (const QWidget* p = w->parentWidget(); p; p = p->parentWidget()) {
      const QString& name = p->objectName();
      up.toolbar |= bool(qobject_cast<const QToolBar*>(p));
      up.tip |= name == QLatin1String("stencilAppTooltip");
      up.console |= name.startsWith(QLatin1String("console"));
      up.chatCard |= name.startsWith(QLatin1String("chatCard"));
      up.window |= qobject_cast<const QDialog*>(p) || isNamed(p, {"modalShell", "llmChatDock", "chatBody"});
      up.accentPopover |= name == QLatin1String("accentPopover");
      up.comboPopup |= p->inherits("QComboBoxPrivateContainer");
    }
    return up;
  }

  ViceShadow viceShadowOf(const QWidget* w, const ViceAncestry& up) {
    if (!w) return ViceShadow::NONE;
    const ViceShadow kind = byKind(w, up);
    // windows.css: a message and the console drop nothing.
    return kind == ViceShadow::NONE || inTip(w, up) || inConsole(w, up) ? ViceShadow::NONE : kind;
  }
  ViceShadow viceShadowOf(const QWidget* w) { return w ? viceShadowOf(w, viceAncestryOf(w)) : ViceShadow::NONE; }

  ViceShadow ViceShadowCache::of(const QWidget* w) {
    if (!w) return ViceShadow::NONE;
    auto kept = walks.constFind(w);
    if (kept == walks.constEnd()) {
      kept = walks.insert(w, viceAncestryOf(w));
      for (QWidget* p = w->parentWidget(); p; p = p->parentWidget())
        connect(p, &QObject::objectNameChanged, this, &ViceShadowCache::drop, Qt::UniqueConnection);
    }
    return viceShadowOf(w, *kept);
  }

  void ViceShadowCache::seen(const QEvent* e) {
    const QEvent::Type t = e->type();
    if (t == QEvent::ParentChange ||
        ((t == QEvent::ChildAdded || t == QEvent::ChildRemoved) && static_cast<const QChildEvent*>(e)->child()->isWidgetType()))
      drop();
  }

  std::pair<QImage, QSize> viceKeycapImage(const QString& label, bool joiner, qreal px, qreal dpr, const QColor& pink) {
    QFont f(viceHeadFamilies());
    f.setWeight(QFont::Black);
    f.setPixelSize(qMax(1, qRound(px)));
    const QFontMetricsF fm(f);
    const qreal pad = joiner ? 3 : 1, w = fm.horizontalAdvance(label) + 2 * pad + 3, h = fm.height() + 4;
    QImage img(qRound(w * dpr), qRound(h * dpr), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
      QPainter p(&img);
      p.setRenderHint(QPainter::TextAntialiasing);
      p.scale(dpr, dpr);
      p.setFont(f);
      const QPointF at(pad, fm.ascent());
      for (const ViceShadowLayer& l : viceShadowLayers(ViceShadow::MENU)) {
        p.setPen(l.color);
        p.drawText(at + l.at, label);
      }
      p.setPen(joiner ? QColor(VC_INK) : pink);
      p.drawText(at, label);
    }
    return {img, QSize(qRound(w), qRound(h))};
  }

}  // namespace stencil::support
