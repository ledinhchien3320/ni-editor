#include "toast.h"
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPropertyAnimation>
#include <QTimer>
#include "theme.h"

namespace ni {

void showToast(QWidget* host, const QString& text, ToastKind kind, int msec) {
    if (!host) return;
    auto* w = new QWidget(host);
    w->setObjectName("toast");
    w->setAttribute(Qt::WA_StyledBackground);
    w->setAttribute(Qt::WA_TransparentForMouseEvents);
    const QColor edge = kind == ToastKind::Success ? theme::ok : kind == ToastKind::Error ? QColor(0xE5, 0x5B, 0x5B) : theme::accent;
    w->setStyleSheet(QStringLiteral("QWidget#toast { background: #0F1012; border: 1px solid %1; border-left: 3px solid %2; border-radius: 8px; }")
                         .arg(theme::border.name(), edge.name()));
    auto* lay = new QHBoxLayout(w);
    lay->setContentsMargins(12, 8, 14, 8);
    auto* icon = new QLabel;
    icon->setPixmap(niconPixmap(kind == ToastKind::Success ? "circle-check-big" : kind == ToastKind::Error ? "x" : "sparkles", 16, edge));
    auto* label = new QLabel(text);
    lay->addWidget(icon);
    lay->addWidget(label);
    w->adjustSize();
    // stack above toasts that are still visible
    int y = host->height() - w->height() - 28;
    for (QObject* o : host->children())
        if (auto* other = qobject_cast<QWidget*>(o); other && other != w && other->objectName() == "toast" && other->isVisible())
            y = std::min(y, other->y() - w->height() - 8);
    w->move((host->width() - w->width()) / 2, y);
    auto* fx = new QGraphicsOpacityEffect(w);
    fx->setOpacity(0);
    w->setGraphicsEffect(fx);
    w->show();
    w->raise();
    auto* in = new QPropertyAnimation(fx, "opacity", w);
    in->setDuration(160);
    in->setEndValue(1.0);
    in->start(QAbstractAnimation::DeleteWhenStopped);
    QPointer<QWidget> guard(w);
    QTimer::singleShot(msec, w, [guard, fx] {
        if (!guard) return;
        auto* out = new QPropertyAnimation(fx, "opacity", guard);
        out->setDuration(320);
        out->setEndValue(0.0);
        QObject::connect(out, &QPropertyAnimation::finished, guard, &QWidget::deleteLater);
        out->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

}  // namespace ni
