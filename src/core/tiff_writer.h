#pragma once
#include <QByteArray>
#include <QImage>
#include <QString>

namespace ni {
// Writes an RGB TIFF (8 or 16 bits per sample, from the image's depth), LZW-compressed, with ICC and DPI tags.
bool writeTiff(const QImage& image, const QByteArray& icc, int dpi, const QString& path, QString* error);
}
