#pragma once
#include <QDialog>
#include <QString>
#include <QVector>

class QLineEdit;
class QLabel;
class QWidget;

// Controls & Shortcuts Info dialog. Renders common/config/infoConfig.json, embedded
// as a Qt resource, like the browser info modal (browser/js/ui/meta/infoModal.js): the shared
// shell, its live search box, and uppercase group titles over key / description rows.
namespace stencil::gui {

  class InfoDialog : public QDialog {
    Q_OBJECT
   public:
    explicit InfoDialog(QWidget* parent = nullptr);

   signals:
    void toast(const QString& text, bool fail);   // the about row's copy (the owner toasts it)

   private:
    // `left` is the shortcut/term, `right` its description.
    struct Row {
      QString left;
      QString right;
      QWidget* widget = nullptr;
    };
    struct Section {
      QString title;
      QLabel* titleWidget = nullptr;
      QVector<Row> rows;
    };

    void loadSections();
    void build();
    void applyFilter(const QString& filter);

    QLineEdit* search = nullptr;
    QWidget* content = nullptr;
    QLabel* empty = nullptr;
    QVector<Section> sections;
  };

}
