#pragma once
#include <QString>
#include <QStringList>
#include "document.h"

namespace ni {
QString normalizeInput(const QString&);                         // NFC + trailing whitespace trimmed per line
QString resolveVars(const QString& text, const CoupleInfo&);    // {{bride}} {{groom}} {{date}} {{venue}} {{brideInitial}} {{groomInitial}} {{studio}} {{set}}
QStringList usedVars(const QString& text);
}
