// Rounded corners, focus border and shadows, drawn by KWin's own scene items.
#include "ultratilereffect.h"

#include <core/output.h>
#include <main.h>
#include <scene/borderoutline.h>
#include <scene/windowitem.h>
#include <window.h>

#include <KColorScheme>

using State::Mode;

void UltraTilerEffect::updateVisuals(const QString &id)
{
    KWin::Window *w = window(id);
    const State::Win *i = info(id);
    // Windows we skip or ignore are left exactly as KWin draws them (spec: Windows left alone).
    if (!w || !i || i->mode == Mode::Ignore || w->isDeleted() || !w->windowItem() || !m_vis.contains(id)) {
        return;
    }
    Vis &v = m_vis[id];
    const QSizeF size = w->size();
    const bool square = w->isFullScreen() || w->maximizeMode() != KWin::MaximizeRestore
        || (w->output() && QRectF(w->frameGeometry()) == areaOf(w->output())); // edge to edge
    const int r = square ? 0 : m_cfg.cornerRadius;

    // corners; radius 0 in the settings means: leave rounding to KWin
    m_settingRadius = true;
    w->setBorderRadius(m_cfg.cornerRadius > 0 ? KWin::BorderRadius(r) : v.native);
    m_settingRadius = false;

    // focus border, inside the frame
    if (w->isActive() && m_cfg.borderWidth > 0) {
        const double t = m_cfg.borderWidth;
        const QColor color = m_cfg.borderAccent ? m_accent : QColor(m_cfg.borderColor);
        const KWin::BorderOutline outline(t, color, KWin::BorderRadius(std::max(r - t, 0.0)));
        const KWin::RectF inner(t, t, size.width() - 2 * t, size.height() - 2 * t);
        if (!m_border || m_borderOwner != id) {
            delete m_border;
            m_border = new KWin::OutlinedBorderItem(inner, outline, w->windowItem());
            m_border->setParent(w->windowItem()); // goes with the window
            m_borderOwner = id;
        } else {
            m_border->setInnerRect(inner);
            m_border->setOutline(outline);
        }
    } else if (m_borderOwner == id) {
        delete m_border;
        m_borderOwner.clear();
    }

    // Focus glow: outside the frame, in the border's color; none edge to edge (no room on its screen).
    const QRectF f = w->frameGeometry(), a = w->output() ? QRectF(areaOf(w->output())) : f;
    // Reach to the next tile or the screen edge and no further: shadow and glow must not lie on a
    // neighbor (which one is on top would decide who gets shaded) or on the other screen.
    // A floating window can sit closer to the screen edge than the gap: never reach past it.
    const QRectF screen = w->output() ? QRectF(w->output()->geometryF()) : f;
    auto reach = [this](double toAreaEdge, double toScreenEdge, int size) {
        const double gap = std::abs(toAreaEdge) <= m_cfg.gapOuter + 1 ? m_cfg.gapOuter : m_cfg.gapInner;
        return std::max(0.0, std::min({double(size), gap, toScreenEdge}));
    };
    auto margins = [&](int size) {
        return QMarginsF(reach(f.left() - a.left(), f.left() - screen.left(), size), reach(f.top() - a.top(), f.top() - screen.top(), size),
                         reach(a.right() - f.right(), screen.right() - f.right(), size), reach(a.bottom() - f.bottom(), screen.bottom() - f.bottom(), size));
    };
    if (w->isActive() && m_cfg.glowSize > 0 && m_cfg.glowStrength > 0 && !square && w->output()) {
        const QColor color = m_cfg.borderAccent ? m_accent : QColor(m_cfg.borderColor);
        const std::tuple params(m_cfg.glowSize, r, m_cfg.glowStrength, color.rgb());
        if (!m_glow || m_glowOwner != id || m_glowParams != params) {
            delete m_glow;
            m_glow = new ShadowItem(w->windowItem(), m_cfg.glowSize, r, m_cfg.glowStrength / 100.0, color);
            m_glow->setParent(w->windowItem()); // goes with the window
            m_glowOwner = id;
            m_glowParams = params;
        }
        m_glow->stackBefore(w->windowItem()->windowContainer());
        m_glow->setWindowSize(size, margins(m_cfg.glowSize));
    } else if (m_glowOwner == id) {
        delete m_glow;
        m_glowOwner.clear();
    }

    // Shadow: only for tiles we made borderless. Decorated windows keep the decoration's shadow, clients
    // that draw their own (buffer larger than the frame) keep theirs, and an edge-to-edge tile has no
    // room for one on its screen.
    const bool wantShadow = m_cfg.shadowSize > 0 && m_cfg.shadowStrength > 0 && !square && w->output() && tiled(id) && m_borderless.contains(id)
        && !w->isDecorated() && !w->shadow() && w->bufferGeometry() == w->frameGeometry();
    if (!wantShadow) {
        delete v.shadow;
        return;
    }
    const std::tuple params(m_cfg.shadowSize, r, m_cfg.shadowStrength);
    if (!v.shadow || v.shadowParams != params) {
        delete v.shadow;
        v.shadow = new ShadowItem(w->windowItem(), m_cfg.shadowSize, r, m_cfg.shadowStrength / 100.0);
        v.shadow->setParent(w->windowItem());
        v.shadow->stackBefore(w->windowItem()->windowContainer());
        v.shadowParams = params;
        if (m_glow && m_glowOwner == id) {
            m_glow->stackBefore(w->windowItem()->windowContainer()); // glow above the shadow
        }
    }
    v.shadow->setWindowSize(size, margins(m_cfg.shadowSize));
}

void UltraTilerEffect::updateAllVisuals()
{
    for (const QString &id : m_vis.keys()) {
        updateVisuals(id);
    }
}

void UltraTilerEffect::clearVisuals(const QString &id)
{
    const auto v = m_vis.constFind(id);
    if (v == m_vis.constEnd()) {
        return;
    }
    delete v->shadow;
    if (m_glowOwner == id) {
        delete m_glow;
        m_glowOwner.clear();
    }
    if (m_borderOwner == id) {
        delete m_border;
        m_borderOwner.clear();
    }
    if (KWin::Window *w = window(id); w && !w->isDeleted()) {
        m_settingRadius = true;
        w->setBorderRadius(v->native);
        m_settingRadius = false;
    }
}

// The color scheme's selection background; called again whenever kdeglobals changes.
void UltraTilerEffect::updateAccent()
{
    m_accent = KColorScheme(QPalette::Active, KColorScheme::Selection, KWin::kwinApp()->kdeglobals()).background().color();
    if (!m_borderOwner.isEmpty()) {
        updateVisuals(m_borderOwner);
    }
}
