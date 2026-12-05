// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2017-2019 Alejandro Sirgo Rica & Contributors

#pragma once

#include "utils/ocr/ocrresult.h"

#include <QStringList>

class QImage;

class OcrEngine
{
public:
    virtual ~OcrEngine() = default;

    virtual OcrResult recognize(const QImage& image,
                                const QString& language) = 0;
    virtual QStringList availableLanguages() const = 0;
};
