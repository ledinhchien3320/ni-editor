#include "paths.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace ni {

QString assetsDirFor(const QString& appDir) {
    for (const QString& cand : {appDir + "/assets", appDir + "/../Resources/assets", appDir + "/../share/ni-editor/assets"}) {
        if (QFileInfo::exists(cand + "/fonts/manifest.json")) return QDir::cleanPath(cand);
    }
    return QStringLiteral(NI_ASSETS_DIR);
}

QString assetsDir() {
    static const QString dir = assetsDirFor(QCoreApplication::instance() ? QCoreApplication::applicationDirPath() : QString());
    return dir;
}

}  // namespace ni
