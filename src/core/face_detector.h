#pragma once
#include <QImage>
#include <QRectF>
#include <QVector>
#include <memory>

namespace ni {

class FaceDetector {
public:
    FaceDetector();
    ~FaceDetector();
    bool load(const QString& onnxPath, QString* error);
    // Faces as normalized rects (0..1) of the given image, score >= 0.7, largest first. Runs on a <= 1024 px copy.
    QVector<QRectF> detect(const QImage& image) const;

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

// Center of the union of faces, shifted up by 10% of the union height; (0.5, 0.4) when there are no faces.
QPointF focusPoint(const QVector<QRectF>& faces);

FaceDetector& sharedFaceDetector();

}  // namespace ni
