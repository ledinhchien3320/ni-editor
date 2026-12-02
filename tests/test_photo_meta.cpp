#include <QtTest>
#include <QImage>
#include <QTemporaryDir>
#include "album_planner.h"
#include "photo_meta.h"

using namespace ni;

namespace {
// Little-endian TIFF with IFD0 → Exif IFD holding DateTimeOriginal, plus Rating (0x4746) in IFD0.
QByteArray exifSegment(const QByteArray& dateTime, int rating) {
    QByteArray t;
    auto u16 = [&](int v) { t.append(char(v & 0xff)); t.append(char((v >> 8) & 0xff)); };
    auto u32 = [&](quint32 v) { for (int i = 0; i < 4; ++i) t.append(char((v >> (8 * i)) & 0xff)); };
    t.append("II");
    u16(42);
    u32(8);              // IFD0 at 8
    u16(2);              // two entries
    u16(0x4746); u16(3); u32(1); u16(rating); u16(0);  // Rating SHORT
    u16(0x8769); u16(4); u32(1); u32(8 + 2 + 2 * 12 + 4);  // ExifIFD pointer
    u32(0);              // next IFD
    const quint32 exifIfd = t.size();
    const quint32 dataAt = exifIfd + 2 + 12 + 4;
    u16(1);
    u16(0x9003); u16(2); u32(dateTime.size() + 1); u32(dataAt);
    u32(0);
    t.append(dateTime);
    t.append('\0');
    QByteArray seg("Exif\0\0", 6);
    seg += t;
    QByteArray out;
    out.append(char(0xFF)); out.append(char(0xE1));
    const int len = seg.size() + 2;
    out.append(char(len >> 8)); out.append(char(len & 0xff));
    return out + seg;
}
QByteArray xmpSegment(int rating) {
    QByteArray seg("http://ns.adobe.com/xap/1.0/");
    seg.append('\0');
    seg += QByteArray("<x:xmpmeta xmlns:x='adobe:ns:meta/'><rdf:RDF xmlns:rdf='http://www.w3.org/1999/02/22-rdf-syntax-ns#'>"
                      "<rdf:Description xmlns:xmp='http://ns.adobe.com/xap/1.0/' xmp:Rating=\"") + QByteArray::number(rating) +
           "\"/></rdf:RDF></x:xmpmeta>";
    QByteArray out;
    out.append(char(0xFF)); out.append(char(0xE1));
    const int len = seg.size() + 2;
    out.append(char(len >> 8)); out.append(char(len & 0xff));
    return out + seg;
}
QString writeJpeg(const QString& path, const QByteArray& segments, QColor c = QColor(200, 120, 80)) {
    QImage img(64, 48, QImage::Format_RGB32);
    img.fill(c);
    QByteArray jpg;
    QBuffer b(&jpg);
    b.open(QIODevice::WriteOnly);
    img.save(&b, "JPG");
    QByteArray out = jpg.left(2) + segments + jpg.mid(2);
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(out);
    return path;
}
}  // namespace

class TestPhotoMeta : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
private slots:
    void test_readsExifCaptureTimeAndRating() {
        const QString p = writeJpeg(tmp.filePath("a.jpg"), exifSegment("2026:12:07 08:31:05", 3));
        const PhotoMeta m = readPhotoMeta(p);
        QVERIFY(m.fromExif);
        QCOMPARE(m.taken, QDateTime(QDate(2026, 12, 7), QTime(8, 31, 5)));
        QCOMPARE(m.rating, 3);
    }
    void test_xmpRatingWinsOverExif() {
        // Adobe Bridge writes stars into XMP; that is what the photographers set.
        const QString p = writeJpeg(tmp.filePath("b.jpg"), exifSegment("2026:12:07 09:00:00", 1) + xmpSegment(5));
        QCOMPARE(readPhotoMeta(p).rating, 5);
    }
    void test_noMetadataFallsBackToFileTime() {
        const QString p = writeJpeg(tmp.filePath("c.jpg"), {});
        const PhotoMeta m = readPhotoMeta(p);
        QVERIFY(!m.fromExif);
        QVERIFY(m.taken.isValid());
        QCOMPARE(m.rating, 0);
        QVERIFY(!readPhotoMeta(tmp.filePath("missing.jpg")).taken.isValid());
    }
    void test_garbageDoesNotCrash() {
        QFile f(tmp.filePath("bad.jpg"));
        f.open(QIODevice::WriteOnly);
        f.write(QByteArray("\xFF\xD8\xFF\xE1\x00\x08" "Exif\0\0\xFF\xFF", 14));
        f.close();
        readPhotoMeta(tmp.filePath("bad.jpg"));
    }
    void test_loadAlbumPhotoCombinesEverything() {
        const QString p = writeJpeg(tmp.filePath("d.jpg"), exifSegment("2026:12:07 10:45:00", 2) + xmpSegment(4), QColor(90, 90, 90));
        const AlbumPhoto a = loadAlbumPhoto(p);
        QCOMPARE(a.path, p);
        QCOMPARE(a.sizePx, QSize(64, 48));
        QCOMPARE(a.taken, QDateTime(QDate(2026, 12, 7), QTime(10, 45)));
        QCOMPARE(a.rating, 4);
        QVERIFY(a.mono);
        QVERIFY(!loadAlbumPhoto(writeJpeg(tmp.filePath("e.jpg"), {}, QColor(210, 90, 40))).mono);
    }
    void test_monochromeDetection() {
        QImage grey(40, 30, QImage::Format_RGB32);
        grey.fill(QColor(120, 120, 120));
        QImage sepiaish(40, 30, QImage::Format_RGB32);
        sepiaish.fill(QColor(128, 124, 121));  // toned B&W still counts
        QImage colour(40, 30, QImage::Format_RGB32);
        colour.fill(QColor(200, 60, 60));
        QVERIFY(isMonochrome(grey));
        QVERIFY(isMonochrome(sepiaish));
        QVERIFY(!isMonochrome(colour));
    }
};

QTEST_MAIN(TestPhotoMeta)
#include "test_photo_meta.moc"
