// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2017-2019 Alejandro Sirgo Rica & Contributors

#include "tesseractengine.h"

#include <QDir>
#include <QImage>
#include <QLatin1Char>
#include <QPoint>

#include <tesseract/baseapi.h>
#include <tesseract/publictypes.h>
#include <tesseract/resultiterator.h>

namespace {

// Languages bundled by packagers, in the order they are passed to Tesseract
// in auto mode.
const QStringList& preferredLanguages()
{
    static const QStringList languages = {
        QStringLiteral("eng"), QStringLiteral("ara"), QStringLiteral("heb"),
        QStringLiteral("spa"), QStringLiteral("rus"), QStringLiteral("chi_sim"),
        QStringLiteral("fra"), QStringLiteral("hin")
    };
    return languages;
}

bool isAutoLanguage(const QString& language)
{
    return language.isEmpty() ||
           language.compare(QStringLiteral("auto"), Qt::CaseInsensitive) == 0;
}

// Turns the configured value into a Tesseract language string. "auto" selects
// every installed preferred language; an explicit value is a '+' separated
// list whose missing components are dropped.
QString resolveLanguage(const QString& requested, const QStringList& installed)
{
    QStringList selected;
    const QString trimmed = requested.trimmed();

    if (isAutoLanguage(trimmed)) {
        for (const QString& language : preferredLanguages()) {
            if (installed.contains(language)) {
                selected << language;
            }
        }
        if (selected.isEmpty()) {
            selected = installed;
        }
        if (selected.isEmpty()) {
            // The data directory could not be enumerated. Let Tesseract use
            // its compiled-in default location.
            selected << QStringLiteral("eng");
        }
    } else {
        const QStringList parts =
          trimmed.split(QLatin1Char('+'), Qt::SkipEmptyParts);
        for (const QString& part : parts) {
            const QString language = part.trimmed();
            if (language.isEmpty()) {
                continue;
            }
            if (installed.isEmpty() || installed.contains(language)) {
                selected << language;
            }
        }
        const bool englishAvailable =
          installed.isEmpty() || installed.contains(QStringLiteral("eng"));
        if (selected.isEmpty() && englishAvailable) {
            selected << QStringLiteral("eng");
        }
    }

    return selected.join(QLatin1Char('+'));
}

} // namespace

QString TesseractEngine::tessdataPath()
{
    QStringList candidates;

    const QString envPath = qEnvironmentVariable("TESSDATA_PREFIX");
    if (!envPath.isEmpty()) {
        candidates << envPath;
        candidates << QDir(envPath).filePath(QStringLiteral("tessdata"));
    }

    const QString appDir = QCoreApplication::applicationDirPath();
    candidates << QDir(appDir).filePath(QStringLiteral("tessdata"));
    candidates << QDir(appDir).filePath(QStringLiteral("flameshot/tessdata"));
#if defined(Q_OS_MACOS)
    candidates << QDir(appDir).filePath(
      QStringLiteral("../Resources/tessdata"));
#endif
#if defined(Q_OS_UNIX)
    candidates << QDir(appDir).filePath(
      QStringLiteral("../share/flameshot/tessdata"));
    candidates << QStringLiteral("/usr/share/tesseract-ocr/5/tessdata");
    candidates << QStringLiteral("/usr/share/tesseract-ocr/4.00/tessdata");
    candidates << QStringLiteral("/usr/share/tessdata");
    candidates << QStringLiteral("/usr/local/share/tessdata");
#endif

    for (const QString& candidate : candidates) {
        const QDir dir(QDir::cleanPath(candidate));
        if (dir.exists() &&
            !dir.entryList({ QStringLiteral("*.traineddata") }, QDir::Files)
               .isEmpty()) {
            return dir.absolutePath();
        }
    }

    return {};
}

QStringList TesseractEngine::installedLanguages()
{
    const QString path = tessdataPath();
    if (path.isEmpty()) {
        return {};
    }

    const QDir dir(path);
    const QString suffix = QStringLiteral(".traineddata");
    const QStringList files = dir.entryList(
      { QStringLiteral("*.traineddata") }, QDir::Files, QDir::Name);

    QStringList languages;
    languages.reserve(files.size());
    for (const QString& file : files) {
        const QString language = file.chopped(suffix.size());
        // osd holds orientation data, not a recognition model.
        if (language != QStringLiteral("osd")) {
            languages << language;
        }
    }
    return languages;
}

QStringList TesseractEngine::availableLanguages() const
{
    return installedLanguages();
}

OcrResult TesseractEngine::recognize(const QImage& image,
                                     const QString& language)
{
    OcrResult result;

    if (image.isNull()) {
        result.error = tr("There is no image to recognize.");
        return result;
    }

    const QString dataPath = tessdataPath();
    const QString lang = resolveLanguage(language, installedLanguages());

    if (lang.isEmpty()) {
        result.error =
          tr("No OCR language data was found. Install the corresponding "
             "Tesseract language packs.");
        return result;
    }

    const QImage grayscale = image.convertToFormat(QImage::Format_Grayscale8);
    if (grayscale.isNull() || grayscale.bytesPerLine() <= 0) {
        result.error = tr("The selection could not be converted for OCR.");
        return result;
    }

    tesseract::TessBaseAPI api;
    const QByteArray dataPathUtf8 = dataPath.toUtf8();
    const QByteArray languageUtf8 = lang.toUtf8();
    const char* dataPathPtr =
      dataPath.isEmpty() ? nullptr : dataPathUtf8.constData();

    if (api.Init(
          dataPathPtr, languageUtf8.constData(), tesseract::OEM_DEFAULT) != 0) {
        result.error =
          tr("Could not initialize the OCR engine. Check that Tesseract and "
             "its language data are installed.");
        return result;
    }

    api.SetVariable("preserve_interword_spaces", "1");
    api.SetPageSegMode(tesseract::PSM_AUTO);
    api.SetImage(grayscale.constBits(),
                 grayscale.width(),
                 grayscale.height(),
                 1,
                 static_cast<int>(grayscale.bytesPerLine()));

    char* rawText = api.GetUTF8Text();
    QString text =
      rawText != nullptr ? QString::fromUtf8(rawText).trimmed() : QString();
    delete[] rawText;

    // Tesseract terminates a page with a form feed.
    text.remove(QLatin1Char('\f'));

    result.confidence = static_cast<float>(api.MeanTextConf());

    if (tesseract::ResultIterator* iterator = api.GetIterator()) {
        const tesseract::PageIteratorLevel level = tesseract::RIL_WORD;
        do {
            const char* rawWord = iterator->GetUTF8Text(level);
            int x1 = 0;
            int y1 = 0;
            int x2 = 0;
            int y2 = 0;
            const bool hasBox =
              iterator->BoundingBox(level, &x1, &y1, &x2, &y2);
            if (rawWord != nullptr) {
                const QString word = QString::fromUtf8(rawWord);
                delete[] rawWord;
                if (hasBox && !word.trimmed().isEmpty()) {
                    OcrWord ocrWord;
                    ocrWord.text = word;
                    ocrWord.boundingBox = QRect(QPoint(x1, y1), QPoint(x2, y2));
                    result.words.append(ocrWord);
                }
            }
        } while (iterator->Next(level));
        delete iterator;
    }

    api.End();

    if (text.isEmpty()) {
        result.error = tr("No text was recognized.");
        return result;
    }

    result.success = true;
    result.text = text;
    return result;
}
