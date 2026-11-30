#pragma once
#include <QString>

namespace ni {
// Folder holding fonts/, templates/, decorations/, textures/, models/. Installed builds look next to the
// executable (Windows: <app>/assets, macOS: <bundle>/Contents/Resources/assets); development builds fall back
// to the source tree.
QString assetsDir();
QString assetsDirFor(const QString& appDir);
}
