// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2017-2019 Alejandro Sirgo Rica & Contributors

#pragma once

#include <QDialog>

class QPlainTextEdit;

class OcrResultDialog : public QDialog
{
    Q_OBJECT
public:
    explicit OcrResultDialog(const QString& text, QWidget* parent = nullptr);

private slots:
    void copyText();

private:
    QPlainTextEdit* m_textEdit;
};
