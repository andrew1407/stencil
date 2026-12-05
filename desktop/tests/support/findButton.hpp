#pragma once
// The push button under `root` whose label is exactly `text`, for the headless dialog suites whose
// buttons carry fixed labels; null when there is none.
#include <QPushButton>
#include <QString>
#include <QWidget>

inline QPushButton* btnByText(QWidget* root, const QString& text) {
  for (QPushButton* b : root->findChildren<QPushButton*>())
    if (b->text() == text) return b;
  return nullptr;
}
