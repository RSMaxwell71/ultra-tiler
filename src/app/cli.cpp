#include "cli.h"

#include "core/profile.h"

#include <KConfig>
#include <KConfigGroup>

#include <QCommandLineParser>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

#ifndef UT_NO_DBUS
#include <QDBusConnection>
#include <QDBusMessage>
#endif

namespace Cli
{

bool reloadEffect()
{
#ifdef UT_NO_DBUS
    return true;
#else
    auto msg = QDBusMessage::createMethodCall("org.kde.KWin", "/Effects", "org.kde.kwin.Effects", "reconfigureEffect");
    msg << QStringLiteral("ultratiler");
    return QDBusConnection::sessionBus().call(msg).type() != QDBusMessage::ErrorMessage;
#endif
}

int run(const QStringList &args, QString &out, QString &err, const std::function<bool()> &reload)
{
    QTextStream o(&out), e(&err);
    QCommandLineParser p;
    p.setApplicationDescription(QStringLiteral("ultra-tiler settings and profiles"));
    p.addHelpOption();
    const QCommandLineOption apply(QStringLiteral("apply-profile"), QStringLiteral("Apply profile <name> and reload the effect."), QStringLiteral("name"));
    const QCommandLineOption save(QStringLiteral("save-active"), QStringLiteral("Save the live settings into the active profile (\"default\" when none)."));
    const QCommandLineOption show(QStringLiteral("show-active"), QStringLiteral("Show the active profile and whether the live settings match it."));
    const QCommandLineOption json(QStringLiteral("json"), QStringLiteral("With --show-active: print JSON."));
    p.addOptions({apply, save, show, json});
    if (!p.parse(args)) {
        e << p.errorText() << "\n";
        return 2;
    }
    if (p.isSet(QStringLiteral("help"))) {
        o << p.helpText();
        return 0;
    }
    const int actions = int(p.isSet(apply)) + int(p.isSet(save)) + int(p.isSet(show));
    if (args.size() > 1 && (actions != 1 || !p.positionalArguments().isEmpty() || (p.isSet(json) && !p.isSet(show)))) {
        e << "ultra-tiler-settings: give exactly one of --apply-profile <name>, --save-active, --show-active [--json]\n";
        return 2; // a script typo must not open the window
    }
    KConfig kwinrc(QStringLiteral("kwinrc"));
    KConfigGroup group = kwinrc.group(QString::fromLatin1(Profile::GROUP));
    const QString dir = Profile::defaultDir();
    const QString active = group.readEntry(Profile::ACTIVE_KEY, QString());

    if (p.isSet(apply)) {
        const QString name = p.value(apply);
        const auto values = Profile::load(dir, name);
        if (!values) {
            e << "ultra-tiler-settings: no profile named \"" << name << "\" in " << dir << "\n";
            return 1;
        }
        if (!Profile::writeLive(group, *values, name)) {
            e << "ultra-tiler-settings: could not write kwinrc\n";
            return 1;
        }
        if (!reload()) {
            e << "ultra-tiler-settings: settings written, but KWin did not reload the effect\n";
            return 1;
        }
        return 0;
    }
    if (p.isSet(save)) {
        const QString name = active.isEmpty() ? Profile::freeName(dir, QStringLiteral("default")) : active;
        if (!Profile::save(dir, name, Profile::live(group))) {
            e << "ultra-tiler-settings: could not save profile \"" << name << "\"\n";
            return 1;
        }
        if (active.isEmpty()) {
            if (!Profile::setActive(group, name)) {
                e << "ultra-tiler-settings: profile \"" << name << "\" saved, but kwinrc could not be written\n";
                return 1;
            }
        }
        return 0;
    }
    if (p.isSet(show)) {
        const auto profile = active.isEmpty() ? std::nullopt : Profile::load(dir, active);
        const QStringList differs = profile ? Profile::diff(Profile::live(group), *profile) : QStringList();
        const bool matches = profile && differs.isEmpty();
        if (p.isSet(json)) {
            QJsonObject j{{"name", active.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(active)},
                          {"matches", matches},
                          {"differs", QJsonArray::fromStringList(differs)}};
            o << QJsonDocument(j).toJson(QJsonDocument::Compact) << "\n";
        } else if (active.isEmpty()) {
            o << "no active profile\n";
        } else if (!profile) {
            o << active << ": profile file missing\n";
        } else {
            o << active << (matches ? ": matches the live settings\n" : ": modified: " + differs.join(", ") + "\n");
        }
        return 0;
    }
    return OPEN_WINDOW;
}

}
