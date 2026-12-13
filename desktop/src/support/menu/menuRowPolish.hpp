#pragma once
// Row polish (MenuHotkeys.hpp / MenuShimmer.hpp) for a menu built ONCE and reused.
// MenuShimmer is parented to `menu`; MenuHotkeyChips mutates shared QAction text and
// closes over a chip child by raw pointer, so it is rebuilt on every aboutToShow and
// torn down on every aboutToHide, BEFORE the menu's children go.
#include "MenuHotkeys.hpp"
#include "MenuShimmer.hpp"

#include <QAbstractButton>
#include <QCoreApplication>
#include <QActionEvent>
#include <QEvent>
#include <QImage>
#include <QMenu>
#include <QObject>
#include <QPainter>
#include <QStyle>
#include <QStyleOption>

#include <memory>
#include "../sheets/solidBorders.hpp"

namespace stencil::support {

  // `compact` is for a short, flat list of hotkey rows with no submenus.
  inline void wireMenuRowPolish(QMenu* menu, QObject* owner, bool compact = false) {
    new MenuShimmer(menu, menu);
    auto chips = std::make_shared<std::unique_ptr<MenuHotkeyChips>>();
    QObject::connect(menu, &QMenu::aboutToShow, owner,
                     [menu, chips, compact] { *chips = std::make_unique<MenuHotkeyChips>(menu, compact); });
    // aboutToHide, not Hide: the teardown must run while the menu is still fully alive.
    QObject::connect(menu, &QMenu::aboutToHide, owner, [chips] { chips->reset(); });
  }

  // A menu with no submenu row has no arrow to make room for: `flatMenu` follows its rows, and the
  // sheets give it the compact right padding (MENU_ITEM_RIGHT_PAD_PX holds the arrow's column).
  inline constexpr char FLAT_MENU_PROPERTY[] = "flatMenu";
  class FlatMenuFilter : public QObject {
   public:
    explicit FlatMenuFilter(QObject* parent) : QObject(parent) { setObjectName(QStringLiteral("stencilFlatMenus")); }
   protected:
    bool eventFilter(QObject* o, QEvent* e) override {
      const QEvent::Type t = e->type();
      if (t != QEvent::ActionAdded && t != QEvent::ActionRemoved && t != QEvent::ActionChanged) return false;
      auto* menu = qobject_cast<QMenu*>(o);
      if (!menu) return false;
      bool flat = true;
      for (const QAction* a : menu->actions())
        if (a->menu() && (t != QEvent::ActionRemoved || a != static_cast<QActionEvent*>(e)->action())) flat = false;
      if (menu->property(FLAT_MENU_PROPERTY).toBool() == flat) return false;
      menu->setProperty(FLAT_MENU_PROPERTY, flat);
      menu->style()->unpolish(menu);
      menu->style()->polish(menu);
      return false;
    }
  };
  inline void installFlatMenus() {
    QCoreApplication* app = QCoreApplication::instance();
    if (app && !app->findChild<QObject*>(QStringLiteral("stencilFlatMenus"), Qt::FindDirectChildrenOnly))
      app->installEventFilter(new FlatMenuFilter(app));
  }

  // The words a hovered row of `menu` wears, read off its own sheet: the row drawn bare and worded, its most changed pixel.
  inline QColor hotRowWordsOf(QMenu* menu) {
    QStyleOptionMenuItem opt;
    opt.initFrom(menu);
    opt.rect = QRect(0, 0, 160, 28);
    opt.state = QStyle::State_Enabled | QStyle::State_Selected;
    opt.menuItemType = QStyleOptionMenuItem::Normal;
    opt.checkType = QStyleOptionMenuItem::NotCheckable;
    auto draw = [&](const QString& text) {
      QImage img(opt.rect.size(), QImage::Format_ARGB32);
      img.fill(Qt::transparent);
      QPainter p(&img);
      opt.text = text;
      menu->style()->drawControl(QStyle::CE_MenuItem, &opt, &p, menu);
      return img;
    };
    const QImage bare = draw(QString()), worded = draw(QStringLiteral("MMMMMMMM"));
    QColor best;
    int most = 0;
    for (int y = 0; y < bare.height(); ++y)
      for (int x = 0; x < bare.width(); ++x) {
        const QColor a = bare.pixelColor(x, y), b = worded.pixelColor(x, y);
        const int d = std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue()) + std::abs(a.alpha() - b.alpha());
        if (d > most) most = d, best = b;
      }
    return best;
  }

  // A hosted check or radio row (browser .ctx-checkbox-item, .ctx-radio-item) hovers as its menu's rows do: the
  // hovered face under it, its words in the hovered ink, the row's shimmer sweep; `menuRowHot` lights a skin's shine.
  class MenuPickRowHover : public QObject {
   public:
    MenuPickRowHover(QWidget* row, QAbstractButton* button) : QObject(row), row(row), button(button) { row->installEventFilter(this); }

   protected:
    bool eventFilter(QObject*, QEvent* e) override {
      if (e->type() == QEvent::Enter) setHot(true);
      else if (e->type() == QEvent::Leave || e->type() == QEvent::Hide) setHot(false);
      else if (e->type() == QEvent::Paint && hot) paintFace();
      return false;
    }

   private:
    QMenu* menu() const { return qobject_cast<QMenu*>(row->parentWidget()); }
    void paintFace() {
      QMenu* m = menu();
      if (!m) return;
      QStyleOptionMenuItem opt;
      opt.initFrom(m);
      opt.rect = row->rect();
      opt.state = QStyle::State_Enabled | QStyle::State_Selected;
      opt.menuItemType = QStyleOptionMenuItem::Normal;
      opt.checkType = QStyleOptionMenuItem::NotCheckable;
      QPainter p(row);
      m->style()->drawControl(QStyle::CE_MenuItem, &opt, &p, m);
    }
    void setHot(bool on) {
      QMenu* m = menu();
      if (hot == on || (on && !m)) return;
      hot = on;
      QString sheet = button->styleSheet();
      if (!worn.isEmpty() && sheet.endsWith(worn)) sheet.chop(worn.size());
      worn.clear();
      if (on)
        if (const QColor ink = hotRowWordsOf(m); ink.isValid() && ink != button->palette().color(QPalette::WindowText))
          worn = QStringLiteral("\nQCheckBox,QRadioButton{color:%1;}").arg(ink.name(QColor::HexArgb));
      if (const QString solid = stencil::support::solidSheet(sheet + worn); solid != button->styleSheet()) button->setStyleSheet(solid);
      button->setProperty("menuRowHot", on);
      if (on && skinTraits().hasRowShimmer)
        if (QWidget* band = m->findChild<QWidget*>(QStringLiteral("menuShimmerOverlay"), Qt::FindDirectChildrenOnly))
          static_cast<gui::ShimmerOverlay*>(band)->sweepBand(row->geometry());
      row->update();
      button->update();
    }

    QWidget* row;
    QAbstractButton* button;
    QString worn;   // the hovered words' rule this row appended to its button's own sheet
    bool hot = false;
  };

}  // namespace stencil::support
