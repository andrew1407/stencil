#include "rowGlow.hpp"
#include "../ground.hpp"
#include "../../LruCache.hpp"

#include <QAbstractItemView>
#include <QCursor>
#include <QListView>
#include <QMenu>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QStyleOption>
#include <algorithm>
#include <cstdlib>
#include <functional>

namespace stencil::support {

  namespace {
    // The options a menu or a list paints a row with: theirs, protected, read as they would.
    struct MenuOptions : QMenu {
      using QMenu::initStyleOption;
    };
    struct ListOptions : QListView {
      using QListView::initViewItemOption;
    };
    // A row's words and icon as the style lays them, without a delegate's passing sheen (frozen into the cache).
    struct RowOptions : QStyledItemDelegate {
      using QStyledItemDelegate::initStyleOption;
    };

    gui::LruCache<size_t, QImage>& inks() {
      static gui::LruCache<size_t, QImage> cache(96);
      return cache;
    }
    gui::LruCache<size_t, QPixmap>& halos() {   // a row's light with its own ink cut out
      static gui::LruCache<size_t, QPixmap> cache(96);
      return cache;
    }

    using RowPaint = std::function<void(QPainter&)>;

    QImage rendered(const QSize& size, qreal dpr, const RowPaint& paint) {
      QImage img(size * dpr, QImage::Format_ARGB32_Premultiplied);
      img.setDevicePixelRatio(dpr);
      img.fill(Qt::transparent);
      QPainter q(&img);
      q.setRenderHint(QPainter::Antialiasing);
      paint(q);
      return img;
    }

    // What the words and glyphs add to the bare row: their pixels, the row's ground left out (×3 lifts a thin stem), the
    // glow's ink and the cut that keeps the light off them.
    QImage inkOf(const QImage& bare, QImage worded) {
      for (int y = 0; y < worded.height(); ++y) {
        const auto* b = reinterpret_cast<const QRgb*>(bare.constScanLine(y));
        auto* w = reinterpret_cast<QRgb*>(worded.scanLine(y));
        for (int x = 0; x < worded.width(); ++x) {
          const int d = std::max({std::abs(qRed(w[x]) - qRed(b[x])), std::abs(qGreen(w[x]) - qGreen(b[x])),
                                  std::abs(qBlue(w[x]) - qBlue(b[x])), std::abs(qAlpha(w[x]) - qAlpha(b[x]))});
          const int a = std::min(255, d * 3);
          w[x] = qRgba(qRed(w[x]) * a / 255, qGreen(w[x]) * a / 255, qBlue(w[x]) * a / 255, qAlpha(w[x]) * a / 255);
        }
      }
      return worded;
    }

    void paintRow(QPainter& p, const QRect& row, size_t look, RwRowState state, const RetrowaveTokens& t,
                  const RowPaint& bare, const RowPaint& worded) {
      if (row.width() < 4 || row.height() < 4) return;
      const qreal dpr = std::max<qreal>(1, p.device() ? p.device()->devicePixelRatio() : 1);
      const size_t key = qHashMulti(look, row.width(), row.height(), dpr, t.a.rgba(), t.b.rgba(), t.glowBase);
      const QImage* ink = inks().find(key);
      if (!ink) ink = &inks().insert(key, inkOf(rendered(row.size(), dpr, bare), rendered(row.size(), dpr, worded)));
      const QImage words = *ink;   // a later insert may evict what `ink` points at
      const QVector<RwShadow> layers = rwRowGlow(state, t);
      int pad = 0;
      for (const RwShadow& s : layers) pad = std::max(pad, rwReach(s.blur));
      const auto tinted = [&words](QPainter& q, const QColor& c, const QPoint& at) {
        QImage tint(words.size(), QImage::Format_ARGB32_Premultiplied);
        tint.setDevicePixelRatio(words.devicePixelRatio());
        tint.fill(c);
        QPainter tp(&tint);
        tp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        tp.drawImage(0, 0, words);
        tp.end();
        q.drawImage(at, tint);
      };
      const size_t haloKey = qHashMulti(key, static_cast<int>(state));
      const QPixmap* halo = halos().find(haloKey);
      if (!halo) {
        QPixmap glow = rwInkGlow(key, row.size(), pad, dpr, layers,
                                 [&](QPainter& q, const QColor& c) { tinted(q, c, QPoint(pad, pad)); }, false);
        QPainter cut(&glow);   // the words stay the row's own crisp ink: their light only round them
        cut.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        cut.drawImage(QPoint(pad, pad), words);
        cut.end();
        halo = &halos().insert(haloKey, glow);
      }
      p.drawPixmap(row.topLeft() - QPoint(pad, pad), *halo);
    }

    void menuRows(QPainter& p, QMenu* menu, const RetrowaveTokens& t) {
      for (QAction* a : menu->actions()) {
        if (!a->isVisible() || a->isSeparator() || !a->isEnabled()) continue;
        const QRect row = menu->actionGeometry(a);
        QStyleOptionMenuItem opt;
        static_cast<const MenuOptions*>(menu)->initStyleOption(&opt, a);
        opt.rect = QRect(QPoint(0, 0), row.size());
        QStyleOptionMenuItem none = opt;
        none.text.clear();
        none.icon = QIcon();
        none.checked = false;
        const RwRowState state = a == menu->activeAction() ? RwRowState::HOVER : RwRowState::REST;
        const size_t look = qHashMulti(0, opt.text, opt.icon.cacheKey(), opt.checked, static_cast<int>(opt.checkType), static_cast<int>(state), opt.font);
        paintRow(p, row, look, state, t,
                 [&](QPainter& q) { menu->style()->drawControl(QStyle::CE_MenuItem, &none, &q, menu); },
                 [&](QPainter& q) { menu->style()->drawControl(QStyle::CE_MenuItem, &opt, &q, menu); });
      }
    }

    void listRows(QPainter& p, QListView* view, const RetrowaveTokens& t) {
      const QAbstractItemModel* model = view->model();
      if (!model) return;
      auto* rows = static_cast<RowOptions*>(view->findChild<QStyledItemDelegate*>(QStringLiteral("rwRowOptions"),
                                                                                   Qt::FindDirectChildrenOnly));
      if (!rows) {
        rows = new RowOptions;
        rows->setObjectName(QStringLiteral("rwRowOptions"));
        rows->setParent(view);
      }
      const QModelIndex hovered = view->viewport()->underMouse()
          ? view->indexAt(view->viewport()->mapFromGlobal(QCursor::pos())) : QModelIndex();
      for (int r = 0; r < model->rowCount(view->rootIndex()); ++r) {
        const QModelIndex idx = model->index(r, view->modelColumn(), view->rootIndex());
        const QRect row = view->visualRect(idx);
        if (view->isRowHidden(r) || !row.intersects(view->viewport()->rect())) continue;
        QStyleOptionViewItem opt;
        static_cast<const ListOptions*>(view)->initViewItemOption(&opt);
        rows->initStyleOption(&opt, idx);
        opt.rect = QRect(QPoint(0, 0), row.size());
        const bool chosen = view->selectionModel() && view->selectionModel()->isSelected(idx);
        opt.state.setFlag(QStyle::State_Selected, chosen);
        opt.state.setFlag(QStyle::State_MouseOver, idx == hovered);
        const RwRowState state = idx == hovered ? RwRowState::HOVER : chosen ? RwRowState::CHOSEN : RwRowState::REST;
        if (chosen) {   // glow.css: the chosen row's 3px lit bar and its inset light, hovered or not
          paintShadows(p, row, 6, {{10, rwAlpha(t.b, 0.45), true}});
          p.fillRect(QRect(row.left() + 1, row.top() + 1, 3, row.height() - 2), t.d);
        }
        const size_t look = qHashMulti(1, idx.data().toString(), idx.data(Qt::DecorationRole).toString(), static_cast<int>(state), opt.font);
        QStyleOptionViewItem none = opt;
        none.text.clear();
        none.icon = QIcon();
        none.features &= ~(QStyleOptionViewItem::HasDisplay | QStyleOptionViewItem::HasDecoration);
        paintRow(p, row, look, state, t,
                 [&](QPainter& q) { view->style()->drawControl(QStyle::CE_ItemViewItem, &none, &q, view); },
                 [&](QPainter& q) { view->style()->drawControl(QStyle::CE_ItemViewItem, &opt, &q, view); });
      }
    }
  }  // namespace

  QVector<RwShadow> rwRowGlow(RwRowState state, const RetrowaveTokens& t) {
    const bool day = t.glowBase < 1;
    const double k = rwGlowK(t, 1);
    switch (state) {
      case RwRowState::HOVER:
        return day ? QVector<RwShadow>{{1, rwAlpha(t.a, 0.35)}} : QVector<RwShadow>{{3, t.a}, {10 * k, t.a}};
      case RwRowState::CHOSEN:
        return day ? QVector<RwShadow>{{1, rwAlpha(t.b, 0.6)}} : QVector<RwShadow>{{3, t.b}, {10 * k, t.b}};
      case RwRowState::REST: break;
    }
    return {{6 * k, rwAlpha(t.a, 0.65)}};
  }

  void paintRowGlows(QPainter& p, QWidget* w, const RetrowaveTokens& t) {
    p.save();
    if (auto* menu = qobject_cast<QMenu*>(w)) menuRows(p, menu, t);
    else if (rwIsRowList(w)) listRows(p, static_cast<QListView*>(w->parentWidget()), t);
    p.restore();
  }

  int rwRowInkCacheSize() { return std::max(inks().size(), halos().size()); }

}  // namespace stencil::support
