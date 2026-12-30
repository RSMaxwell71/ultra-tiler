// Test tool: pointer input in the nested KWin, sent through the fake-input Wayland protocol.
//   scripts/nested.sh run build/bin/ut-input drag <x1> <y1> <x2> <y2> [left|right]
//       Meta + button drag (KWin's default: left button moves a window, right button resizes it)
//   scripts/nested.sh run build/bin/ut-input click <x> <y>
#include <KWayland/Client/connection_thread.h>
#include <KWayland/Client/fakeinput.h>
#include <KWayland/Client/registry.h>

#include <QGuiApplication>
#include <QThread>

#include <linux/input-event-codes.h>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QStringList a = app.arguments();
    const bool click = a.value(1) == "click" && a.size() == 4;
    if (!click && (a.size() < 6 || a[1] != "drag")) {
        qCritical("usage: ut-input drag <x1> <y1> <x2> <y2> [left|right] | click <x> <y>");
        return 1;
    }
    const QPointF from(a[2].toDouble(), a[3].toDouble()), to(a.value(4).toDouble(), a.value(5).toDouble());
    const Qt::MouseButton button = a.value(6) == "right" ? Qt::RightButton : Qt::LeftButton;

    using namespace KWayland::Client;
    ConnectionThread *connection = ConnectionThread::fromApplication(&app);
    Registry registry;
    registry.create(connection);
    registry.setup();
    connection->roundtrip();
    const auto iface = registry.interface(Registry::Interface::FakeInput);
    if (!iface.name) {
        qCritical("the compositor has no fake-input interface");
        return 1;
    }
    FakeInput *fake = registry.createFakeInput(iface.name, iface.version, &app);
    fake->authenticate("ut-input", "ultra-tiler nested test");
    auto step = [&] {
        connection->roundtrip();
        QThread::msleep(40); // let KWin act on each event, like a real drag
    };
    fake->requestPointerMoveAbsolute(from);
    step();
    if (click) {
        fake->requestPointerButtonClick(Qt::LeftButton);
        step();
        return 0;
    }
    fake->requestKeyboardKeyPress(KEY_LEFTMETA);
    step();
    fake->requestPointerButtonPress(button);
    step();
    for (int i = 1; i <= 10; i++) {
        fake->requestPointerMoveAbsolute(from + (to - from) * i / 10.0);
        step();
    }
    fake->requestPointerButtonRelease(button);
    step();
    fake->requestKeyboardKeyRelease(KEY_LEFTMETA);
    step();
    return 0;
}
