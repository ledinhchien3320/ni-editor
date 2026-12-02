#pragma once
#include <QDateTime>
#include <QImage>
#include <QString>

namespace ni {

struct PhotoMeta {
    QDateTime taken;        // EXIF DateTimeOriginal, else the file's modification time; invalid if the file is missing
    bool fromExif = false;
    int rating = 0;         // 0–5 stars: XMP xmp:Rating (what Adobe Bridge writes), else EXIF Rating
};

// Reads only the JPEG header segments (fast, no decoding). Never throws on damaged files.
PhotoMeta readPhotoMeta(const QString& path);

// True for black-and-white and lightly toned photos (sepia, selenium): almost no colour anywhere.
bool isMonochrome(const QImage&);

}  // namespace ni
