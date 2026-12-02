#include "photo_meta.h"
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>
#include <vector>

namespace ni {

namespace {
struct Tiff {
    const QByteArray& d;
    bool le = true;
    bool ok(qint64 at, qint64 n) const { return at >= 0 && n >= 0 && at + n <= d.size(); }
    quint32 u16(qint64 at) const {
        if (!ok(at, 2)) return 0;
        const auto b = reinterpret_cast<const uchar*>(d.constData()) + at;
        return le ? b[0] | (b[1] << 8) : (b[0] << 8) | b[1];
    }
    quint32 u32(qint64 at) const {
        if (!ok(at, 4)) return 0;
        const auto b = reinterpret_cast<const uchar*>(d.constData()) + at;
        return le ? quint32(b[0]) | (quint32(b[1]) << 8) | (quint32(b[2]) << 16) | (quint32(b[3]) << 24)
                  : (quint32(b[0]) << 24) | (quint32(b[1]) << 16) | (quint32(b[2]) << 8) | quint32(b[3]);
    }
    QByteArray ascii(qint64 entry) const {
        const quint32 count = u32(entry + 4);
        const qint64 at = count <= 4 ? entry + 8 : qint64(u32(entry + 8));
        if (count == 0 || count > 64 || !ok(at, count)) return {};
        return d.mid(at, count).split('\0').first();
    }
};

void parseExif(const QByteArray& tiffData, PhotoMeta& m, QDateTime* taken, QDateTime* modified) {
    if (tiffData.size() < 8) return;
    Tiff t{tiffData, tiffData.startsWith("II")};
    if (!tiffData.startsWith("II") && !tiffData.startsWith("MM")) return;
    if (t.u16(2) != 42) return;
    auto walk = [&](quint32 ifd, auto&& self, int depth) -> void {
        if (depth > 2 || !t.ok(ifd, 2)) return;
        const int n = int(t.u16(ifd));
        if (n > 512) return;
        for (int i = 0; i < n; ++i) {
            const qint64 e = ifd + 2 + qint64(i) * 12;
            if (!t.ok(e, 12)) return;
            const quint32 tag = t.u16(e);
            if (tag == 0x4746) m.rating = std::clamp(int(t.u16(e + 8)), 0, 5);
            else if (tag == 0x8769) self(t.u32(e + 8), self, depth + 1);
            else if (tag == 0x9003 || tag == 0x0132) {
                const QDateTime dt = QDateTime::fromString(QString::fromLatin1(t.ascii(e)), QStringLiteral("yyyy:MM:dd HH:mm:ss"));
                if (dt.isValid()) *(tag == 0x9003 ? taken : modified) = dt;
            }
        }
    };
    walk(t.u32(4), walk, 0);
}
}  // namespace

PhotoMeta readPhotoMeta(const QString& path) {
    PhotoMeta m;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return m;
    const QByteArray head = f.read(256 * 1024);  // metadata lives in the first segments
    QDateTime taken, modified;
    int xmpRating = -1;
    if (head.size() > 4 && uchar(head[0]) == 0xFF && uchar(head[1]) == 0xD8) {
        qint64 at = 2;
        while (at + 4 <= head.size() && uchar(head[at]) == 0xFF) {
            const uchar marker = uchar(head[at + 1]);
            if (marker == 0xDA || marker == 0xD9) break;  // image data starts
            const int len = (uchar(head[at + 2]) << 8) | uchar(head[at + 3]);
            if (len < 2 || at + 2 + len > head.size()) break;
            const QByteArray seg = head.mid(at + 4, len - 2);
            if (marker == 0xE1 && seg.startsWith(QByteArray("Exif\0\0", 6))) parseExif(seg.mid(6), m, &taken, &modified);
            else if (marker == 0xE1 && seg.startsWith("http://ns.adobe.com/xap/1.0/")) {
                static const QRegularExpression re(QStringLiteral("xmp:Rating\\s*(?:=\\s*[\"']|>)\\s*(-?\\d)"));
                const auto match = re.match(QString::fromUtf8(seg));
                if (match.hasMatch()) xmpRating = std::clamp(match.captured(1).toInt(), 0, 5);
            }
            at += 2 + len;
        }
    }
    if (xmpRating >= 0) m.rating = xmpRating;
    if (taken.isValid() || modified.isValid()) {
        m.taken = taken.isValid() ? taken : modified;
        m.fromExif = true;
    } else {
        m.taken = QFileInfo(path).lastModified();
    }
    return m;
}

bool isMonochrome(const QImage& src) {
    if (src.isNull()) return false;
    const QImage img = src.scaled(64, 64, Qt::KeepAspectRatio, Qt::FastTransformation).convertToFormat(QImage::Format_RGB32);
    std::vector<int> chroma;
    chroma.reserve(size_t(img.width()) * img.height());
    for (int y = 0; y < img.height(); ++y) {
        const QRgb* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const int r = qRed(row[x]), g = qGreen(row[x]), b = qBlue(row[x]);
            chroma.push_back(std::max({r, g, b}) - std::min({r, g, b}));
        }
    }
    if (chroma.empty()) return false;
    const size_t k = chroma.size() * 95 / 100;
    std::nth_element(chroma.begin(), chroma.begin() + k, chroma.end());
    return chroma[k] <= 14;  // 95% of pixels carry (almost) no colour
}

}  // namespace ni
