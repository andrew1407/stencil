#pragma once

// The projects dialog's row furniture: declarations only.

#include "fileStore.hpp"
#include "ProjectsStore.hpp"
#include "projectSort.hpp"

#include <QColor>
#include <QCursor>
#include <QPixmap>
#include <QRect>
#include <QString>
#include <QStringList>
#include <Qt>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class QAbstractButton;
class QLineEdit;
class QFont;
class QPainter;
class QPalette;
class QWidget;

namespace stencil::gui {

  // Browser PREVIEW_ZOOM (1.67) × its 160px thumbnails, so the popped preview matches.
  inline constexpr int HOVER_PREVIEW_PX = 178;
  inline constexpr int HOVER_PREVIEW_ALT_PX = 324;
  // On the SHARED floating-tip clock (dustTunings.hpp TIP_DUST_*/DUST_HOLD/DUST_HAND_OVER_MS).
  inline constexpr int HOVER_FADE_MS = 90;

  // Per-session, deliberately NOT persisted (the browser modal's sessionStorage).
  inline QString g_projectsSortMode = PROJECT_SORT_DEFAULT;
  inline QStringList g_projectsManualOrder;

  // Browser projectsModal.js menuBtn.title.
  inline const QString KEBAB_TIP = QStringLiteral("More actions");

  // Parsed once — paintRow runs per row per frame.
  inline const QColor GOLD_EDGE("#d4a017");
  inline const QColor BRONZE_EDGE("#c1783c");
  inline const QColor GREY_ORIGIN("#9aa4b2");
  // A project with no colour of its own (browser projectColorButton.js UNSET_NAME_COLOR).
  inline const QColor UNSET_NAME_GREY("#80868f");

  // UserRole+7: the removal scatter is playing; the delegate paints NOTHING (the overlay animates a snapshot).
  inline constexpr int DOOMED_ROLE = Qt::UserRole + 7;
  // UserRole+8: the project open in THIS editor (browser "(Current)"); the accent comes from the palette's Highlight/Link.
  inline constexpr int ACTIVE_ROLE = Qt::UserRole + 8;
  // UserRole+10: the muted meta line under the bold name.
  inline constexpr int META_ROLE = Qt::UserRole + 10;
  // UserRole+11: the synthetic "Temporary (unsaved)" row (browser `project-temp`); its UserRole stays null.
  inline constexpr int TEMP_ROLE = Qt::UserRole + 11;
  // UserRole+12: a paired host's project — its badge ("Host · name"), drawn with two thin gold lines.
  inline constexpr int PAIRED_ROLE = Qt::UserRole + 12;
  // The inline rename box's property: its row's "server|id" key, then its top below the row's (px).
  inline constexpr const char* RENAME_ROW_KEY = "renameRowKey";

  // Qt maps macOS ⌘ to ControlModifier; Meta is accepted too for a remapped keyboard.
  bool isNewWindowMod(Qt::KeyboardModifiers m);

  // Qt ships no stock magnifier cursor (browser cursor:zoom-in); built once, after QGuiApplication exists.
  const QCursor& zoomInCursor();

  // Browser expiryLabel(): "EXPIRED", "expires in 1 day", "expires in N days", "never expires".
  QString expiryText(const core::ProjectsStore& store,
                     const core::ProjectMeta& meta, long long now);

  QString createdText(long long createdAt);

  // Epoch ms; empty when 0 (keep forever). Local rows use expiryText() instead.
  QString expiresText(long long expiresAt);

  std::shared_ptr<core::ProjectsStore> loadedNameStore(const std::vector<Project>& projects);

  // Browser utils.js wireNameEditor: ✓ only for a valid name, tooltip only when rejected; `current`
  // deadens ✓ with "No change". The cursor follows the state — QSS has no `:disabled { cursor }`.
  std::function<void()> makeNameValidator(std::shared_ptr<core::ProjectsStore> store,
                                          QLineEdit* edit, QAbstractButton* okBtn,
                                          const QString& exceptId,
                                          const QString& current = QString());

  // Save enabled only when trimmed, non-empty, ≤80 chars and unique (excluding `exceptId`); nullopt on cancel.
  std::optional<QString> promptValidatedName(QWidget* parent, const QString& title,
                                             const QString& initial,
                                             const QString& exceptId,
                                             const std::vector<Project>& projects);

  // Browser pickServer: auto-picked when there is only one. Empty on cancel.
  QString pickServer(QWidget* parent, const QStringList& urls, const QString& message,
                     const QString& title = QStringLiteral("Choose server"),
                     const QString& confirmLabel = QStringLiteral("OK"),
                     const QString& confirmIcon = QStringLiteral("server"));

  QRect kebabZone(const QRect& rowRect);

  QRect kebabChip(const QRect& rowRect);

  // Browser `object-fit: cover` parity, so rows are equal height regardless of aspect.
  QPixmap squareThumb(const QPixmap& src, int size, const QColor& edge = QColor());

  // A row's stroked edge: its colour, its outer ring (invalid = none) and the edge's width in px.
  struct RowEdge { QColor edge; QColor ring; qreal width = 1; };
  // A plain local row's skin mark (browser tiles.css .project-active): creed's and destiny's open bar, retrowave's tube
  // (thicker, full-lit for the open project), Aqua's accent focus ring, webcore's black frame and dots.
  RowEdge paintSkinRowEdge(QPainter& p, const QRect& rect, RowEdge base, bool current, bool plain, const QColor& accent);

  // What a row's paint reads off its item (row/projectRowPaint.cpp): its origin, state, skin and accent.
  struct RowLook { bool remote, fileOrigin, current, temp, skin; QString paired; QColor accent; };
  void paintRowBorder(QPainter* p, const QRect& rect, const QPalette& pal, const RowLook& look);
  void paintRowOrigin(QPainter* p, const RowLook& look, const QString& server, const QFont& metaF, const QRect& line,
                      const QColor& def);
  void paintProjectKebab(QPainter* p, const QRect& chip, bool onKebab, bool skin, const QColor& accent, const QColor& text);
}  // namespace stencil::gui
