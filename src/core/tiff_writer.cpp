#include "tiff_writer.h"
#include <QFile>
#include <tiffio.h>
#include <vector>

namespace ni {

bool writeTiff(const QImage& in, const QByteArray& icc, int dpi, const QString& path, QString* error) {
    const bool sixteen = in.depth() == 64;
    const QImage img = sixteen ? in.convertToFormat(QImage::Format_RGBX64) : in.convertToFormat(QImage::Format_RGB888);
#ifdef _WIN32
    TIFF* t = TIFFOpenW(path.toStdWString().c_str(), "w");  // ANSI paths would mangle Vietnamese names
#else
    TIFF* t = TIFFOpen(QFile::encodeName(path).constData(), "w");
#endif
    if (!t) {
        if (error) *error = QStringLiteral("Không ghi được tệp TIFF: %1").arg(path);
        return false;
    }
    const uint32_t w = img.width(), h = img.height();
    TIFFSetField(t, TIFFTAG_IMAGEWIDTH, w);
    TIFFSetField(t, TIFFTAG_IMAGELENGTH, h);
    TIFFSetField(t, TIFFTAG_SAMPLESPERPIXEL, 3);
    TIFFSetField(t, TIFFTAG_BITSPERSAMPLE, sixteen ? 16 : 8);
    TIFFSetField(t, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_RGB);
    TIFFSetField(t, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
    TIFFSetField(t, TIFFTAG_COMPRESSION, COMPRESSION_LZW);
    TIFFSetField(t, TIFFTAG_PREDICTOR, PREDICTOR_HORIZONTAL);
    TIFFSetField(t, TIFFTAG_ROWSPERSTRIP, TIFFDefaultStripSize(t, 0));
    TIFFSetField(t, TIFFTAG_RESOLUTIONUNIT, RESUNIT_INCH);
    TIFFSetField(t, TIFFTAG_XRESOLUTION, float(dpi));
    TIFFSetField(t, TIFFTAG_YRESOLUTION, float(dpi));
    TIFFSetField(t, TIFFTAG_SOFTWARE, "NI Editor");
    if (!icc.isEmpty()) TIFFSetField(t, TIFFTAG_ICCPROFILE, uint32_t(icc.size()), icc.constData());
    bool ok = true;
    if (sixteen) {
        std::vector<uint16_t> row(w * 3);
        for (uint32_t y = 0; y < h && ok; ++y) {
            const auto* src = reinterpret_cast<const uint16_t*>(img.constScanLine(int(y)));
            for (uint32_t x = 0; x < w; ++x) {
                row[x * 3] = src[x * 4];
                row[x * 3 + 1] = src[x * 4 + 1];
                row[x * 3 + 2] = src[x * 4 + 2];
            }
            ok = TIFFWriteScanline(t, row.data(), y, 0) >= 0;
        }
    } else {
        for (uint32_t y = 0; y < h && ok; ++y)
            ok = TIFFWriteScanline(t, const_cast<uchar*>(img.constScanLine(int(y))), y, 0) >= 0;
    }
    TIFFClose(t);
    if (!ok && error) *error = QStringLiteral("Lỗi khi ghi TIFF: %1").arg(path);
    return ok;
}

}  // namespace ni
