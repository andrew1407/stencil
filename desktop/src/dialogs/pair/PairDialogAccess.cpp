// The Viewer / Editor choice a host makes for each guest (contracts/pair §6b), on an invite card
// before its Cancel and on a connected guest's row before its code: the app's combo, its tip saying
// what each allows. Browser twin: ui/pair/host/access.js.
#include "PairDialog.hpp"
#include "../../support/menu/SearchCombo.hpp"
#include "tipContent.hpp"

namespace stencil::gui {

  QComboBox* PairDialog::accessCombo(const QString& access, QWidget* parent, std::function<void(const QString&)> picked) {
    auto* combo = new SearchComboBox(parent, /*searchable=*/false);
    combo->setObjectName(QStringLiteral("pairAccess"));
    combo->addItem(tr("Viewer"), QStringLiteral("view"));
    combo->addItem(tr("Editor"), QStringLiteral("edit"));
    combo->setCurrentIndex(access == QLatin1String("view") ? 0 : 1);
    // " · " makes a heading and two bullets, as the browser's ACCESS_TIP does.
    setTipBase(combo, tr("What this guest may do · Viewer: looks at and opens the shared projects · "
                         "Editor: also edits lines, points, colours, the tint and the picture"));
    combo->setAccessibleName(tr("What this guest may do"));
    QObject::connect(combo, &QComboBox::activated, combo, [combo, picked = std::move(picked)] {
      combo->setProperty(ACCESS_CHOSEN_PROPERTY, true);
      if (picked) picked(combo->currentData().toString());
    });
    return combo;
  }

}  // namespace stencil::gui
