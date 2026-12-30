#pragma once
// ultra-tiler KWin adapter: KWin signals in, geometry and window flags out (port of main.qml).
// All layout/state logic lives in src/core (no KWin dependency, tested with Qt Test).

#include "core/config.h"
#include "core/state.h"

#include "shadowitem.h"

#include <effect/effect.h>
#include <scene/borderradius.h>
#include <scene/outlinedborderitem.h>

#include <KConfigWatcher>

#include <QColor>
#include <QHash>
#include <QPointer>
#include <QSet>
#include <QTimer>

namespace KWin
{
class EffectWindow;
class LogicalOutput;
class Region;
class RenderTarget;
class RenderView;
class RenderViewport;
class VirtualDesktop;
class Window;
class WindowPaintData;
class WindowPrePaintData;
class XdgToplevelInterface;
}

class UltraTilerEffect : public KWin::Effect
{
    Q_OBJECT

public:
    UltraTilerEffect();
    ~UltraTilerEffect() override;

    // Version guard: false when the running KWin is not the one this build is for.
    static bool supported();

    void reconfigure(ReconfigureFlags flags) override;
    // The visuals are scene items, but window opacity needs the paint hooks: stay out of KWin's
    // paint passes while every window is drawn opaque anyway.
    bool isActive() const override
    {
        return m_cfg.opacity < 100;
    }
    void prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *w, KWin::WindowPrePaintData &data) override;
    bool paintWindow(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *w, int mask,
                     const KWin::Region &region, KWin::WindowPaintData &data) override;
    // State dump for tests: qdbus6 org.kde.KWin /Effects debug ultratiler ""
    QString debug(const QString &parameter) const override;

private:
    using Dir = Layout::Dir;

    // helpers
    static QRectF areaOf(const KWin::LogicalOutput *output); // tiling area of an output (panels excluded)
    KWin::Window *window(const QString &id) const;
    State::Win *info(const QString &id);
    bool tiled(const QString &id);
    QString keyOf(KWin::Window *w) const;
    void setBorderless(const QString &id, bool on);
    void restoreDecor(const QString &id);
    void setAbove(const QString &id, bool on);

    // window tracking
    void watchToplevel(KWin::XdgToplevelInterface *toplevel);
    void manage(KWin::Window *w);
    void unmanage(KWin::Window *w);
    void windowStateChanged(const QString &id);
    void reclassifyFloat(const QString &id);
    void minSizeChanged(const QString &id);
    void rekey(const QString &id);
    void desktopsChanged(const QString &id);
    void activated(KWin::Window *w);
    void moveResizeFinished(const QString &id);
    void mouseResize(const QString &id);

    // re-tiling
    void markDirty(const QString &k);
    // Room may have appeared on that screen: give its no-room floats another chance.
    void markRoomMayAppear(const QString &k);
    void markAll();
    void flush();
    void retile(const QString &k);

    // window opacity, in ultratilereffect.cpp
    qreal paintOpacity(KWin::EffectWindow *w); // 1 = draw as KWin does
    void refreshOpaque(const QString &id);

    // visuals with KWin's scene items, in visuals.cpp
    void updateVisuals(const QString &id); // corners, focus border and shadow of one window, from its current state
    void updateAllVisuals();
    void clearVisuals(const QString &id); // give the window back as KWin drew it
    void updateAccent();

    // actions
    void addAction(const QString &name, const QString &text, const QString &keys, std::function<void()> run);
    void registerActions();
    KWin::Window *activeManaged(bool tiledOnly);
    void half(Dir side);
    void move(Dir dir);
    void focusOrSwap(Dir dir, bool swap);
    void grow(double delta);
    void masterCount(int delta);
    void toggleSplit();
    void tiledMaximize();
    void toggleFloat();
    void switchDesktop(int n);
    void windowToDesktop(int n);
    void focusNextScreen();
    void moveNextScreen();
    void scratchSend();
    void scratchToggle();

    struct Drag {
        bool move, resize;
    };

    Config::Cfg m_cfg;
    State::St m_st;
    QHash<QString, QPointer<KWin::Window>> m_wins; // id -> window
    QHash<const KWin::Window *, QString> m_idOf;   // window -> id, for the paint hook
    QSet<QString> m_opaque;                        // ids on the opaque list
    QHash<const KWin::EffectWindow *, qreal> m_opacity; // last factor drawn, kept through the close animation
    QHash<QString, QSizeF> m_minSizes;             // last minimum size seen per window
    QSet<QString> m_borderless;                    // ids we made borderless
    QSet<QString> m_above;                         // ids we set keepAbove on
    QHash<QString, QString> m_lastFocus;           // output name -> id
    QPointer<KWin::Window> m_prevFocus;            // the managed window focused before the current one
    QHash<QString, Drag> m_drag;
    QSet<QString> m_dirty;
    QString m_nothing;                      // why the shortcut running now changed nothing
    QHash<QString, QString> m_layoutShown;  // connector -> layout last logged
    QHash<QString, bool> m_screens;         // connector -> portrait, as last logged
    void logScreens();
    QSet<QString> m_retryNoRoom; // contexts where room may have appeared: retry their no-room floats
    QTimer m_retileTimer;
    bool m_applying = false;
    bool m_starting = false; // managing the windows that were open when the effect loaded

    struct Vis {
        KWin::BorderRadius native; // what KWin itself wants for this window
        QPointer<ShadowItem> shadow;
        std::tuple<int, int, int> shadowParams; // size, radius, strength the item was made for
    };
    QHash<QString, Vis> m_vis;
    QPointer<KWin::OutlinedBorderItem> m_border; // the one focus border
    QString m_borderOwner;                       // id of the window it is on
    QPointer<ShadowItem> m_glow;                 // the one focus glow
    QString m_glowOwner;
    std::tuple<int, int, int, QRgb> m_glowParams; // size, radius, strength, color it was made for
    QColor m_accent;
    KConfigWatcher::Ptr m_colorWatcher;
    bool m_settingRadius = false;
};
