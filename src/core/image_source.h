#pragma once
#include <QColorSpace>
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QSize>
#include <QString>
#include <list>

namespace ni {

struct ImageInfo {
    QString path;
    QSize sizePx;  // after EXIF orientation
    bool exists = false;
    QColorSpace colorSpace;
    bool portrait() const { return sizePx.height() > sizePx.width(); }
};

// Loads an image with EXIF orientation applied, CMYK converted to RGB and untagged images marked sRGB.
QImage loadOriented(const QString& path, QString* error, QSize scaledTo = {});

class ImageProvider {
public:
    explicit ImageProvider(QString cacheDir);
    ImageInfo info(const QString& path);
    QImage proxy(const QString& path, int maxEdge = 2560);  // sRGB
    QImage full(const QString& path, const QColorSpace& target, bool sixteenBit);
    void clearMemory();

private:
    QString cacheKey(const QString& path, int maxEdge) const;
    void remember(const QString& key, const QImage& img);

    QString m_cacheDir;
    QMutex m_mutex;
    QHash<QString, QImage> m_mem;
    std::list<QString> m_lru;  // front = most recent
    qint64 m_memBytes = 0;
    QHash<QString, ImageInfo> m_info;
    static constexpr qint64 kMemLimit = 400ll * 1024 * 1024;
};

}  // namespace ni
