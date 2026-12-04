#include "outerBar.hpp"

#include <QEvent>
#include <QHeaderView>
#include <QPointer>
#include <QScrollBar>
#include <QTableView>
#include <QVariant>

namespace stencil::support {

  namespace {
    constexpr int GAP = 6;   // px of card between the table's rim and its bar
    constexpr char OUTER_BAR[] = "vcOuterBar";
    constexpr char PLAIN_POLICY[] = "vcPlainBarPolicy";

    QWidget* cardOf(QTableView* view) {
      for (QWidget* p = view->parentWidget(); p; p = p->parentWidget())
        if (p->objectName() == QLatin1String("selPanelCard")) return p;
      return view->window();
    }

    class OuterBar : public QScrollBar {
     public:
      explicit OuterBar(QTableView* view) : QScrollBar(Qt::Vertical, cardOf(view)), view(view) {
        setObjectName(QStringLiteral("viceOuterBar"));
        QScrollBar* inner = view->verticalScrollBar();
        setRange(inner->minimum(), inner->maximum());
        setSingleStep(inner->singleStep());
        setValue(inner->value());
        connect(inner, &QScrollBar::rangeChanged, this, [this](int lo, int hi) { setRange(lo, hi); place(); });
        connect(inner, &QScrollBar::valueChanged, this, &QScrollBar::setValue);
        connect(this, &QScrollBar::valueChanged, inner, &QScrollBar::setValue);
        connect(view, &QObject::destroyed, this, &QObject::deleteLater);
        view->installEventFilter(this);
        parentWidget()->installEventFilter(this);
        place();
      }

      void place() {
        if (!view) return;
        const QHeaderView* head = view->horizontalHeader();
        const int top = head && head->isVisible() ? head->height() : 0;
        const QPoint at = view->mapTo(parentWidget(), QPoint(view->width() + GAP, top));
        setPageStep(view->verticalScrollBar()->pageStep());
        setGeometry(at.x(), at.y(), sizeHint().width(), view->height() - top);
        setVisible(view->isVisibleTo(parentWidget()) && maximum() > minimum());
        raise();
      }

     protected:
      bool eventFilter(QObject*, QEvent* e) override {
        switch (e->type()) {
          case QEvent::Move: case QEvent::Resize: case QEvent::Show: case QEvent::Hide: case QEvent::LayoutRequest:
            place();
            break;
          default: break;
        }
        return false;
      }

     private:
      QPointer<QTableView> view;
    };
  }  // namespace

  void viceOuterBar(QTableView* view, bool on) {
    QObject* bar = view->property(OUTER_BAR).value<QObject*>();
    if (on == (bar != nullptr)) return;
    if (on) {
      view->setProperty(PLAIN_POLICY, int(view->verticalScrollBarPolicy()));
      view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      view->setProperty(OUTER_BAR, QVariant::fromValue<QObject*>(new OuterBar(view)));
      return;
    }
    delete bar;
    view->setProperty(OUTER_BAR, QVariant());
    view->setVerticalScrollBarPolicy(Qt::ScrollBarPolicy(view->property(PLAIN_POLICY).toInt()));
    view->setProperty(PLAIN_POLICY, QVariant());
  }

}  // namespace stencil::support
