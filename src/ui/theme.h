#pragma once
#include <QColor>
#include <QIcon>
#include <QString>

class QApplication;

namespace ni {

// Dark, photo-editor style theme (neutral greys so photo colours are judged correctly) with a warm accent.
namespace theme {
inline const QColor bg0{0x17, 0x18, 0x1B};     // window / canvas surround
inline const QColor bg1{0x1F, 0x20, 0x24};     // panels
inline const QColor bg2{0x2A, 0x2B, 0x30};     // inputs, hover
inline const QColor border{0x34, 0x36, 0x3C};
inline const QColor text{0xE8, 0xE8, 0xEA};
inline const QColor muted{0x9B, 0x9C, 0xA3};
inline const QColor accent{0xE3, 0xA3, 0x5F};  // primary actions
inline const QColor select{0x3D, 0x8B, 0xFD};  // canvas selection
inline const QColor ok{0x4C, 0xC3, 0x8A};
}  // namespace theme

void applyTheme(QApplication&);
QString themeStyleSheet();
// Lucide icon from assets/icons, tinted for normal / hover / disabled / checked states.
QIcon nicon(const QString& name);
QPixmap niconPixmap(const QString& name, int size, const QColor&);

}  // namespace ni
