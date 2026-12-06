#pragma once
// The reply-picture suite's ground (llm-chat.md §14): pictures as a provider sends them, and the assistant
// card's menu opened by a right-click, read as rows, picked or drawn over the dock.
#include "chatTurnsGui.hpp"

#include <QBuffer>
#include <QMenu>
#include <QPainter>
#include <functional>

namespace stencil::guitest {

  inline QString pngBase64(const QImage& img) {
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return QString::fromLatin1(bytes.toBase64());
  }

  inline QString pngBase64(int w, int h, Qt::GlobalColor color) {
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(color);
    return pngBase64(img);
  }

  // A dusk sky, sun and hills: a skin's shot shows a real picture's tones under the bubble's frame.
  inline QString sunsetBase64(int w, int h) {
    QImage img(w, h, QImage::Format_RGB32);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient sky(0, 0, 0, h);
    sky.setColorAt(0, QColor(46, 34, 102));
    sky.setColorAt(0.6, QColor(236, 116, 64));
    sky.setColorAt(1, QColor(252, 204, 96));
    p.fillRect(img.rect(), sky);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 232, 128));
    p.drawEllipse(QPointF(w * 0.62, h * 0.66), h * 0.16, h * 0.16);
    p.setBrush(QColor(34, 26, 54));
    p.drawPolygon(QPolygonF{QPointF(0, h), QPointF(0, h * 0.8), QPointF(w * 0.3, h * 0.66), QPointF(w * 0.55, h * 0.84),
                            QPointF(w * 0.8, h * 0.7), QPointF(w, h * 0.8), QPointF(w, h)});
    return pngBase64(img);
  }

  // ollama's shape: the plan text and message.images, one entry no picture at all (dropped on the wire).
  inline QByteArray picturedReply(const QString& content, const QStringList& images) {
    QJsonArray list;
    for (const QString& i : images) list << i;
    return QJsonDocument(QJsonObject{{"message", QJsonObject{{"content", content}, {"images", list}}}})
        .toJson(QJsonDocument::Compact);
  }

  // Right-clicks `at` on the card and hands the menu it opens to `use`, then closes it.
  inline void withCardMenu(QWidget* card, QWidget* at, const std::function<void(QMenu*)>& use) {
    bool done = false;
    QTimer::singleShot(0, [&done, &use] {
      for (int i = 0; i < 100; ++i) {
        if (auto* m = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
          use(m);
          m->close();
          done = true;
          return;
        }
        QTest::qWait(5);
      }
    });
    const QPoint pos = at->rect().center();
    QContextMenuEvent ev(QContextMenuEvent::Mouse, at->mapTo(card, pos), at->mapToGlobal(pos));
    QApplication::sendEvent(card, &ev);
    settle([&done] { return done; }, 20);
  }

  // The top-level rows of the card's menu, as a right-click on `at` opens it.
  inline QStringList menuRows(QWidget* card, QWidget* at) {
    QStringList names;
    withCardMenu(card, at, [&names](QMenu* m) {
      for (QAction* a : m->actions()) names << (a->isSeparator() ? QStringLiteral("—") : a->text());
    });
    return names;
  }

  // Picks the card menu's top-level row named `text`, as a click would; false when the menu has none.
  inline bool pickCardRow(QWidget* card, QWidget* at, const QString& text) {
    bool found = false;
    withCardMenu(card, at, [&](QMenu* m) {
      for (QAction* a : m->actions())
        if (a->text() == text) {
          found = true;
          m->setActiveAction(a);
          QTest::keyClick(m, Qt::Key_Return);
          return;
        }
    });
    return found;
  }

  // The ink a menu row's glyph is drawn in: its most opaque pixel.
  inline QColor glyphInk(const QIcon& icon) {
    const QImage img = icon.pixmap(16, 16).toImage().convertToFormat(QImage::Format_ARGB32);
    QColor best(Qt::transparent);
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (img.pixelColor(x, y).alpha() > best.alpha()) best = img.pixelColor(x, y);
    return best.toRgb();
  }

  // The dock with the card's menu open on `at`, the menu drawn beside it at the height it opened, so neither hides
  // the other.
  inline QImage dockWithMenu(QWidget* dock, QWidget* card, QWidget* at) {
    const QPixmap base = dock->grab();
    QImage out;
    withCardMenu(card, at, [&](QMenu* m) {
      const QPixmap menu = m->grab();
      const QPoint at0(base.width() + 8, (m->pos() - dock->mapToGlobal(QPoint())).y());
      const QRect all = QRect(QPoint(), base.size()).united(QRect(at0, menu.size()));
      out = QImage(all.size(), QImage::Format_ARGB32);
      out.fill(Qt::transparent);
      QPainter p(&out);
      p.drawPixmap(-all.topLeft(), base);
      p.drawPixmap(at0 - all.topLeft(), menu);
    });
    return out;
  }

}  // namespace stencil::guitest
