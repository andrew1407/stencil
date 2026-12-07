#pragma once
// Transition's panel fold: the open card's picture riding the dock's moving edge, cut at where the card stood,
// over the dock narrowing (or widening) beneath it. Browser twin: ui/panel/coordFold.js slideCard.
#include <QPainter>
#include <QPixmap>
#include <QWidget>

#include <utility>

namespace stencil::gui {

  class CardSlide final : public QWidget {
   public:
    CardSlide(QWidget* host, QPixmap shot, QRect card) : QWidget(host), shot(std::move(shot)), card(card) {
      setAttribute(Qt::WA_TransparentForMouseEvents);
      setAttribute(Qt::WA_NoSystemBackground);
    }
    // The picture's left edge at `left`, host coords; only what falls inside the card's own box shows.
    void ride(int left) {
      const QRect seen = QRect(left, card.top(), card.width(), card.height()).intersected(card);
      if (seen.isEmpty()) { setVisible(false); return; }
      offset = left - seen.left();
      setGeometry(seen);
      setVisible(true);
      raise();
      update();
    }

   protected:
    void paintEvent(QPaintEvent*) override { QPainter(this).drawPixmap(offset, 0, shot); }

   private:
    QPixmap shot;
    QRect card;
    int offset = 0;
  };

}  // namespace stencil::gui
