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

#ifndef APNGREADER_H
#define APNGREADER_H

#include <QByteArray>
#include <QImage>
#include <QList>

/// Reads animated PNG (APNG) files. Qt returns only the first frame of an APNG,
/// so the chunks are read here: each frame is rebuilt as a standalone PNG and then
/// composited on the canvas, the way an animation viewer shows it.
class ApngReader
{
public:
    /// True when the data is a PNG with an animation control chunk (acTL).
    static bool isAnimated(const QByteArray& data);

    /// Frames in order, each the full canvas size. Empty when the data is not a valid APNG.
    static QList<QImage> readFrames(const QByteArray& data);
};

#endif // APNGREADER_H
