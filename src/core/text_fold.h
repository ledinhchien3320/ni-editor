#pragma once
#include <QString>

namespace ni {

// Lower-case, accents removed (Vietnamese đ → d), whitespace collapsed: "Xuất nhanh" → "xuat nhanh".
QString foldText(const QString&);
// Every word of `query` appears in `text`, ignoring accents and case.
bool foldedMatch(const QString& text, const QString& query);

}  // namespace ni
