#pragma once
#include <QString>

class QWidget;

namespace ni {

// Small non-blocking notification near the bottom of `host`, fading out on its own (replaces modal message boxes
// for routine news such as "Đã lưu" or "Đã xuất 12/30 ảnh").
enum class ToastKind { Info, Success, Error };
void showToast(QWidget* host, const QString& text, ToastKind = ToastKind::Info, int msec = 2600);

}  // namespace ni
