#pragma once
// The projects dialog's own furniture, grouped as plain value-type bags held by value — the batch
// bar, the hover preview with its kebab shimmer, the press state a click/drag is decided from, and
// the server listing's poll with the thumbnails fetched for its rows.
#include <QHash>
#include "LruCache.hpp"
#include <QPixmap>
#include <QPoint>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <Qt>

class QAction;
class QLabel;
class QListWidgetItem;
class QMenu;
class QPushButton;
class QTimer;
class QVariantAnimation;
class QWidget;

namespace stencil::gui {

  struct BatchDirections { bool toServer = false; bool toLocal = false; };
  BatchDirections batchDirectionsFor(int locals, int remotes, bool haveServers);

  struct ProjectsBatchParts {
    QWidget* batchSelectedGroup = nullptr;
    QWidget* batchBar = nullptr;
    QLabel* batchCount = nullptr;
    QPushButton* batchToServer = nullptr;
    QPushButton* batchCopyServer = nullptr;
    QPushButton* batchToLocal = nullptr;
    QPushButton* batchCopyLocal = nullptr;
    QPushButton* batchRemove = nullptr;
    QPushButton* batchClear = nullptr;
    QSet<QString> checked;
    QVector<QPair<QString, QString>> batchItems;
  };

  enum class RowCursor { None, Pointer, Zoom };

  struct ProjectsHoverParts {
    QLabel* hoverPreview = nullptr;
    QListWidgetItem* hoverItem = nullptr;
    QVariantAnimation* hoverFade = nullptr;
    bool hoverClosing = false;
    // The preview's one dust cloud in flight: a new one ends it, so two photos never stand at once.
    QPointer<QWidget> hoverDust;
    RowCursor rowCursor = RowCursor::None;
    int kebabHoverRow = -1;
    class ShimmerOverlay* kebabSweep = nullptr;
    QString tipRowText;
    QRect menuKebabRect;
  };

  struct ProjectsPressParts {
    QTimer* clickTimer = nullptr;
    int pendingRow = -1;
    bool pendingNewWindow = false;
    Qt::KeyboardModifiers pressMods;
    QPoint pressPos;
    bool pressOnCheck = false;
    bool rowDragging = false;
    QString openServerUrl;   // with openServerId, the server project this window holds
    QString openServerId;
  };

  // The pairing as this window lists it (contracts/pair §6a): a guest's host by address and name, the
  // guest's local projects standing for a host project (local id → host id; the host row shows them),
  // and a host's own pair address, whose listing is its own projects again.
  struct ProjectsPairParts {
    QString host, hostName, own;
    QHash<QString, QString> linked;
    bool viewer = false;   // the guest views (pair §6b): nothing it has goes to the host
    bool operator==(const ProjectsPairParts& o) const {
      return host == o.host && hostName == o.hostName && own == o.own && linked == o.linked && viewer == o.viewer;
    }
  };

  struct ProjectsListingParts {
    QTimer* remoteTimer = nullptr;
    bool remoteBusy = false;
    bool remoteLoaded = false;
    QStringList knownServerUrls;
    // Keyed "serverUrl|id|version"; bounded because every edit anywhere bumps a version.
    LruCache<QString, QPixmap> remoteThumbs{128};
    QSet<QString> thumbInFlight;
    ProjectsPairParts pair;
  };

}  // namespace stencil::gui
