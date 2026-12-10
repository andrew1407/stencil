// The driver on a live control: reduced motion wins, a settle converges, a hold holds until the
// pointer leaves, the opt-out is honoured and a greyed control holds still. Then the idle card.
#include "iconMotionParts.hpp"

#include <QMenu>
#include <QMouseEvent>
#include "iconMotionPainted.hpp"

void driverOnALiveButton() {
  installIconMotion();
  {
    auto* btn = new QToolButton;
    btn->setIconSize(QSize(18, 18));
    btn->resize(28, 28);
    btn->show();

    // Reduced motion: the preference wins, and the glyph stays in its rest pose.
    qputenv("STENCIL_NO_ANIM", "1");
    btn->setIcon(themedIcon(QStringLiteral("plus"), QColor(Qt::black), 18, 1.0));
    const qint64 restKey = btn->icon().cacheKey();
    hover(btn, true);
    pumpFor(60);
    check(btn->icon().cacheKey() == restKey, "reduced motion runs no icon motion at all");
    hover(btn, false);
    qunsetenv("STENCIL_NO_ANIM");

    // A settle plays and comes back on its own.
    btn->setIcon(themedIcon(QStringLiteral("plus"), QColor(Qt::black), 18, 1.0));
    const QSize box = btn->sizeHint();
    hover(btn, true);
    check(pumpUntil([&] { return btn->icon().cacheKey() != restKey; }, 500),
          "a hover starts the motion");
    check(btn->sizeHint() == box, "…without resizing the control");
    check(pumpUntil([&] { return btn->icon().cacheKey() == restKey; }, 2000),
          "…and the settle converges back on the rest glyph");
    hover(btn, false);

    // A hold holds while the pointer rests, and eases back when it leaves.
    btn->setIcon(themedIcon(QStringLiteral("trash"), QColor(Qt::black), 18, 1.0));
    const qint64 trashKey = btn->icon().cacheKey();
    hover(btn, true);
    check(pumpUntil([&] { return btn->icon().cacheKey() != trashKey; }, 500),
          "a hold motion moves on hover");
    pumpFor(350);
    check(btn->icon().cacheKey() != trashKey, "…and stays put while hovered");
    hover(btn, false);
    check(pumpUntil([&] { return btn->icon().cacheKey() == trashKey; }, 2000),
          "…then eases back on leave");

    // The opt-out (a fold chevron, whose angle is state) is honoured.
    btn->setProperty(NO_ICON_MOTION_PROPERTY, true);
    btn->setIcon(themedIcon(QStringLiteral("chevron-up"), QColor(Qt::black), 18, 1.0));
    const qint64 chevKey = btn->icon().cacheKey();
    hover(btn, true);
    pumpFor(80);
    check(btn->icon().cacheKey() == chevKey, "an opted-out control keeps its glyph still");
    hover(btn, false);
    btn->setProperty(NO_ICON_MOTION_PROPERTY, false);

    // A DISABLED control holds still (iconMotion.json trigger.disabled): Enter/Leave still reach it for its
    // tooltip's reason, but its glyph mimes no act it cannot do (user report).
    btn->setEnabled(false);
    btn->setIcon(themedIcon(QStringLiteral("plus"), QColor(Qt::black), 18, 1.0));
    const qint64 plusKey = btn->icon().cacheKey();
    hover(btn, true);
    pumpFor(250);
    check(btn->icon().cacheKey() == plusKey, "a greyed control keeps its rest glyph under the pointer");
    hover(btn, false);

    // Greyed while a held pose stands (a click that disables its own button): the pose is re-inked.
    btn->setEnabled(true);
    btn->setIcon(themedIcon(QStringLiteral("chevron-down"), QColor(Qt::black), 18, 1.0));
    hover(btn, true);
    check(pumpUntil([&] { return icm::runnerOf(btn) && !icm::runnerOf(btn)->running() && icm::runnerOf(btn)->elapsedMs() > 0; }, 2000),
          "a hold glyph settles into its pose");
    btn->setEnabled(false);
    check(!btn->icon().availableSizes(QIcon::Disabled).isEmpty(), "…greyed under it, the pose wears a greyed variant");
    hover(btn, false);
    pumpFor(300);

    // A greyed control mimes no act it cannot do: hovered, its glyph holds still (iconMotion.json trigger.disabled).
    btn->setIcon(themedIcon(QStringLiteral("check"), QColor(Qt::black), 18, 1.0));
    const qint64 btKey = btn->icon().cacheKey();
    hover(btn, true);
    pumpFor(250);
    check(btn->icon().cacheKey() == btKey, "a disabled tick holds its glyph still");
    hover(btn, false);
    btn->setEnabled(true);
    hover(btn, true);
    check(pumpUntil([&] { return btn->icon().cacheKey() != btKey; }, 1000),
          "…and an enabled one draws itself");
    check(pumpUntil([&] { return btn->icon().cacheKey() == btKey; }, 2000), "…then rests again");
    hover(btn, false);
    delete btn;
  }
}

// A menu row and a toolbar tile share one action: the row's posed frames (the menu's ink) never reach the tile's glyph.
void menuRowLeavesItsTileAlone() {
  QWidget host;
  auto* act = new QAction(QStringLiteral("Copy"), &host);
  act->setIcon(themedIcon(QStringLiteral("trash"), QColor(Qt::black), 18, 1.0));
  auto* tile = new QToolButton(&host);
  tile->setDefaultAction(act);
  tile->setIcon(themedIcon(QStringLiteral("trash"), QColor(Qt::white), 18, 1.0));
  const qint64 own = tile->icon().cacheKey();
  QMenu menu;
  menu.addAction(act);
  menu.popup(QPoint(0, 0));
  pumpFor(20);
  const qint64 rest = act->icon().cacheKey();
  QMouseEvent move(QEvent::MouseMove, QPointF(menu.actionGeometry(act).center()), QCursor::pos(), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
  QApplication::sendEvent(&menu, &move);
  check(pumpUntil([&] { return act->icon().cacheKey() != rest; }, 500), "a hovered menu row's glyph moves");
  check(tile->icon().cacheKey() == own, "…and the toolbar tile on its action keeps its own glyph");
  act->setToolTip(QStringLiteral("Copy now"));   // the action changes mid-pose: Qt hands the tile its posed frame
  check(tile->icon().cacheKey() == own, "…through another change to the action mid-pose");
  QEvent leave(QEvent::Leave);
  QApplication::sendEvent(&menu, &leave);
  pumpFor(600);
  menu.hide();
  pumpFor(20);
  check(tile->icon().cacheKey() == own, "…through the row's ease back and the menu closing");
}

void idleCardGlyph() {
  {
    const IconMotionSpec* image = iconMotionFor(QStringLiteral("image"));
    check(image != nullptr, "the canon carries an `image` entry");
    if (image) {
      check(!image->hold, "…as a settle, which is what the card plays once per hover");
      const IconMotionPart* ridge = nullptr;
      const IconMotionPart* orb = nullptr;
      for (const IconMotionPart& part : image->parts) {
        if (part.hook == QLatin1String("ic-ridge")) ridge = &part;
        if (part.hook == QLatin1String("ic-orb")) orb = &part;
      }
      check(ridge && orb, "…with the ridge and the sun as its two parts");
      if (ridge && orb) {
        check(qFuzzyCompare(ridge->durationMs + 1, IDLE_GLYPH_RIDGE_MS + 1), "ridge duration");
        check(qFuzzyCompare(ridge->dashArray + 1, IDLE_GLYPH_RIDGE_LEN + 1), "ridge dash length");
        check(qFuzzyCompare(orb->durationMs + 1, IDLE_GLYPH_ORB_MS + 1), "sun duration");
        check(qFuzzyCompare(orb->delayMs + 1, IDLE_GLYPH_ORB_DELAY_MS + 1), "sun delay");
        check(orb->keys.size() == 3, "the sun's three keyframes");
        if (orb->keys.size() == 3) {
          check(qFuzzyCompare(orb->keys.first().pose.ty + 1, IDLE_GLYPH_ORB_DROP + 1),
                "…the height it drops from");
          check(qFuzzyCompare(orb->keys.at(1).pose.ty + 1, IDLE_GLYPH_ORB_OVERSHOOT + 1),
                "…and the overshoot it lands through");
          check(qFuzzyCompare(orb->keys.at(1).at + 1, 70.0 + 1), "…at 70% of the play");
          check(qFuzzyCompare(orb->keys.last().pose.ty + 1, 1.0), "…ending where it rests");
        }
        check(qFuzzyCompare(image->totalMs + 1, IDLE_GLYPH_PLAY_MS + 1),
              "the card's play is the whole entry's");
      }
    }
  }
}

// A painted tab's glyph mimes on hover like a button's, and a greyed Select all's tick holds still.
void paintedTabGlyph() {
  QWidget host;
  auto* motion = new PaintedIconMotion(&host);
  motion->hover(0, QStringLiteral("gear"), true);
  check(pumpUntil([&] { return motion->posed(0); }, 1000), "a hovered tab's gear turns");
  const QImage rest = themedIcon(QStringLiteral("gear"), Qt::black, 18).pixmap(18, 18).toImage();
  check(motion->pixmap(0, QStringLiteral("gear"), Qt::black, 18).toImage() != rest, "…drawn posed");
  motion->hover(-1, QString(), true);
  check(pumpUntil([&] { return !motion->posed(0); }, 2000), "…and eases back off the tab");
  motion->hover(1, QStringLiteral("check"), false);
  pumpFor(250);
  check(!motion->posed(1), "a greyed tab's glyph holds still");
  motion->hover(-1, QString(), true);
  motion->hover(1, QStringLiteral("check"), true);
  check(pumpUntil([&] { return motion->posed(1); }, 1000), "…an enabled one draws itself");
}
