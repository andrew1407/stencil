#include "MenuHotkeys.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "../skinPrefs.hpp"
#include "../narrow/widthSteps.hpp"
#include "../icon/iconMotionTypes.hpp"   // gui::ROW_DRESSED_PROPERTY
#include <QApplication>
#include <QStyleOption>
#include <optional>

namespace stencil::support {

  namespace {
    constexpr qreal AQUA_MENU_CAP_SCALE = 11.0 / 14.0;   // 14px × 11/14: the browser's aqua menu cap
    // A row's "\t" earns 12px from the style (QStyleSheetStyle, as QCommonStyle) and an icon row 24px for a 16px icon
    // column (aqua's 17px: its fixed-height rows draw the icon wider); the label-to-key gap is the skin's.
    constexpr int TAB_SPACING_PX = 12, ICON_COLUMN_SLACK_PX = 8, AQUA_ICON_COLUMN_SLACK_PX = 1;
    constexpr int SLACK_X = gui::TipBody::SHAKE_SLACK_X, SLACK_Y = gui::TipBody::SHAKE_SLACK_Y;
    QString labelOf(const QString& text) {   // a chipped row's label, its run of spaces dropped
      const int tab = text.indexOf('\t');
      QString label = tab >= 0 ? text.left(tab) : text;
      while (!label.isEmpty() && label.back().isSpace()) label.chop(1);
      return label;
    }
    void dress(QAction* a, int by) { a->setProperty(gui::ROW_DRESSED_PROPERTY, a->property(gui::ROW_DRESSED_PROPERTY).toInt() + by); }
    // QMenu sizes a keyed row by a taller face squeezed to the drawn width; QMenu::item's font-size draws it in the menu's.
    QFont liftedFont(QMenu* menu, int lift) {
      const QFont drawn = menu->font();
      QFont f = drawn;
      const QString drawnSize = QStringLiteral("\nQMenu::item{font-size:%1px;}").arg(QFontInfo(drawn).pixelSize());
      if (!menu->styleSheet().contains(drawnSize)) menu->setStyleSheet(menu->styleSheet() + drawnSize);
      QStyleOptionMenuItem item;   // a row's icon, not the menu's own 20px (SnappyTooltipStyle)
      const int want = std::max(menu->style()->pixelMetric(QStyle::PM_SmallIconSize, &item, menu), QFontMetrics(f).height()) + lift;
      for (int px = QFontInfo(f).pixelSize(); px < 96 && QFontMetrics(f).height() < want; ++px) f.setPixelSize(px + 1);
      const QString abc = QStringLiteral("Abcdefghijklmnopqrstuvwxyz (0123456789)");
      const int room = QFontMetrics(drawn).horizontalAdvance(abc);
      for (int st = 100; st > 1 && QFontMetrics(f).horizontalAdvance(abc) > room; --st) f.setStretch(st - 1);
      return f;
    }
  }  // namespace

  // `compact` is for a FLAT list of hotkey rows, never one with submenu-opener rows. Never
  // setFixedWidth: calcActionRects() sizes the shortcut column from sizeHint, so the chip spills.
  MenuHotkeyChips::MenuHotkeyChips(QMenu* root, bool compact) : compact(compact) {
    const QWidget* host = root && root->parentWidget() ? root->parentWidget() : QApplication::activeWindow();
    hideHints = widthStepOf(host) == WidthStep::SMALL;
    if (this->compact && root) root->setStyleSheet(gui::compactMenuQss(skinTraits().hasGlassMenus));
    gui::Palette pal = gui::currentPalette();
    if (skinTraits().hasInkedMenuJoiners) pal.textMuted = pal.textMain;
    wire(root, pal);
  }

  MenuHotkeyChips::~MenuHotkeyChips() {
    for (auto& row : rows) {
      // The menu outlives this object (rebuilt per aboutToShow): an orphaned chip would
      // overlap a later wiring's row. The shake closes over the raw pointer — stop it first.
      if (row.shake) row.shake->stop();
      delete row.chip, row.chip = nullptr;
      if (!row.action) continue;
      dress(row.action, -1);   // first, so the put-back face reaches the toolbar
      row.action->setText(row.originalText);
      row.action->setShortcut(row.originalShortcut);
      row.action->setFont(row.originalFont);
    }
  }

  // Leaving a row fires no hovered(); the chip settles and the guard resets, so returning
  // reads as fresh.
  bool MenuHotkeyChips::eventFilter(QObject* o, QEvent* e) {
    if (e->type() == QEvent::Leave || e->type() == QEvent::Hide) {
      stopShake(current.value(o));
      current.remove(o);
      if (auto* m = qobject_cast<QMenu*>(o); m && skinTraits().menuCurrentNudgePx) place(m);   // the step goes back
    }
    return false;
  }

  // An action shared by several menus may already be chipped by a live MenuHotkeyChips (its text is
  // the padded stand-in) - read the cached combo then, else the live shortcut().
  QString MenuHotkeyChips::comboOf(QAction* a) {
    const QString t = a->text();
    const int tab = t.indexOf('\t');
    if (tab >= 0) {
      const QVariant cached = a->property("stencilHotkeyCombo");
      if (cached.isValid()) return cached.toString();
      return t.mid(tab + 1);
    }
    const QString combo = a->shortcut().toString(QKeySequence::NativeText);
    a->setProperty("stencilHotkeyCombo", combo.isEmpty() ? QVariant() : combo);
    return combo;
  }

  void MenuHotkeyChips::wire(QMenu* menu, const gui::Palette& pal) {
    // A submenu may carry its own compact MenuHotkeyChips already; a second wiring would
    // double the chips and fight over the actions' text.
    menu->setProperty("stencilHotkeyChipsWired", true);
    menu->ensurePolished();   // the skin's face, which a lifted row is drawn back in
    menu->installEventFilter(this);
    const int lift = skinTraits().menuKeyRowLiftPx;
    std::optional<QFont> lifted;   // one face a menu: fitting it loads a font a step
    for (QAction* a : menu->actions()) {
      if (a->isSeparator() || qobject_cast<QWidgetAction*>(a)) continue;
      if (QMenu* sub = a->menu(); sub && !sub->property("stencilHotkeyChipsWired").toBool()) wire(sub, pal);
      const QString combo = comboOf(a);
      if (combo.isEmpty()) continue;
      const QString label = labelOf(a->text());
      Row row;
      row.action = a, row.menu = menu, dress(a, 1);
      row.originalText = a->text(), row.originalShortcut = a->shortcut();
      if (hideHints) {   // no chip and no native column: the label alone, put back by the destructor
        a->setText(label);
        a->setShortcut(QKeySequence());
        rows.push_back(row);
        continue;
      }
      row.chip = new gui::TipBody(menu);
      row.chip->setAttribute(Qt::WA_TransparentForMouseEvents);
      row.chip->setContentsMargins(SLACK_X, SLACK_Y, SLACK_X, SLACK_Y);   // the shake's room: an edge cap was cut mid-flick (user report)
      // Aqua's 3px rows: an 11px cap (browser css/aqua/menus.css .ctx-hotkey .tip-key) clears the row above.
      row.chip->setTip(gui::comboKeycapsHtml(skinTraits().hasLowerCaseKeys ? combo.toLower() : combo, pal, gui::ON_MAC, skinTraits().hasGlassMenus ? AQUA_MENU_CAP_SCALE : 1.0));
      row.chip->show(), row.chip->adjustSize();
      row.chip->capCount();   // the keycap regions now: nothing else calls it, and the shake paints nothing without them
      row.originalFont = a->font();
      if (lift > 0) a->setFont(lifted ? *lifted : *(lifted = liftedFont(menu, lift)));
      // A run of spaces up to the chip's width less the style's slack, measured: a space's advance is rounded.
      const QFontMetrics fm(a->font().resolve(menu->font())), drawn = menu->fontMetrics();
      const int slack = TAB_SPACING_PX - skinTraits().menuKeyGapPx + (a->icon().isNull() ? 0 : skinTraits().hasGlassMenus ? AQUA_ICON_COLUMN_SLACK_PX : ICON_COLUMN_SLACK_PX);
      const QFontMetricsF inked(menu->font());   // ink past the advance (DejaVu Bold's 0.8px) stands off the key too
      const int need = std::max(0, row.chip->width() - 2 * SLACK_X - slack - fm.horizontalAdvance(label) + drawn.horizontalAdvance(label) + qRound(std::max(0.0, inked.boundingRect(label).right() - inked.horizontalAdvance(label))));
      const int space = fm.horizontalAdvance(QLatin1Char(' '));
      QString run(space > 0 ? need / space : 0, QLatin1Char(' '));   // near the fit: the two loops settle the rounding
      while (!run.isEmpty() && fm.horizontalAdvance(run) > need) run.chop(1);
      while (space > 0 && fm.horizontalAdvance(run + QLatin1Char(' ')) <= need) run += QLatin1Char(' ');
      for (int i = 0; i < 8 && fm.horizontalAdvance(run + QChar(0x200A)) <= need; ++i) run += QChar(0x200A);   // hair spaces (~1px) fill the last space's worth
      // The run rides in the LABEL, the "\t" left bare: QMenu adds the widest shortcut beside the widest label, so a run
      // in the shortcut column widened every row by the widest key (qmenu.cpp calcActionRects).
      a->setText(label + run + QLatin1Char('\t'));
      // Under Fusion a "\t" padding text plus a live native shortcut makes QMenuPrivate
      // reserve the shortcut column twice.
      a->setShortcut(QKeySequence());
      rows.push_back(row);
    }
    installPlacer(menu);
    QObject::connect(menu, &QMenu::hovered, this,
                     [this, menu](QAction* a) { shakeRow(menu, a); });
  }

  // actionGeometry() is meaningless before Show. The live poll (browser contextMenu.js
  // LIVE_SYNC_INTERVAL_MS) catches an action going visible/invisible under an open menu.
  void MenuHotkeyChips::installPlacer(QMenu* menu) {
    auto* liveSync = new QTimer(this);
    liveSync->setInterval(120);
    QObject::connect(liveSync, &QTimer::timeout, this, [this, menu] { place(menu); });
    QObject::connect(menu, &QMenu::aboutToShow, this, [this, menu, liveSync] {
      place(menu);
      liveSync->start();
    });
    QObject::connect(menu, &QMenu::aboutToHide, this, [this, menu, liveSync] {
      liveSync->stop();
      stopShake(current.value(menu));
      current.remove(menu);
    });
    place(menu);
  }

  void MenuHotkeyChips::place(QMenu* menu) {
    for (auto& row : rows) {
      if (row.menu != menu || !row.chip || !row.action) continue;
      const QRect r = menu->actionGeometry(row.action);
      if (!r.isValid() || !row.action->isVisible()) { row.chip->hide(); continue; }
      if (row.chip->isHidden()) row.chip->show();
      // Right-pinned like the browser's .ctx-hotkey; compact and flat menus have no submenu arrow.
      const int MENU_RIGHT_PAD = compact || menu->property("flatMenu").toBool() ? 10
                                 : skinTraits().menuRightPadPx ? skinTraits().menuRightPadPx : gui::MENU_ITEM_RIGHT_PAD_PX;
      // Under the skin the hovered row's caps step 3px right and stay (browser overlays.css
      // .ctx-item:hover padding 14 → 17px) instead of shaking.
      const bool hot = current.value(menu) == row.action;
      const int nudge = hot ? skinTraits().menuCurrentNudgePx : 0;
      const auto [ring, radius] = skinLook().hotKeyRing();
      row.chip->setRing(hot ? ring : QColor(), radius, skinLook().ink(SkinLookStrategy::Ink::HOT_ROW_WORDS, skinDark()));
      const int x = r.right() - MENU_RIGHT_PAD - row.chip->width() + SLACK_X + nudge;
      const int drop = skinTraits().menuKeyDropPx;
      const QPoint at(qMax(r.left(), x), r.top() + (r.height() - row.chip->height()) / 2 + drop);
      if (row.chip->pos() != at) row.chip->move(at);
    }
  }

  void MenuHotkeyChips::shakeRow(QMenu* menu, QAction* a) {
    // hovered() re-fires for the row already shaking on every mouse move, and reaches every menu in
    // the caused stack, so a SUBMENU's row arrives here for its parent too. Only this level restarts.
    if (!menu->actionGeometry(a).isValid()) return;
    QPointer<QAction>& cur = current[menu];
    if (a == cur) return;
    // No keycap shake under a skin (webcore steps), nor in the None motion mode.
    if (!support::skinTraits().hasKeycapShake || !support::skinTraits().hasMenuKeycapShake ||
        support::motionMode() == support::MotionMode::NONE) {
      cur = a;
      return place(menu);
    }
    stopShake(cur);   // the row being left settles rather than shaking on without a pointer
    cur = a;
    place(menu);
    for (auto& row : rows) {
      if (row.action != a || !row.chip) continue;
      if (!row.shake) {
        row.shake = new QVariantAnimation(this);
        row.shake->setDuration(gui::AppTooltip::SHAKE_MS);
        row.shake->setStartValue(0.0);
        row.shake->setEndValue(1.0);
        gui::TipBody* chip = row.chip;
        QObject::connect(row.shake, &QVariantAnimation::valueChanged, this,
                         [chip](const QVariant& v) { chip->setShake(v.toDouble()); });
        QObject::connect(row.shake, &QVariantAnimation::finished, this,
                         [chip] { chip->settle(); });
      }
      row.shake->stop();
      row.chip->settle();
      row.shake->setDuration(support::motionMs(gui::AppTooltip::SHAKE_MS));
      row.shake->start();
    }
  }

  void MenuHotkeyChips::stopShake(QAction* a) {
    if (!a) return;
    for (auto& row : rows) {
      if (row.action != a || !row.chip) continue;
      if (row.shake) row.shake->stop();
      row.chip->settle();
    }
  }
}  // namespace stencil::support
