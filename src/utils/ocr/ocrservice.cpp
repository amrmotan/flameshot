// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2017-2019 Alejandro Sirgo Rica & Contributors

#include "ocrservice.h"
#include "tesseractengine.h"

#include <QImage>
#include <QtConcurrent/QtConcurrentRun>

QFuture<OcrResult> OcrService::recognize(const QImage& image,
                                         const QString& language)
{
    const QImage imageCopy = image;
    return QtConcurrent::run([imageCopy, language]() {
        TesseractEngine engine;
        return engine.recognize(imageCopy, language);
    });
}

QStringList OcrService::availableLanguages()
{
    return TesseractEngine::installedLanguages();
}

bool OcrService::isAvailable()
{
    return !TesseractEngine::installedLanguages().isEmpty();
}
