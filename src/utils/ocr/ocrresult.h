// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2017-2019 Alejandro Sirgo Rica & Contributors

#pragma once

#include <QRect>
#include <QString>
#include <QVector>

struct OcrWord
{
    QString text;
    QRect boundingBox;
};

struct OcrResult
{
    bool success = false;
    QString text;
    QVector<OcrWord> words;
    QString error;
    float confidence = -1.0F;
};
