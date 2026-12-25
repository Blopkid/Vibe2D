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

#include "apngreader.h"

#include <QPainter>
#include <QtEndian>

namespace {

const QByteArray kSignature = QByteArray::fromRawData("\x89PNG\r\n\x1a\n", 8);

// APNG blend and dispose operations (fcTL chunk).
constexpr quint8 kBlendSource = 0;
constexpr quint8 kDisposeBackground = 1;
constexpr quint8 kDisposePrevious = 2;

struct Chunk
{
    QByteArray type;
    QByteArray data;
};

struct FrameInfo
{
    quint32 width = 0;
    quint32 height = 0;
    quint32 x = 0;
    quint32 y = 0;
    quint8 dispose = 0;
    quint8 blend = 0;
    QByteArray idat; // zlib stream of this frame, assembled from IDAT or fdAT chunks
};

quint32 readU32(const QByteArray& bytes, int pos)
{
    return qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(bytes.constData() + pos));
}

quint32 crc32(const QByteArray& bytes)
{
    static const auto table = [] {
        QList<quint32> t;
        for (quint32 n = 0; n < 256; ++n) {
            quint32 c = n;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            }
            t.append(c);
        }
        return t;
    }();

    quint32 crc = 0xFFFFFFFFu;
    for (char ch : bytes) {
        crc = table.at(int((crc ^ quint8(ch)) & 0xFFu)) ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

// Splits the file into chunks. Returns false when the signature or a chunk length is broken.
bool splitChunks(const QByteArray& data, QList<Chunk>* chunks)
{
    if (data.size() < 8 || !data.startsWith(kSignature)) {
        return false;
    }

    int pos = 8;
    while (pos + 12 <= data.size()) {
        const quint32 length = readU32(data, pos);
        if (length > quint32(data.size() - pos - 12)) {
            return false;
        }

        Chunk chunk;
        chunk.type = data.mid(pos + 4, 4);
        chunk.data = data.mid(pos + 8, int(length));
        chunks->append(chunk);

        pos += 12 + int(length);
        if (chunk.type == "IEND") {
            break;
        }
    }
    return true;
}

// Appends one PNG chunk: length, type, data and CRC over type and data.
void appendChunk(QByteArray* out, const char* type, const QByteArray& data)
{
    uchar buf[4];
    qToBigEndian<quint32>(quint32(data.size()), buf);
    out->append(reinterpret_cast<const char*>(buf), 4);

    const QByteArray typeBytes = QByteArray::fromRawData(type, 4);
    out->append(typeBytes);
    out->append(data);

    qToBigEndian<quint32>(crc32(typeBytes + data), buf);
    out->append(reinterpret_cast<const char*>(buf), 4);
}

}

bool ApngReader::isAnimated(const QByteArray& data)
{
    QList<Chunk> chunks;
    if (!splitChunks(data, &chunks)) {
        return false;
    }
    for (const Chunk& chunk : chunks) {
        if (chunk.type == "acTL") {
            return true;
        }
    }
    return false;
}

QList<QImage> ApngReader::readFrames(const QByteArray& data)
{
    QList<Chunk> chunks;
    if (!splitChunks(data, &chunks)) {
        return {};
    }

    QByteArray ihdr;
    bool animated = false;
    bool inFrame = false;
    QList<FrameInfo> frames;

    for (const Chunk& chunk : chunks) {
        if (chunk.type == "IHDR" && chunk.data.size() >= 13) {
            ihdr = chunk.data;
        } else if (chunk.type == "acTL") {
            animated = true;
        } else if (chunk.type == "fcTL" && chunk.data.size() >= 26) {
            // fcTL: sequence(4) width(4) height(4) x(4) y(4) delay(4) dispose(1) blend(1)
            FrameInfo frame;
            frame.width = readU32(chunk.data, 4);
            frame.height = readU32(chunk.data, 8);
            frame.x = readU32(chunk.data, 12);
            frame.y = readU32(chunk.data, 16);
            frame.dispose = quint8(chunk.data.at(24));
            frame.blend = quint8(chunk.data.at(25));
            frames.append(frame);
            inFrame = true;
        } else if (chunk.type == "IDAT" && inFrame) {
            // IDAT before the first fcTL is the default image, which is not an animation frame.
            frames.last().idat.append(chunk.data);
        } else if (chunk.type == "fdAT" && inFrame && chunk.data.size() > 4) {
            // fdAT: sequence number(4) followed by the same zlib data as IDAT.
            frames.last().idat.append(chunk.data.mid(4));
        }
    }

    if (!animated || frames.isEmpty() || ihdr.isEmpty()) {
        return {};
    }

    const quint32 canvasWidth = readU32(ihdr, 0);
    const quint32 canvasHeight = readU32(ihdr, 4);
    QImage canvas(int(canvasWidth), int(canvasHeight), QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);

    QList<QImage> result;
    for (const FrameInfo& frame : frames) {
        // Rebuild the frame as a standalone PNG: same header with the frame's size, then its data.
        QByteArray header = ihdr;
        qToBigEndian<quint32>(frame.width, reinterpret_cast<uchar*>(header.data()));
        qToBigEndian<quint32>(frame.height, reinterpret_cast<uchar*>(header.data() + 4));

        QByteArray png = kSignature;
        appendChunk(&png, "IHDR", header);
        appendChunk(&png, "IDAT", frame.idat);
        appendChunk(&png, "IEND", QByteArray());

        const QImage image = QImage::fromData(png, "PNG");
        if (image.isNull()) {
            return {};
        }

        // Keep the canvas as it was before this frame, for the "previous" dispose.
        QImage previous;
        if (frame.dispose == kDisposePrevious) {
            previous = canvas;
        }

        {
            QPainter painter(&canvas);
            painter.setCompositionMode(frame.blend == kBlendSource
                                       ? QPainter::CompositionMode_Source
                                       : QPainter::CompositionMode_SourceOver);
            painter.drawImage(int(frame.x), int(frame.y), image);
        }
        result.append(canvas.convertToFormat(QImage::Format_ARGB32));

        // Dispose: what the frame's area becomes before the next frame is drawn.
        if (frame.dispose == kDisposeBackground) {
            QPainter painter(&canvas);
            painter.setCompositionMode(QPainter::CompositionMode_Clear);
            painter.fillRect(QRect(int(frame.x), int(frame.y), int(frame.width), int(frame.height)), Qt::transparent);
        } else if (frame.dispose == kDisposePrevious) {
            canvas = previous;
        }
    }
    return result;
}
