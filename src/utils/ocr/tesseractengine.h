// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2017-2019 Alejandro Sirgo Rica & Contributors

#pragma once

#include "utils/ocr/ocrengine.h"

#include <QCoreApplication>

class TesseractEngine : public OcrEngine
{
    Q_DECLARE_TR_FUNCTIONS(TesseractEngine)

public:
    TesseractEngine() = default;

    OcrResult recognize(const QImage& image, const QString& language) override;
    QStringList availableLanguages() const override;

    /// Directory containing the installed *.traineddata files, or an empty
    /// string when no explicit directory was found.
    static QString tessdataPath();
    static QStringList installedLanguages();
};
