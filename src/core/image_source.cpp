#include "image_source.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QMutexLocker>
#include <algorithm>
#include <utility>

namespace ni {

namespace {
QSize fitRounded(QSize s, QSize box) {
    const double f = std::min(double(box.width()) / s.width(), double(box.height()) / s.height());
    return QSize(std::max(1, qRound(s.width() * f)), std::max(1, qRound(s.height() * f)));
}

QImage normalizeFormat(QImage img, bool sixteenBit) {
    const bool alpha = img.hasAlphaChannel();
    if (sixteenBit) return img.convertToFormat(alpha ? QImage::Format_RGBA64 : QImage::Format_RGBX64);
    return img.convertToFormat(alpha ? QImage::Format_ARGB32 : QImage::Format_RGB32);
}
}  // namespace

QImage loadOriented(const QString& path, QString* error, QSize scaledTo) {
    QImageReader r(path);
    r.setAutoTransform(true);
    if (scaledTo.isValid()) {
        QSize s = r.size();
        if (r.transformation() & QImageIOHandler::TransformationRotate90) s.transpose();
        if (s.isValid() && (s.width() > scaledTo.width() || s.height() > scaledTo.height())) {
            QSize target = fitRounded(s, scaledTo);
            if (r.transformation() & QImageIOHandler::TransformationRotate90) target.transpose();
            r.setScaledSize(target);
        }
    }
    QImage img = r.read();
    if (img.isNull()) {
        if (error) *error = r.errorString();
        return {};
    }
    if (!img.colorSpace().isValid()) img.setColorSpace(QColorSpace::SRgb);
    return img;
}

ImageProvider::ImageProvider(QString cacheDir) : m_cacheDir(std::move(cacheDir)) {
    if (!m_cacheDir.isEmpty()) QDir().mkpath(m_cacheDir);
}

QString ImageProvider::cacheKey(const QString& path, int maxEdge) const {
    QFileInfo fi(path);
    return QStringLiteral("%1|%2|%3|%4").arg(fi.absoluteFilePath()).arg(fi.lastModified().toMSecsSinceEpoch()).arg(fi.size()).arg(maxEdge);
}

void ImageProvider::remember(const QString& key, const QImage& img) {
    if (m_mem.contains(key)) return;
    m_mem.insert(key, img);
    m_lru.push_front(key);
    m_memBytes += img.sizeInBytes();
    while (m_memBytes > kMemLimit && m_lru.size() > 1) {
        const QString old = m_lru.back();
        m_lru.pop_back();
        m_memBytes -= m_mem.value(old).sizeInBytes();
        m_mem.remove(old);
    }
}

ImageInfo ImageProvider::info(const QString& path) {
    {
        QMutexLocker l(&m_mutex);
        auto it = m_info.find(cacheKey(path, 0));
        if (it != m_info.end()) return *it;
    }
    ImageInfo inf;
    inf.path = path;
    if (!QFileInfo::exists(path)) return inf;
    QImageReader r(path);
    r.setAutoTransform(true);
    QSize s = r.size();
    if (r.transformation() & QImageIOHandler::TransformationRotate90) s.transpose();
    QImage small = loadOriented(path, nullptr, QSize(64, 64));
    if (small.isNull()) return inf;
    if (!s.isValid()) s = small.size();
    inf.sizePx = s;
    inf.exists = true;
    inf.colorSpace = small.colorSpace();
    QMutexLocker l(&m_mutex);
    m_info.insert(cacheKey(path, 0), inf);
    return inf;
}

QImage ImageProvider::proxy(const QString& path, int maxEdge) {
    if (!QFileInfo::exists(path)) return {};
    const QString key = cacheKey(path, maxEdge);
    {
        QMutexLocker l(&m_mutex);
        auto it = m_mem.find(key);
        if (it != m_mem.end()) {
            m_lru.remove(key);
            m_lru.push_front(key);
            return *it;
        }
    }
    const QString diskBase = m_cacheDir.isEmpty() ? QString()
        : QDir(m_cacheDir).filePath(QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex()));
    QImage img;
    // Opaque proxies are cached as JPEG, images with transparency (logos) as PNG so alpha survives.
    for (const char* ext : {".png", ".jpg"}) {
        if (diskBase.isEmpty() || !img.isNull() || !QFileInfo::exists(diskBase + ext)) continue;
        img = QImage(diskBase + ext);
        if (!img.isNull()) img.setColorSpace(QColorSpace::SRgb);
    }
    if (img.isNull()) {
        img = loadOriented(path, nullptr, QSize(maxEdge, maxEdge));
        if (img.isNull()) return {};
        if (img.width() > maxEdge || img.height() > maxEdge)
            img = img.scaled(fitRounded(img.size(), QSize(maxEdge, maxEdge)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        img = normalizeFormat(img, false);
        img.convertToColorSpace(QColorSpace::SRgb);
        if (!diskBase.isEmpty()) {
            const bool alpha = img.hasAlphaChannel();
            QImageWriter w(diskBase + (alpha ? ".png" : ".jpg"), alpha ? "png" : "jpg");
            if (!alpha) w.setQuality(90);
            w.write(img);
        }
    }
    QMutexLocker l(&m_mutex);
    remember(key, img);
    return img;
}

QImage ImageProvider::full(const QString& path, const QColorSpace& target, bool sixteenBit) {
    if (!QFileInfo::exists(path)) return {};
    QImage img = loadOriented(path, nullptr);
    if (img.isNull()) return {};
    img = normalizeFormat(img, sixteenBit);
    if (target.isValid() && img.colorSpace() != target) img.convertToColorSpace(target);
    return img;
}

void ImageProvider::clearMemory() {
    QMutexLocker l(&m_mutex);
    m_mem.clear();
    m_lru.clear();
    m_memBytes = 0;
}

}  // namespace ni
