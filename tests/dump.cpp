/*
    SPDX-FileCopyrightText: 2014 Vishesh Handa <me@vhanda.in>

    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#include <QBuffer>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QMimeDatabase>
#include <QTextStream>

#include <Sonic/Logging/Logging>

#include "extractor.h"
#include "extractorcollection.h"
#include "propertyinfo.h"
#include "simpleextractionresult.h"
#include "typeinfo.h"

SONIC_LOGGING_COMPONENT("org.sonicde.frameworks.filemetadata.dump")

int main(int argc, char** argv)
{
    // A command-line tool: its errors also go to stderr.
    Sonic::Logging::install({.mirrorToStderr = true});
    QGuiApplication app(argc, argv);

    QCommandLineParser parser;
    parser.addOption({{QStringLiteral("f"), QStringLiteral("fulltext")}, QStringLiteral("Extract full text")});
    parser.addPositionalArgument(QStringLiteral("filename"), QStringLiteral("File to process"));
    parser.process(app);

    if (parser.positionalArguments().size() != 1) {
        sonicWarning() << "Exactly one argument is accepted";
        parser.showHelp(1);
    }
    bool extractFulltext = parser.isSet(QStringLiteral("fulltext"));

    using KFileMetaData::ExtractionResult;
    const ExtractionResult::Flags extractionLevel = (extractFulltext
        ? ExtractionResult::ExtractMetaData | ExtractionResult::ExtractImageData | ExtractionResult::ExtractPlainText
        : ExtractionResult::ExtractMetaData | ExtractionResult::ExtractImageData);

    auto fi = QFileInfo(parser.positionalArguments().at(0));
    QString url = fi.absoluteFilePath();

    if (!fi.exists()) {
        sonicWarning() << "File" << url << "not found";
        return 1;
    }

    if (!fi.isFile() || !fi.isReadable()) {
        sonicWarning() << "File" << url << "is not a readable file";
        return 1;
    }

    QMimeDatabase mimeDb;
    QString mimetype = mimeDb.mimeTypeForFile(url).name();

    KFileMetaData::ExtractorCollection extractors;
    QList<KFileMetaData::Extractor*> exList = extractors.fetchExtractors(mimetype);

    QTextStream out(stdout);
    out << url << " " << mimetype << "\n";

    for (KFileMetaData::Extractor* ex : std::as_const(exList)) {
        const QString extractorName = ex->extractorProperties().value(QStringLiteral("Name")).toString();
        out << "\t";
        if (!extractorName.isEmpty()) {
            out << extractorName;
        } else {
            out << "Extractor";
        }
        out << " For " << ex->mimetypes().join(QLatin1String("\n\t\t\t")) << "\n";

        KFileMetaData::SimpleExtractionResult result(url, mimetype, extractionLevel);
        ex->extract(&result);

        out << "\t\tTypes:";
        for (const auto t : result.types()) {
            out << " " << KFileMetaData::TypeInfo(t).name();
        }
        out << "\n";

        const KFileMetaData::PropertyMultiMap multiMap= result.properties();
        KFileMetaData::PropertyMultiMap::const_iterator it = multiMap.constBegin();
        for (; it != multiMap.constEnd(); it++) {
            out << "\t\t" << KFileMetaData::PropertyInfo(it.key()).displayName() << ": "
                << it.value().toString() << " (" << it.value().typeName() << ")\n";
        }
        const auto imageMap = result.imageData();
        if (!imageMap.empty()) {
            out << "\t\tImages:\n";
            for (const auto [type, imageData]: imageMap.asKeyValueRange()) {
                QBuffer buffer;
                buffer.setData(imageData);
                std::ignore = buffer.open(QIODevice::ReadOnly);
                QImageReader reader(&buffer);
                auto format = reader.format();
                const auto image = reader.read();
                out << "\t\t  " << type << " " << format << " " << image.width() << "x" << image.height() << "\n";
            }
        }
        if (extractFulltext) {
            out << "\t\tText: " << result.text() << "\n";
        }
        out << "\t-------------\n";
    }

    return 0;
}
