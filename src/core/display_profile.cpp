#include "display_profile.h"
#include <QFile>
#include <QSettings>

#ifdef Q_OS_WIN
#include <windows.h>
#endif
#ifdef Q_OS_MACOS
#include <ApplicationServices/ApplicationServices.h>
#endif

namespace ni {

namespace {
QColorSpace fromIccFile(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QColorSpace::fromIccProfile(f.readAll());
}

QColorSpace systemProfile() {
#ifdef Q_OS_WIN
    HDC dc = GetDC(nullptr);
    if (dc) {
        DWORD len = 0;
        GetICMProfileW(dc, &len, nullptr);
        if (len > 0) {
            std::wstring buf(len, L'\0');
            if (GetICMProfileW(dc, &len, buf.data())) {
                ReleaseDC(nullptr, dc);
                return fromIccFile(QString::fromWCharArray(buf.c_str()));
            }
        }
        ReleaseDC(nullptr, dc);
    }
#endif
#ifdef Q_OS_MACOS
    CGColorSpaceRef cs = CGDisplayCopyColorSpace(CGMainDisplayID());
    if (cs) {
        CFDataRef data = CGColorSpaceCopyICCData(cs);
        CGColorSpaceRelease(cs);
        if (data) {
            QByteArray icc(reinterpret_cast<const char*>(CFDataGetBytePtr(data)), int(CFDataGetLength(data)));
            CFRelease(data);
            return QColorSpace::fromIccProfile(icc);
        }
    }
#endif
    return {};
}
}  // namespace

QColorSpace displayColorSpace() {
    const QString override = QSettings().value("display/iccPath").toString();
    if (!override.isEmpty()) {
        QColorSpace cs = fromIccFile(override);
        if (cs.isValid()) return cs;
    }
    QColorSpace sys = systemProfile();
    return sys.isValid() ? sys : QColorSpace(QColorSpace::SRgb);
}

}  // namespace ni
