#pragma once
#include <QColorSpace>

namespace ni {
// Monitor color space: QSettings "display/iccPath" override, else OS profile, else sRGB.
QColorSpace displayColorSpace();
}
