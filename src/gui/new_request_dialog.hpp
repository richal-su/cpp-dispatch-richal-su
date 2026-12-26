#pragma once

#include "dispatch/request.hpp"

#include <QDialog>
#include <memory>

namespace Ui {
class NewRequestDialog;
}

class NewRequestDialog : public QDialog {
  Q_OBJECT

public:
  explicit NewRequestDialog(QWidget* parent = nullptr);
  ~NewRequestDialog() override;
  dispatch::Request draft() const;

private:
  void update_ok();
  std::unique_ptr<Ui::NewRequestDialog> ui_;
};
