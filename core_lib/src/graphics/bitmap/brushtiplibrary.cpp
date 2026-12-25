/*

Vibe2D - Traditional Animation Software

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#include "brushtiplibrary.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QStandardPaths>

#include "apngreader.h"

namespace {
const char* kFolderName = "brush_tips";
const char* kSeededMarker = "defaults_installed";

QStringList imageFilters()
{
    return { "*.png", "*.jpg", "*.jpeg", "*.bmp", "*.gif", "*.tif", "*.tiff", "*.webp" };
}

// A path in the tips folder that does not exist yet: "name.png", then "name 2.png", ...
QString uniquePath(const QString& baseName, const QString& suffix)
{
    const QDir dir(BrushTipLibrary::directory());
    QString target = dir.filePath(QStringLiteral("%1.%2").arg(baseName, suffix));
    for (int n = 2; QFile::exists(target); ++n) {
        target = dir.filePath(QStringLiteral("%1 %2.%3").arg(baseName).arg(n).arg(suffix));
    }
    return target;
}

// Frames of an image: APNG through our own reader (Qt returns only its first frame),
// everything else through Qt, which handles GIF, WebP and still images.
QList<QImage> framesOf(const QString& sourcePath)
{
    QFile file(sourcePath);
    if (file.open(QIODevice::ReadOnly)) {
        const QByteArray bytes = file.readAll();
        if (ApngReader::isAnimated(bytes)) {
            const QList<QImage> frames = ApngReader::readFrames(bytes);
            if (!frames.isEmpty()) {
                return frames;
            }
        }
    }

    QList<QImage> frames;
    QImageReader reader(sourcePath);
    reader.setAutoTransform(true);
    QImage frame;
    while (reader.read(&frame)) {
        if (frame.isNull()) {
            break;
        }
        frames.append(frame);
        if (!reader.jumpToNextImage()) {
            break;
        }
    }
    return frames;
}
}

QString BrushTipLibrary::directory()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir dir(base);
    dir.mkpath(kFolderName);
    const QString folder = dir.filePath(kFolderName);

    // The bundled tips are copied once, the first time the folder is used. The marker file
    // keeps them from coming back after the user deletes them.
    const QString marker = QDir(folder).filePath(kSeededMarker);
    if (!QFile::exists(marker)) {
        const QDir bundled(QStringLiteral(":/brush_tips"));
        for (const QString& name : bundled.entryList(QDir::Files)) {
            const QString target = QDir(folder).filePath(name);
            if (!QFile::exists(target)) {
                QFile::copy(bundled.filePath(name), target);
            }
        }
        QFile seeded(marker);
        if (seeded.open(QIODevice::WriteOnly)) {
            seeded.write("1");
        }
    }
    return folder;
}

QStringList BrushTipLibrary::tips()
{
    const QDir dir(directory());
    const QFileInfoList files = dir.entryInfoList(imageFilters(), QDir::Files | QDir::Readable, QDir::Name);

    QStringList paths;
    for (const QFileInfo& file : files) {
        paths.append(file.absoluteFilePath());
    }
    return paths;
}

QStringList BrushTipLibrary::importTips(const QString& sourcePath)
{
    const QString baseName = QFileInfo(sourcePath).completeBaseName();
    const QList<QImage> frames = framesOf(sourcePath);
    if (frames.isEmpty()) {
        return {};
    }

    // Every frame becomes its own PNG tip, so an animated file yields one tip per frame.
    // A still image yields a single tip. Frames are saved as PNG, which keeps transparency.
    const bool animated = frames.size() > 1;
    QStringList imported;
    for (int i = 0; i < frames.size(); ++i) {
        const QString name = animated
            ? QStringLiteral("%1 %2").arg(baseName).arg(i + 1, 2, 10, QLatin1Char('0'))
            : baseName;
        const QString target = uniquePath(name, QStringLiteral("png"));
        if (!frames[i].save(target, "PNG")) {
            break;
        }
        imported.append(target);
    }
    return imported;
}

int BrushTipLibrary::installPack(const QString& folderPath)
{
    const QDir folder(folderPath);
    const QFileInfoList files = folder.entryInfoList(imageFilters(), QDir::Files | QDir::Readable, QDir::Name);

    int installed = 0;
    for (const QFileInfo& file : files) {
        installed += importTips(file.absoluteFilePath()).size();
    }
    return installed;
}

bool BrushTipLibrary::removeTip(const QString& path)
{
    const QFileInfo file(path);
    const QFileInfo folder(directory());
    if (file.absolutePath() != folder.absoluteFilePath()) {
        return false;
    }
    return QFile::remove(file.absoluteFilePath());
}
