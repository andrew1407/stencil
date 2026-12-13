// A drag's end as fullscreen needs it (support/drag/iconDrag) and the ghost's shining rim
// (dragOverlays): afterIconDrag waits for the drop; a source hidden mid-drag (a folding fullscreen
// row) still drops where it is released, and one destroyed mid-drag ends the drag.
#include "iconDragParts.hpp"
#include "dragOverlays.hpp"

#include <QTest>

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  QWidget window;
  window.resize(400, 300);
  window.show();
  for (const bool still : {true, false})
    check(ghostShine(0, still) >= 0 && ghostShine(700, still) <= 1, "the ghost's rim breathes inside 0..1");
  check(ghostShine(0, true) == 1 && ghostShine(0, false) == 0 && ghostShine(700, false) == 1,
        "…from dim to full over a beat, and held full when motion is reduced");

  auto* button = new QPushButton(QStringLiteral("Zoom"), &window);
  button->setGeometry(20, 20, 60, 28);
  button->show();
  QStringList log;
  IconDragHooks hooks;
  hooks.drop = [&](const IconDragPoint&) { log << QStringLiteral("drop"); };
  installIconDrag(button, hooks);
  const QPoint in(30, 14), away = button->mapFrom(&window, QPoint(260, 200));
  afterIconDrag([&] { log << QStringLiteral("idle"); });
  check(log == QStringList{QStringLiteral("idle")} && !anyIconDragActive(), "with no drag it runs at once");
  log.clear();
  press(button, in);
  drag(button, away);
  check(anyIconDragActive(), "a live drag is seen app-wide");
  afterIconDrag([&] { log << QStringLiteral("after"); });
  button->hide();
  mouse(&window, QEvent::MouseButtonRelease, QPoint(260, 200), Qt::NoButton);
  check(log.isEmpty(), "…what waits on it waits for the drop");
  app.processEvents();
  app.processEvents();
  check(log == (QStringList{QStringLiteral("drop"), QStringLiteral("after")}),
        "a source hidden mid-drag still drops where released, then the waiting work runs");
  check(!anyIconDragActive() && !iconDragActive(button), "…and the drag is over");

  // A target re-marked on every move (as the toolbar's drags do) keeps its place under the ghost: no repaint a move.
  {
    struct Paints : QObject {
      int seen = 0;
      bool eventFilter(QObject*, QEvent* e) override { seen += e->type() == QEvent::Paint; return false; }
    } paints;
    auto* source = new QPushButton(QStringLiteral("Tint"), &window);
    source->setGeometry(20, 120, 60, 28);
    source->show();
    button->show();
    IconDragHooks marking;
    marking.move = [&](const IconDragPoint&) { markDropTarget(button, true); };
    installIconDrag(source, marking);
    press(source, in);
    for (const int x : {190, 200}) {   // the second move lifts the glow over the source's mark, once
      drag(source, source->mapFrom(&window, QPoint(x, 200)));
      app.processEvents();
    }
    QWidget* glow = window.findChild<QWidget*>(QLatin1String(DROP_GLOW_NAME));
    check(glow && glow != window.children().last(), "a lit target's glow stands under the drag's ghost");
    if (glow) glow->installEventFilter(&paints);
    for (int i = 1; i <= 12; ++i) {
      drag(source, source->mapFrom(&window, QPoint(200 + 6 * i, 200)));
      app.processEvents();
    }
    check(glow && paints.seen == 0, "…and twelve moves away from it repaint it not once");
    markDropTarget(button, false);
    mouse(source, QEvent::MouseButtonRelease, source->mapFrom(&window, QPoint(272, 200)), Qt::NoButton);
    app.processEvents();
    app.processEvents();
    delete source;
    button->hide();
  }

  // A source destroyed mid-drag (its row rebuilt under the pointer) takes its drag with it.
  log.clear();
  const qsizetype widgetsBefore = window.findChildren<QWidget*>().size();
  auto* doomed = new QPushButton(QStringLiteral("Fit"), &window);
  doomed->setGeometry(100, 20, 60, 28);
  doomed->show();
  button->show();
  IconDragHooks lighting;
  lighting.start = [&](const QPoint&, const QPoint&) { markDropTarget(button, true); return true; };
  installIconDrag(doomed, lighting);
  press(doomed, in);
  drag(doomed, doomed->mapFrom(&window, QPoint(260, 200)));
  afterIconDrag([&] { log << QStringLiteral("after"); });
  delete doomed;
  app.processEvents();
  check(window.findChildren<QWidget*>().size() == widgetsBefore,
        "a source deleted mid-drag leaves no ghost or source mark behind");
  check(!window.findChild<QWidget*>(QLatin1String(DROP_GLOW_NAME)) && !button->property(DROP_TARGET_PROPERTY).toBool(),
        "…nor the target it lit, which no drop or cancel hook is left to put out");
  check(!anyIconDragActive() && log == QStringList{QStringLiteral("after")},
        "…and the drag ends, so the work waiting on it runs");

  return failures ? 1 : 0;
}
