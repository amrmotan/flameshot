// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2017-2019 Alejandro Sirgo Rica & Contributors

#pragma once

#include "utils/ocr/ocrresult.h"

#include <QFuture>
#include <QStringList>

class QImage;

/**
 * Runs OCR outside the GUI thread. Each call creates its own Tesseract
 * instance because TessBaseAPI is not thread-safe.
 */
class OcrService
{
public:
    static QFuture<OcrResult> recognize(const QImage& image,
                                        const QString& language);
    static QStringList availableLanguages();
    static bool isAvailable();
};
