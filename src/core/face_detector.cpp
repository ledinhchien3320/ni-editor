#include "face_detector.h"
#include "paths.h"
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <algorithm>
#include <opencv2/imgproc.hpp>
#include <opencv2/objdetect.hpp>

namespace ni {

struct FaceDetector::Impl {
    cv::Ptr<cv::FaceDetectorYN> net;
    mutable QMutex mutex;
};

FaceDetector::FaceDetector() : d(std::make_unique<Impl>()) {}
FaceDetector::~FaceDetector() = default;

bool FaceDetector::load(const QString& onnxPath, QString* error) {
    if (!QFileInfo::exists(onnxPath)) {
        if (error) *error = QStringLiteral("Không tìm thấy mô hình nhận diện khuôn mặt: %1").arg(onnxPath);
        return false;
    }
    try {
        d->net = cv::FaceDetectorYN::create(onnxPath.toStdString(), "", cv::Size(320, 320), 0.7f, 0.3f, 50);
    } catch (const cv::Exception& e) {
        if (error) *error = QString::fromStdString(e.what());
        d->net.release();
        return false;
    }
    return !d->net.empty();
}

QVector<QRectF> FaceDetector::detect(const QImage& image) const {
    QVector<QRectF> out;
    if (!d->net || image.isNull()) return out;
    QImage img = image;
    if (img.width() > 1024 || img.height() > 1024) img = img.scaled(1024, 1024, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    img = img.convertToFormat(QImage::Format_RGB888);
    cv::Mat rgb(img.height(), img.width(), CV_8UC3, const_cast<uchar*>(img.constBits()), size_t(img.bytesPerLine()));
    cv::Mat bgr;
    cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
    cv::Mat faces;
    {
        QMutexLocker l(&d->mutex);
        try {
            d->net->setInputSize(bgr.size());
            d->net->detect(bgr, faces);
        } catch (const cv::Exception&) {
            return out;
        }
    }
    for (int i = 0; i < faces.rows; ++i) {
        const float* r = faces.ptr<float>(i);
        if (r[14] < 0.7f) continue;
        out.append(QRectF(r[0] / img.width(), r[1] / img.height(), r[2] / img.width(), r[3] / img.height())
                       .intersected(QRectF(0, 0, 1, 1)));
    }
    std::sort(out.begin(), out.end(), [](const QRectF& a, const QRectF& b) { return a.width() * a.height() > b.width() * b.height(); });
    return out;
}

QPointF focusPoint(const QVector<QRectF>& faces) {
    if (faces.isEmpty()) return QPointF(0.5, 0.4);
    QRectF u = faces.first();
    for (const auto& f : faces) u = u.united(f);
    return QPointF(u.center().x(), u.center().y() - 0.1 * u.height());
}

FaceDetector& sharedFaceDetector() {
    static FaceDetector det;
    static bool loaded = [] {
        QStringList candidates{ni::assetsDir() + "/models/face_detection_yunet_2023mar.onnx"};
        for (const auto& c : candidates)
            if (det.load(c, nullptr)) return true;
        return false;
    }();
    Q_UNUSED(loaded);
    return det;
}

}  // namespace ni
