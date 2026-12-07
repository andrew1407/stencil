#include "projectsRowChrome.hpp"

#include "modalChrome.hpp"
#include "../../../support/skinPrefs.hpp"
#include "../../../support/retrowave/glow.hpp"
#include "../../../support/retrowave/tokens.hpp"
#include "../../../support/skin/SkinLookStrategy.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QDate>
#include <QDateTime>
#include <QLineEdit>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <utility>

namespace stencil::gui {

  bool isNewWindowMod(Qt::KeyboardModifiers m) {
    return m.testFlag(Qt::ControlModifier) || m.testFlag(Qt::MetaModifier);
  }

  const QCursor& zoomInCursor() {
    static const QCursor cursor = [] {
      const qreal dpr = qGuiApp ? qGuiApp->devicePixelRatio() : 1.0;
      constexpr int EDGE = 22;
      QPixmap pm(qRound(EDGE * dpr), qRound(EDGE * dpr));
      pm.setDevicePixelRatio(dpr);
      pm.fill(Qt::transparent);
      QPainter p(&pm);
      p.setRenderHint(QPainter::Antialiasing);
      const QPointF lens(9, 9);
      const double r = 5.5;
      const auto pass = [&](const QColor& c, double extra) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(c, 2.0 + extra, Qt::SolidLine, Qt::RoundCap));
        p.drawEllipse(lens, r, r);
        p.drawLine(lens + QPointF(r, r) * 0.72, QPointF(19.0, 19.0));
        p.setPen(QPen(c, 1.4 + extra, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(lens - QPointF(2.6, 0), lens + QPointF(2.6, 0));
        p.drawLine(lens - QPointF(0, 2.6), lens + QPointF(0, 2.6));
      };
      pass(Qt::white, 2.2);
      pass(QColor(40, 40, 40), 0.0);
      return QCursor(pm, qRound(lens.x()), qRound(lens.y()));
    }();
    return cursor;
  }

  QString expiryText(const core::ProjectsStore& store,
                     const core::ProjectMeta& meta, long long now) {
    if (store.isExpired(meta, now)) return "EXPIRED";
    const auto at = store.expiresAt(meta);
    if (!at.has_value()) return QStringLiteral("never expires");
    const long long day = 24LL * 60 * 60 * 1000;
    long long days = (*at - now + day - 1) / day;  // ceil
    if (days < 0) days = 0;
    return days <= 1 ? QString("expires in 1 day")
                     : QString("expires in %1 days").arg(days);
  }

  QString createdText(long long createdAt) {
    if (createdAt <= 0) return QString();
    const QDate d = QDateTime::fromMSecsSinceEpoch(createdAt).date();
    return QString("Created %1").arg(QLocale().toString(d, QLocale::ShortFormat));
  }

  QString expiresText(long long expiresAt) {
    if (expiresAt <= 0) return QString();
    const QDate d = QDateTime::fromMSecsSinceEpoch(expiresAt).date();
    return QString("Expires %1").arg(QLocale().toString(d, QLocale::ShortFormat));
  }

  std::shared_ptr<core::ProjectsStore> loadedNameStore(const std::vector<Project>& projects) {
    auto store = std::make_shared<core::ProjectsStore>();
    std::vector<core::ProjectMeta> metas;
    for (const auto& p : projects) metas.push_back(p.meta);
    store->load(metas);
    return store;
  }

  std::function<void()> makeNameValidator(std::shared_ptr<core::ProjectsStore> store,
                                          QLineEdit* edit, QAbstractButton* okBtn,
                                          const QString& exceptId, const QString& current) {
    return [store = std::move(store), edit, okBtn, exceptId, current] {
      const QString name = edit->text().trimmed();
      const bool unchanged = !current.isNull() && name == current;
      const auto res = store->validateName(name.toStdString(), exceptId.toStdString());
      const bool ok = res.ok && !unchanged;
      okBtn->setEnabled(ok);
      okBtn->setCursor(ok ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
      // Live: what the key is. Rejected: why. (The tooltip's trailing "(…)" is what the
      // rich tip turns into a keycap — tipContent's key vocabulary.)
      okBtn->setToolTip(ok ? QObject::tr("Save name (Enter)")
                           : (unchanged ? QObject::tr("No change")
                                        : QString::fromStdString(res.reason)));
    };
  }

  std::optional<QString> promptValidatedName(QWidget* parent, const QString& title,
                                             const QString& initial,
                                             const QString& exceptId,
                                             const std::vector<Project>& projects) {
    PromptSpec spec;
    spec.title = title;
    spec.titleIcon = QStringLiteral("plus-circle");   // a name to collect, not a warning
    spec.message = QObject::tr("Project name:");
    spec.defaultValue = initial;
    spec.validate = [store = loadedNameStore(projects), exceptId](const QString& name) {
      const auto res = store->validateName(name.toStdString(), exceptId.toStdString());
      return res.ok ? QString() : QString::fromStdString(res.reason);
    };
    return promptModal(parent, spec);
  }

  QString pickServer(QWidget* parent, const QStringList& urls, const QString& message,
                     const QString& title, const QString& confirmLabel,
                     const QString& confirmIcon) {
    if (urls.isEmpty()) return QString();
    if (urls.size() == 1) return urls.first();
    ChooseSpec spec;
    spec.title = title;
    spec.message = message;
    spec.confirmLabel = confirmLabel;
    spec.confirmIcon = confirmIcon;
    for (const QString& u : urls) spec.options.push_back({u, u});
    return chooseModal(parent, spec).value_or(QString());
  }

  QRect kebabZone(const QRect& rowRect) {
    const int w = 50;
    return QRect(rowRect.right() - w, rowRect.top(), w, rowRect.height());
  }

  QRect kebabChip(const QRect& rowRect) {
    const QRect zone = kebabZone(rowRect);
    const QSize chip(38, 30);
    return QRect(zone.center().x() - chip.width() / 2, zone.center().y() - chip.height() / 2,
                 chip.width(), chip.height());
  }

  // The browser's .project-thumb: the picture covers a 56px cell cut to 6px corners and ringed in
  // --border-main (`edge`), so a white page still reads against a white row. `size` is the icon's px.
  QPixmap squareThumb(const QPixmap& src, int size, const QColor& edge) {
    if (src.isNull()) return src;
    const QPixmap scaled =
        src.scaled(size, size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const QPixmap crop = scaled.copy((scaled.width() - size) / 2, (scaled.height() - size) / 2, size, size);
    QPixmap out(size, size);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);
    const qreal k = size / 56.0;   // one CSS px of the 56px cell, in this pixmap
    QPainterPath cell;
    cell.addRoundedRect(QRectF(0, 0, size, size), 6 * k, 6 * k);
    p.setClipPath(cell);
    p.drawPixmap(0, 0, crop);
    p.setClipping(false);
    if (edge.isValid()) {
      p.setPen(QPen(edge, k));
      p.setBrush(Qt::NoBrush);
      p.drawRoundedRect(QRectF(k / 2, k / 2, size - k, size - k), 6 * k - k / 2, 6 * k - k / 2);
    }
    return out;
  }

  RowEdge paintSkinRowEdge(QPainter& p, const QRect& rect, RowEdge base, bool current, bool plain, const QColor& accent) {
    if (const QColor bar = support::skinLook().rowOpenBar(); bar.isValid()) {   // the sheet's rule; the open row's inset bar
      if (current) p.fillRect(QRect(rect.left() + 1, rect.top() + 1, 3, rect.height() - 2), bar);
      return plain ? RowEdge{} : base;
    }
    if (support::skinTraits().hasNeonTiles && plain) {
      const support::RetrowaveTokens& t = support::retrowaveTokensNow();
      support::paintShadows(p, rect.adjusted(1, 1, -1, -1), 8, {{(current ? 14 : 8) * t.glowBase, support::rwAlpha(t.a, current ? 0.9 : 0.35)}});
      return {support::rwAlpha(t.a, current ? 1.0 : 0.75), base.ring, current ? 2.0 : 1.0};
    }
    if (!current || !plain) return base;
    if (support::skinTraits().hasGlassChrome) {
      QColor ring = accent;
      ring.setAlpha(72);
      return {accent, ring, 2};
    }
    if (support::skinTraits().hasBevelChrome) {   // crisp, before the edge pass turns antialiasing on
      p.setPen(QPen(Qt::black, 1));
      p.drawRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5));
      p.setPen(QPen(Qt::black, 1, Qt::DotLine));
      p.drawRect(QRectF(rect).adjusted(3.5, 3.5, -3.5, -3.5));
    }
    return base;
  }
}  // namespace stencil::gui
