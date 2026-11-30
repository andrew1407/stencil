#pragma once
#include <QDialog>
#include <QString>

#include "toolbarLayout.hpp"

class QPushButton;
class QScrollArea;

// Visuals ▸ Top menu look ▸ Edit…: edits a copy of the toolbar layout, handed back only on Save; Cancel,
// Close and Escape drop it. Browser twin: ui/toolbarLook/modal.js.
namespace stencil::gui {

  class ToolbarLookBoard;

  class ToolbarLookDialog : public QDialog {
    Q_OBJECT
   public:
    // `json`: the stored layout (Settings::toolbarLayout), "" for the default.
    explicit ToolbarLookDialog(const QString& json, QWidget* parent = nullptr);
    QString result() const;   // what Save stores: "" again for the default
    ToolbarLookBoard* board() const { return boardView; }

   private:
    void sync();
    void askReset();
    void fitBoard(QScrollArea* scroll, const QWidget* parent);

    ToolbarLookBoard* boardView = nullptr;
    QPushButton* save = nullptr;
    QPushButton* reset = nullptr;
    support::ToolbarLayout saved;
  };

}  // namespace stencil::gui
