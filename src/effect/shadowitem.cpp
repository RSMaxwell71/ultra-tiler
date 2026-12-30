#include "shadowitem.h"

#include <QImage>
#include <cmath>

ShadowItem::ShadowItem(KWin::Item *parent, int size, int radius, qreal strength, const QColor &color)
    : KWin::ImageItem(parent)
    , m_size(size)
{
    // The image is the shadow of a (2*radius+1)^2 window: enough for all four corners.
    const int k = size + radius, n = 2 * k + 1;
    QImage img(n, n, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < n; ++y) {
        auto *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < n; ++x) {
            // distance from the pixel center to the rounded rectangle (negative inside)
            const double px = std::abs(x + 0.5 - n / 2.0) - 0.5, py = std::abs(y + 0.5 - n / 2.0) - 0.5;
            const double d = std::hypot(std::max(px, 0.0), std::max(py, 0.0)) + std::min(std::max(px, py), 0.0) - radius;
            const double fall = 1.0 - std::clamp(d / size, 0.0, 1.0);
            // hollow under the window (translucent windows must not show it), 1 px ramp at the edge
            const double a = strength * fall * fall * std::clamp(d + 1.0, 0.0, 1.0);
            const int alpha = qRound(a * 255); // premultiplied
            line[x] = qRgba(color.red() * alpha / 255, color.green() * alpha / 255, color.blue() * alpha / 255, alpha);
        }
    }
    setImage(img);
}

void ShadowItem::setWindowSize(const QSizeF &size, const QMarginsF &reach)
{
    m_window = size;
    m_reach = reach;
    setGeometry(KWin::RectF(-reach.left(), -reach.top(), size.width() + reach.left() + reach.right(), size.height() + reach.top() + reach.bottom()));
    discardQuads();
}

namespace
{
struct Span {
    double p0, p1; // item coordinates
    double t0, t1; // image coordinates
    bool middle;   // the stretched strip between the corners
};
}

// One axis of the nine-patch: the full shadow is corner | 1 px strip stretched | corner over
// `length` + 2 * size; only the part within `before` and `after` of the window is kept.
static QList<Span> spans(double length, double size, double before, double after, double n)
{
    const double full = length + 2 * size;
    const double kt = (n - 1) / 2;              // corner size in the image
    const double k = std::min(kt, full / 2);    // corner size on screen (shrinks for tiny windows)
    const double ps[] = {0, k, full - k, full}, ts[] = {0, kt, kt + 1, n};
    const double c0 = size - before, c1 = full - (size - after);
    QList<Span> out;
    for (int i = 0; i < 3; ++i) {
        const double p0 = std::max(ps[i], c0), p1 = std::min(ps[i + 1], c1);
        if (p0 < p1) {
            const double scale = (ts[i + 1] - ts[i]) / (ps[i + 1] - ps[i]);
            out << Span{p0 - c0, p1 - c0, ts[i] + (p0 - ps[i]) * scale, ts[i] + (p1 - ps[i]) * scale, i == 1};
        }
    }
    return out;
}

KWin::WindowQuadList ShadowItem::buildQuads(KWin::ItemRenderer *) const
{
    const double n = image().width();
    KWin::WindowQuadList quads;
    for (const Span &x : spans(m_window.width(), m_size, m_reach.left(), m_reach.right(), n)) {
        for (const Span &y : spans(m_window.height(), m_size, m_reach.top(), m_reach.bottom(), n)) {
            if (x.middle && y.middle) {
                continue; // nothing under the window
            }
            KWin::WindowQuad q;
            q[0] = KWin::WindowVertex(x.p0, y.p0, x.t0, y.t0);
            q[1] = KWin::WindowVertex(x.p1, y.p0, x.t1, y.t0);
            q[2] = KWin::WindowVertex(x.p1, y.p1, x.t1, y.t1);
            q[3] = KWin::WindowVertex(x.p0, y.p1, x.t0, y.t1);
            quads << q;
        }
    }
    return quads;
}
