// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2017-2019 Alejandro Sirgo Rica & Contributors

#include "ocrresultdialog.h"

#include "core/flameshotdaemon.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

OcrResultDialog::OcrResultDialog(const QString& text, QWidget* parent)
  : QDialog(parent)
  , m_textEdit(nullptr)
{
    setWindowTitle(tr("Recognized text"));
    setAttribute(Qt::WA_DeleteOnClose);
    resize(520, 360);

    auto* layout = new QVBoxLayout(this);

    m_textEdit = new QPlainTextEdit(text, this);
    m_textEdit->setReadOnly(true);
    layout->addWidget(m_textEdit);

    const int wordCount =
      text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts)
        .size();
    auto* summary = new QLabel(
      tr("%1 characters, %2 words").arg(text.size()).arg(wordCount), this);
    layout->addWidget(summary);

    auto* buttonLayout = new QHBoxLayout;
    auto* copyButton = new QPushButton(tr("Copy"), this);
    auto* closeButton = new QPushButton(tr("Close"), this);
    buttonLayout->addStretch();
    buttonLayout->addWidget(copyButton);
    buttonLayout->addWidget(closeButton);
    layout->addLayout(buttonLayout);

    connect(
      copyButton, &QPushButton::clicked, this, &OcrResultDialog::copyText);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::close);
}

void OcrResultDialog::copyText()
{
    FlameshotDaemon::copyToClipboard(m_textEdit->toPlainText(),
                                     tr("Text copied to clipboard"));
}
