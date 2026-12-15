// Two windows filmed side by side for the pairing GIFs (shots.cpp, connect.cpp): each side its window with
// its own open dialog drawn where it sits, dimmed under it, and a drawn pointer on the side being worked.
#pragma once

#include "../captureStrip.hpp"

#include <QDialog>

namespace pairStrip {

  inline constexpr int GAP = 8;   // px between the two, as the browser's pair clips leave

  // The dialog `win` has up, if any: a child dialog of its own, shown.
  inline QWidget* openDialogOf(QWidget* win) {
    for (QDialog* d : win->findChildren<QDialog*>(Qt::FindDirectChildrenOnly))
      if (d->isVisible()) return d;
    return nullptr;
  }

  class Film {
   public:
    Film(QWidget* left, QWidget* right, const QString& name) : sides{left, right}, dir(framesDir() + "/" + name) {
      QDir(dir).removeRecursively();
      QDir().mkpath(dir);
    }
    void point(int side, const QPoint& global) { on = side; at = global; shown = true; }
    void press(int side, const QPoint& global) { point(side, global); ring = RING_FRAMES; }
    // The pointer on `w`'s middle, pressed there.
    void press(int side, QWidget* w) { press(side, w->mapToGlobal(w->rect().center())); }
    void frame(int times = 1) {
      for (int i = 0; i < times; ++i) {
        if (i > 0 && ring == 0) { QFile::copy(path(count), path(count + 1)); ++count; continue; }
        grabOne();
      }
    }

   private:
    QImage side(QWidget* win) {
      QImage img = grabLive(win).toImage();
      QWidget* dlg = openDialogOf(win);
      if (!dlg) return img;
      QPainter p(&img);
      p.fillRect(QRect(QPoint(), win->size()), QColor(0, 0, 0, 80));
      p.drawPixmap(dlg->geometry().topLeft() - win->geometry().topLeft(), dlg->grab());
      return img;
    }
    void grabOne() {
      QCoreApplication::processEvents();
      for (QWidget* w : sides) clearToasts(w);
      const QImage l = side(sides[0]), r = side(sides[1]);
      const qreal dpr = l.devicePixelRatio();
      QImage out(QSize(l.width() + r.width() + qRound(GAP * dpr), qMax(l.height(), r.height())),
                 QImage::Format_ARGB32_Premultiplied);
      out.setDevicePixelRatio(dpr);
      out.fill(QColor("#111111"));
      QPainter p(&out);
      const QPoint rightAt(sides[0]->width() + GAP, 0);
      p.drawImage(QPoint(), l);
      p.drawImage(rightAt, r);
      if (shown) {
        const QPointF tip = QPointF(at - sides[on]->geometry().topLeft()) + (on ? QPointF(rightAt) : QPointF());
        if (ring > 0) drawPress(p, tip, 1.0 - double(ring--) / RING_FRAMES);
        drawPointer(p, tip);
      }
      p.end();
      out.save(path(++count), "PNG");
    }
    QString path(int i) const { return QStringLiteral("%1/frame-%2.png").arg(dir).arg(i, 4, 10, QLatin1Char('0')); }
    QWidget* sides[2];
    QString dir;
    int count = 0, on = 0, ring = 0;
    QPoint at;
    bool shown = false;
  };

}  // namespace pairStrip
