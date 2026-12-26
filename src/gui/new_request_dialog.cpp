#include "new_request_dialog.hpp"

#include <QPushButton>
#include <QRegularExpressionValidator>

#include "ui_new_request_dialog.h"

NewRequestDialog::NewRequestDialog(QWidget* parent)
    : QDialog(parent), ui_(std::make_unique<Ui::NewRequestDialog>()) {
    ui_->setupUi(this);
    ui_->buttonBox->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    ui_->phoneEdit->setValidator(
        new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\+7[0-9]{10}")), ui_->phoneEdit));
    connect(ui_->houseEdit, &QLineEdit::textChanged, this, &NewRequestDialog::update_ok);
    connect(ui_->phoneEdit, &QLineEdit::textChanged, this, &NewRequestDialog::update_ok);
    connect(ui_->textEdit, &QLineEdit::textChanged, this, &NewRequestDialog::update_ok);
    connect(ui_->buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    update_ok();
}

NewRequestDialog::~NewRequestDialog() = default;

dispatch::Request NewRequestDialog::draft() const {
    dispatch::Request request;
    request.house = ui_->houseEdit->text().trimmed().toStdString();
    request.entrance = ui_->entranceSpin->value();
    request.flat = ui_->flatSpin->value();
    request.phone = ui_->phoneEdit->text().toStdString();
    request.kind = ui_->kindCombo->currentText().toStdString();
    request.priority = ui_->priorityCombo->currentText().toStdString();
    request.text = ui_->textEdit->text().trimmed().toStdString();
    return request;
}

void NewRequestDialog::update_ok() {
    ui_->buttonBox->button(QDialogButtonBox::Ok)
        ->setEnabled(!ui_->houseEdit->text().trimmed().isEmpty() && ui_->phoneEdit->hasAcceptableInput() &&
                     !ui_->textEdit->text().trimmed().isEmpty());
}
