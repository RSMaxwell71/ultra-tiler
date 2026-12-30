#pragma once

#include <scene/imageitem.h>

// Soft drop shadow around a rounded rectangle, as a scene item under a window.
// One small image holds the four corners and a 1 px edge strip; buildQuads stretches it as a nine-patch.
class ShadowItem : public KWin::ImageItem
{
public:
    // size: how far the shadow reaches (px); radius: corner radius of the window; strength: 0..1 peak opacity;
    // color: black for a shadow, the border color for the focus glow
    ShadowItem(KWin::Item *parent, int size, int radius, qreal strength, const QColor &color = Qt::black);
    // reach: how far the shadow is drawn on each side, at most `size` (the rest of the falloff is cut off)
    void setWindowSize(const QSizeF &size, const QMarginsF &reach);

protected:
    KWin::WindowQuadList buildQuads(KWin::ItemRenderer *renderer) const override;

private:
    int m_size;
    QSizeF m_window;
    QMarginsF m_reach;
};
