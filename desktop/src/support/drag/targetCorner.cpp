#include "targetCorner.hpp"

#include <QCheckBox>
#include <QImage>
#include <QRadioButton>
#include <QRegion>
#include <QWidget>
#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double LABEL_RADIUS = 6;   // px: browser css icon/drag.css label.icon-drop-target --drop-label-radius
    // px: paint first met deeper than this is a glyph on a control with no body (the skins' deepest body stands 3 in).
    constexpr int MAX_INSET = 4;
    constexpr int CORNER_REACH = 32;   // px of the corner read: a radius under 95 at MAX_INSET meets the diagonal inside
  }

  TargetShape targetShape(QWidget* target, double fallback) {
    if (qobject_cast<QCheckBox*>(target) || qobject_cast<QRadioButton*>(target)) return {{}, LABEL_RADIUS};   // the whole label
    const qreal dpr = target->devicePixelRatioF();
    const int w = qRound(target->width() * dpr), h = qRound(target->height() * dpr);
    if (w < 1 || h < 1) return {{}, fallback};
    // Only what is read is painted, each its own small picture: the middle row and column, 3px thick so any scale
    // covers its pixel, and the corner.
    const QRect rowBox(0, std::max(0, target->height() / 2 - 1), target->width(), 3);
    const QRect colBox(std::max(0, target->width() / 2 - 1), 0, 3, target->height());
    const auto strip = [&](const QRect& box) {
      QImage img((QSizeF(box.size()) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
      img.setDevicePixelRatio(dpr);
      img.fill(Qt::transparent);
      target->render(&img, QPoint(), QRegion(box) & target->rect(), QWidget::DrawChildren);
      return img;
    };
    const QImage row = strip(rowBox), col = strip(colBox), corner = strip(QRect(0, 0, CORNER_REACH, CORNER_REACH));
    const auto inked = [](const QImage& img, int x, int y) { return img.valid(x, y) && qAlpha(img.pixel(x, y)) >= 128; };
    const int rowY = h / 2 - qRound(rowBox.top() * dpr), colX = w / 2 - qRound(colBox.left() * dpr);
    const auto across = [&](int x) { return inked(row, x, rowY); };
    const auto down = [&](int y) { return inked(col, colX, y); };
    int left = 0, right = 0, top = 0, bottom = 0, d = 0;
    while (left < w / 2 && !across(left)) ++left;
    while (top < h / 2 && !down(top)) ++top;
    if (left >= w / 2 || top >= h / 2) return {{}, fallback};
    while (right < w / 2 && !across(w - 1 - right)) ++right;
    while (bottom < h / 2 && !down(h - 1 - bottom)) ++bottom;
    if (std::max({left, top, right, bottom}) > MAX_INSET * dpr) return {{}, fallback};
    const int reach = std::min(std::min(w, h) / 2, int(CORNER_REACH * dpr));
    while (d < reach && !inked(corner, d, d)) ++d;
    // A corner of radius r inset k meets the diagonal at k + r(1 - 1/sqrt2).
    const double r = std::max(0.0, (d - (left + top) / 2.0) / (1 - M_SQRT1_2)) / dpr;
    const QMarginsF inset(left / dpr, top / dpr, right / dpr, bottom / dpr);
    const double room = std::min(target->width() - inset.left() - inset.right(), target->height() - inset.top() - inset.bottom());
    return {inset, std::min(r, std::max(0.0, room / 2))};
  }

}  // namespace stencil::support
