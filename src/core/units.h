#pragma once
#include <QSizeF>
#include <QString>
#include <QVector>

namespace ni {

double mmToPx(double mm, int dpi);
double pxToMm(double px, int dpi);
double ptToMm(double pt);

enum class DocKind { PhotoDecor, Collage, Social, Album };

struct SizePreset {
    QString id;
    QString label;
    DocKind kind = DocKind::Collage;
    QSizeF pageMm;
    bool spread = false;
    double bleedMm = 0;
};

QVector<SizePreset> sizePresets();

}  // namespace ni
