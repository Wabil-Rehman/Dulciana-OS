// ============================================================================
// Dulciana OS - Wallpaper
// Night sky with a golden glow, used by the boot screen and the desktop
// ============================================================================
#ifndef WALLPAPER_H
#define WALLPAPER_H

#include <QPainter>
#include <QPixmap>

inline QPixmap makeWallpaper(const QSize& size, qreal pixelRatio, int stars) {
    QPixmap pixmap(size * pixelRatio);
    pixmap.setDevicePixelRatio(pixelRatio);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const int w = size.width(), h = size.height();
    const QRect all(QPoint(0, 0), size);

    // Dark warm background gradient
    QLinearGradient bg(0, 0, w * 0.4, h);
    bg.setColorAt(0.0, QColor(15, 12, 5));
    bg.setColorAt(0.25, QColor(25, 20, 8));
    bg.setColorAt(0.5, QColor(20, 16, 6));
    bg.setColorAt(0.75, QColor(28, 22, 10));
    bg.setColorAt(1.0, QColor(12, 10, 4));
    p.fillRect(all, bg);

    // Golden glow, top right and bottom left
    QRadialGradient glow1(w * 0.85, h * 0.15, w * 0.45);
    glow1.setColorAt(0.0, QColor(245, 158, 11, 26));
    glow1.setColorAt(0.4, QColor(217, 119, 6, 11));
    glow1.setColorAt(1.0, QColor(0, 0, 0, 0));
    p.fillRect(all, glow1);
    QRadialGradient glow2(w * 0.1, h * 0.9, w * 0.35);
    glow2.setColorAt(0.0, QColor(251, 191, 36, 16));
    glow2.setColorAt(0.5, QColor(180, 130, 20, 6));
    glow2.setColorAt(1.0, QColor(0, 0, 0, 0));
    p.fillRect(all, glow2);

    // Stars. The generator needs unsigned numbers: with int, the multiplication
    // overflows and an optimized build put every star in the same place.
    quint32 seed = 42;
    auto next = [&seed](int limit) {
        seed = (seed * 1103515245u + 12345u) & 0x7fffffffu;
        return (int)((seed >> 8) % (quint32)limit);
    };
    p.setPen(Qt::NoPen);
    for (int i = 0; i < stars; i++) {
        const QPoint at(next(w), next(h));
        const int radius = 1 + next(2);
        p.setBrush(QColor(255, 220, 150, 25 + next(70)));
        p.drawEllipse(at, radius, radius);
    }
    return pixmap;
}

#endif // WALLPAPER_H
