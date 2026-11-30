// A dialog over a narrow window: its host's step, and the caps browser css/animations/responsive.css
// puts on `#settings-modal, .app-modal` — max-width 100vw − 28 (≤960), max-height 88vh (≤680), and
// width 100vw − 24 with max-height 92vh (≤460). The host window is the viewport.
#include "widthSteps.hpp"
#include "../modal/modalReveal.hpp"   // dialogHost

#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QStyle>
#include <QVariantList>

namespace stencil::support {

  void repolishTree(QWidget* root) {
    if (!root) return;
    QStyle* style = root->style();
    style->unpolish(root);
    style->polish(root);
    for (QWidget* child : root->findChildren<QWidget*>()) {
      child->style()->unpolish(child);
      child->style()->polish(child);
    }
    root->update();
  }

  namespace {
    constexpr const char* WIDE_LIMITS_PROPERTY = "stencilModalFitWide";   // min/max w, min/max h before a cap
    constexpr int TABLET_GUTTER = 28;   // calc(100vw - 28px)
    constexpr int SMALL_GUTTER = 24;    // calc(100vw - 24px): 12px each side
    constexpr double PHONE_MAX_H = 0.88;
    constexpr double SMALL_MAX_H = 0.92;

    void restoreWide(QDialog& dlg) {
      const QVariantList wide = dlg.property(WIDE_LIMITS_PROPERTY).toList();
      if (wide.size() != 4) return;
      dlg.setMinimumSize(wide[0].toInt(), wide[2].toInt());
      dlg.setMaximumSize(wide[1].toInt(), wide[3].toInt());
      dlg.setProperty(WIDE_LIMITS_PROPERTY, QVariant());
    }

    void fit(QDialog& dlg) {
      QWidget* host = dialogHost(&dlg);
      const WidthStep step = widthStepOf(host);
      if (setWidthStep(&dlg, step)) repolishTree(&dlg);   // re-shown after its host changed step
      restoreWide(dlg);
      if (step == WidthStep::WIDE || !host) return;
      dlg.setProperty(WIDE_LIMITS_PROPERTY, QVariantList{dlg.minimumWidth(), dlg.maximumWidth(),
                                                         dlg.minimumHeight(), dlg.maximumHeight()});
      const int capW = host->width() - (step == WidthStep::SMALL ? SMALL_GUTTER : TABLET_GUTTER);
      int w = qMin(dlg.width(), capW);
      if (step == WidthStep::SMALL) w = capW;   // a width, not a cap: every modal spans the gutters
      dlg.setMinimumWidth(qMin(dlg.minimumWidth(), w));
      dlg.setMaximumWidth(step == WidthStep::SMALL ? w : qMin(dlg.maximumWidth(), capW));
      if (step == WidthStep::SMALL) dlg.setMinimumWidth(w);
      int h = dlg.height();
      if (step != WidthStep::TABLET) {
        const int capH = int(host->height() * (step == WidthStep::SMALL ? SMALL_MAX_H : PHONE_MAX_H));
        h = qMin(h, capH);
        dlg.setMinimumHeight(qMin(dlg.minimumHeight(), capH));
        dlg.setMaximumHeight(qMin(dlg.maximumHeight(), capH));
      }
      if (QSize(w, h) != dlg.size()) dlg.resize(w, h);
    }

    class ModalFitFilter : public QObject {
     public:
      explicit ModalFitFilter(QObject* parent) : QObject(parent) { setObjectName(QStringLiteral("stencilModalFitFilter")); }

     protected:
      // Polish comes before the dialog's own and its children's, so the sheet sees the flags first.
      bool eventFilter(QObject* o, QEvent* e) override {
        const QEvent::Type t = e->type();
        if (t != QEvent::Polish && t != QEvent::Show) return QObject::eventFilter(o, e);
        auto* dlg = qobject_cast<QDialog*>(o);
        if (!dlg || !dlg->isWindow()) return QObject::eventFilter(o, e);
        if (t == QEvent::Polish) setWidthStep(dlg, widthStepOf(dialogHost(dlg)));
        else if (!e->spontaneous()) fit(*dlg);
        return QObject::eventFilter(o, e);
      }
    };
  }  // namespace

  void installModalFit() {
    QCoreApplication* app = QCoreApplication::instance();
    if (!app || app->findChild<QObject*>(QStringLiteral("stencilModalFitFilter"), Qt::FindDirectChildrenOnly)) return;
    app->installEventFilter(new ModalFitFilter(app));
  }

}  // namespace stencil::support
