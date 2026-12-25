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

#ifndef BRUSHTIPLIBRARY_H
#define BRUSHTIPLIBRARY_H

#include <QString>
#include <QStringList>

/// The folder of imported brush tips. Each tip is a copy of the image the user
/// imported, kept in the application data folder so it survives moving or
/// deleting the original file.
class BrushTipLibrary
{
public:
    /// Folder that holds the tips (created on first use), e.g. ~/.local/share/Vibe2D/brush_tips.
    static QString directory();

    /// Absolute paths of the tip images in the folder, sorted by file name.
    static QStringList tips();

    /// Imports an image as tips: one PNG per frame (animated GIF, APNG, WebP), or a
    /// single PNG for a still image. Returns the new tip paths, empty if the source is not an image.
    static QStringList importTips(const QString& sourcePath);

    /// Copies every image in a folder (a tip pack) into the tips folder.
    /// Returns how many tips were installed.
    static int installPack(const QString& folderPath);

    /// Deletes a tip from the folder. Files outside the folder are never removed.
    /// Returns false when the tip could not be deleted.
    static bool removeTip(const QString& path);
};

#endif // BRUSHTIPLIBRARY_H
