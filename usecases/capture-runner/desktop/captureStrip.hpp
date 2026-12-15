// The frame strips behind the desktop GIFs (captureGestures.cpp, captureEditing.cpp): numbered
// grabs of the window with any open modal and tooltip drawn where they sit and a drawn pointer (a grab carries
// no cursor), the timed frame loop of the theme clip, the picture the shots open, and a point in the canvas.
#pragma once

#include "captureShared.hpp"

#include <QElapsedTimer>
#include <QFile>
#include <QPainterPath>

#include <tuple>
#include <utility>

inline constexpr int DWELL = 10;         // frames a state is held for, at the clip's 10 fps
inline constexpr int RING_FRAMES = 4;    // a press shows as a ring that grows and fades over these

// The arrow cursor, tip at `tip`; the same shape lib/shot/pointer.mjs draws over the web apps.
inline void drawPointer(QPainter& p, const QPointF& tip) {
  QPainterPath arrow;
  arrow.moveTo(0, 0);
  arrow.lineTo(0, 22);
  arrow.lineTo(6, 16.5);
  arrow.lineTo(10, 25.5);
  arrow.lineTo(13.5, 24);
  arrow.lineTo(9.6, 15.2);
  arrow.lineTo(17.5, 15.2);
  arrow.closeSubpath();
  p.save();
  p.setRenderHint(QPainter::Antialiasing, true);
  p.translate(tip);
  p.fillPath(arrow.translated(0.6, 1.2), QColor(0, 0, 0, 90));
  p.setPen(QPen(QColor("#111111"), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.setBrush(Qt::white);
  p.drawPath(arrow);
  p.restore();
}

// The closed hand of a live drag, its middle on `at` so it covers what it carries; the same shape
// lib/shot/pointer.mjs draws while a web app's cursor is grab / grabbing.
inline void drawHand(QPainter& p, const QPointF& at) {
  QPainterPath knuckles;
  knuckles.addEllipse(QPointF(5, 15), 2, 2.6);
  for (const auto& [x, y, r] : {std::tuple{7.6, 9.0, 2.2}, {11.1, 8.4, 2.2}, {14.6, 8.6, 2.2}, {18.0, 9.6, 2.1}})
    knuckles.addEllipse(QPointF(x, y), r, r);
  QPainterPath palm;
  palm.addRoundedRect(QRectF(5.4, 9, 14.7, 12), 4, 4);
  QPainterPath rim(QPointF(5.4, 9));
  rim.lineTo(5.4, 15);
  rim.quadTo(5.4, 21, 11, 21);
  rim.lineTo(14.5, 21);
  rim.quadTo(20.1, 21, 20.1, 15);
  rim.lineTo(20.1, 9.6);
  p.save();
  p.setRenderHint(QPainter::Antialiasing, true);
  p.translate(at - QPointF(13, 13));
  p.scale(26.0 / 24, 26.0 / 24);
  p.fillPath(knuckles.united(palm).translated(0.5, 1), QColor(0, 0, 0, 90));
  const QPen ink(QColor("#111111"), 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
  p.setPen(ink);
  p.setBrush(Qt::white);
  p.drawPath(knuckles);
  p.fillPath(palm, Qt::white);
  p.setBrush(Qt::NoBrush);
  p.drawPath(rim);
  p.setPen(QPen(QColor("#111111"), 1, Qt::SolidLine, Qt::RoundCap));
  for (const auto& [x, y] : {std::pair{9.35, 9.4}, {12.85, 9.2}, {16.3, 9.6}}) p.drawLine(QPointF(x, y), QPointF(x, y + 2.2));
  p.restore();
}

// A press: a ring around the tip, `t` from 0 (just pressed) to 1 (faded out).
inline void drawPress(QPainter& p, const QPointF& tip, double t) {
  p.save();
  p.setRenderHint(QPainter::Antialiasing, true);
  p.setPen(QPen(QColor(255, 255, 255, int(240 * (1 - t))), 2.0));
  p.setBrush(Qt::NoBrush);
  p.drawEllipse(tip, 5 + 12 * t, 5 + 12 * t);
  p.restore();
}

// Numbered frames of the window as the screen shows it: a modal up is drawn where it opened.
class Strip {
 public:
  Strip(QWidget* win, const QString& name) : win(win), dir(framesDir() + "/" + name) {
    QDir(dir).removeRecursively();
    QDir().mkpath(dir);
  }
  // Where the pointer is (global), and a press there: the pointer is drawn from then on.
  void point(const QPoint& global) { at = global; shown = true; }
  void press(const QPoint& global) { point(global); ring = RING_FRAMES; }
  // A drag live from here (the hand drawn in place of the arrow) until it is let go.
  void grabbing(bool on) { hand = on; }
  void frame(int times = 1) {
    for (int i = 0; i < times; ++i) {
      // A frame with nothing moving in it is a copy, so a long dwell costs one grab.
      if (i > 0 && ring == 0) { QFile::copy(path(count), path(count + 1)); ++count; continue; }
      grabOne();
    }
  }

 private:
  void grabOne() {
    QCoreApplication::processEvents();
    QImage shot = grabLive(win).toImage();
    QPainter p(&shot);
    // A modal opened over another (a picker over its dialog) is drawn over the one under it.
    QWidget* dlg = QApplication::activeModalWidget();
    for (QWidget* top : QApplication::topLevelWidgets())
      if (top != win && top != dlg && top->isVisible() && top->isModal())
        p.drawPixmap(top->geometry().topLeft() - win->geometry().topLeft(), top->grab());
    if (dlg && dlg->isVisible())
      p.drawPixmap(dlg->geometry().topLeft() - win->geometry().topLeft(), dlg->grab());
    // A tooltip or an open list is a window of its own, which the window's grab leaves out.
    for (QWidget* top : QApplication::topLevelWidgets())
      if (top != win && top->isVisible() && (top->windowType() == Qt::ToolTip || top->windowType() == Qt::Popup))
        p.drawPixmap(top->geometry().topLeft() - win->geometry().topLeft(), top->grab());
    const QPointF tip = win->mapFromGlobal(at);
    if (ring > 0) drawPress(p, tip, 1.0 - double(ring--) / RING_FRAMES);
    if (shown && hand) drawHand(p, tip);
    else if (shown) drawPointer(p, tip);
    p.end();
    shot.save(path(++count), "PNG");
  }
  QString path(int i) const { return QStringLiteral("%1/frame-%2.png").arg(dir).arg(i, 4, 10, QLatin1Char('0')); }
  QWidget* win;
  QString dir;
  int count = 0;
  QPoint at;
  bool shown = false;
  bool hand = false;
  int ring = 0;
};

// PNG frames every `everyMs` for `ms`, for the GIF the Node driver assembles. With `press` (a global
// point), the first frame shows the pointer resting there, then `act` runs as a click on it would.
inline void film(const QString& name, QWidget* w, int ms, int everyMs, const QPoint& press = QPoint(),
                 const std::function<void()>& act = {}) {
  const QString dir = framesDir() + "/" + name;
  QDir(dir).removeRecursively();
  QDir().mkpath(dir);
  const auto shoot = [&](int i, int ringFrame) {
    QImage shot = grabLive(w).toImage();
    if (!press.isNull()) {
      QPainter p(&shot);
      const QPointF tip = w->mapFromGlobal(press);
      if (ringFrame >= 0 && ringFrame < RING_FRAMES) drawPress(p, tip, double(ringFrame) / RING_FRAMES);
      drawPointer(p, tip);
    }
    shot.save(QStringLiteral("%1/frame-%2.png").arg(dir).arg(i, 4, 10, QLatin1Char('0')), "PNG");
  };
  int first = 1;
  if (act) {
    shoot(first++, -1);
    act();
  }
  QElapsedTimer t;
  t.start();
  for (int i = first; t.elapsed() < ms; ++i) {
    if (w->findChild<QTimer*>(QStringLiteral("toastLife"))) clearToasts(w);   // a "Saved" is not the subject
    shoot(i, i - first);
    // A grab can outlast a frame: the animation's timers still need the loop every time.
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    const qint64 due = qint64(i - first + 1) * everyMs;
    while (t.elapsed() < due) QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
  }
  std::printf("  %s/ (frames)\n", qPrintable(name));
}

// The landscape Siamese every picture shot opens (pictureFile()); a plain page, said so, when it is missing.
inline QImage subject() {
  QImage cat(pictureFile());
  if (cat.isNull()) {
    std::printf("  (no picture at %s: a plain page instead)\n", qPrintable(pictureFile()));
    cat = QImage(960, 679, QImage::Format_RGB32);
    cat.fill(QColor("#dde3ea"));
  }
  return cat;
}

// Lines that trace the Siamese, in its 960x679 pixels: the left ear yellow and solid, the jaw light green and dashed.
inline stencil::core::Lines catLines() {
  return {line({{300, 250}, {330, 70}, {420, 175}}, "#facc15", 4, "solid"),
          line({{250, 360}, {316, 492}, {480, 540}, {644, 492}, {710, 360}}, "#4ade80", 3, "dashed")};
}

inline QPoint inCanvas(QWidget* scroll, double fx, double fy) {
  return scroll->mapToGlobal(QPoint(int(scroll->width() * fx), int(scroll->height() * fy)));
}
