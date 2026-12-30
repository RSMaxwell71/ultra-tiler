#include "settingsmodel.h"

#include "core/config.h"
#include "core/profile.h"
#include "effect/settings.h"

#include <KConfig>
#include <KConfigGroup>

#include <QFile>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>

static KConfigGroup liveGroup(KConfig &c)
{
    return c.group(QString::fromLatin1(Profile::GROUP));
}

static const QString NAME_RULE = QStringLiteral("a profile name is 1 to 64 letters, digits, spaces, '-' or '_', with no space at either end");

SettingsModel::SettingsModel(const QString &kcfg, const QString &dir, std::function<bool()> reload, QObject *parent)
    : QObject(parent)
    , m_dir(dir)
    , m_reload(std::move(reload))
{
    QFile f(kcfg);
    f.open(QIODevice::ReadOnly);
    QXmlStreamReader xml(&f);
    QString key;
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement()) {
            continue;
        }
        if (xml.name() == QLatin1String("entry")) {
            key = xml.attributes().value("name").toString();
            m_keys << key;
            m_entries[key].type = xml.attributes().value("type").toString();
        } else if (xml.name() == QLatin1String("label") && !key.isEmpty()) {
            m_entries[key].label = xml.readElementText();
        } else if (xml.name() == QLatin1String("default") && !key.isEmpty()) {
            m_entries[key].def = xml.readElementText();
        }
    }
    // First start (design, Migration Plan): no active profile and no profiles yet -> "default".
    QString startError;
    KConfig c(QStringLiteral("kwinrc"));
    // the former script's settings first, else "default" (and a later Apply) would hold only defaults
    Settings::migrateFromScript(c);
    KConfigGroup g = liveGroup(c);
    if (g.readEntry(Profile::ACTIVE_KEY, QString()).isEmpty() && Profile::names(m_dir).isEmpty()) {
        if (!Profile::save(m_dir, QStringLiteral("default"), Profile::live(g))) {
            startError = QStringLiteral("could not save your settings as profile \"default\" in %1").arg(m_dir);
        }
    }
    // also finishes a first start that saved "default" but did not get to mark it active
    if (startError.isEmpty() && g.readEntry(Profile::ACTIVE_KEY, QString()).isEmpty()
        && Profile::names(m_dir) == QStringList{QStringLiteral("default")} && !Profile::setActive(g, QStringLiteral("default"))) {
        startError = QStringLiteral("could not write kwinrc");
    }
    if (m_keys.isEmpty()) {
        startError = QStringLiteral("the settings list (ultratiler.kcfg) could not be read");
    }
    refresh();
    if (!startError.isEmpty()) {
        fail(startError);
    }
}

QVariantMap SettingsModel::labels() const
{
    QVariantMap out;
    for (const QString &k : m_keys) {
        out[k] = m_entries[k].label;
    }
    return out;
}

QVariantMap SettingsModel::typed(const QMap<QString, QString> &raw) const
{
    QVariantMap out;
    // numbers the tiler refuses show as the default it uses instead
    const QStringList refused = Config::invalidKeys(Profile::reader(raw));
    for (const QString &k : m_keys) {
        const Entry &e = m_entries[k];
        const bool number = e.type == QLatin1String("Int") || e.type == QLatin1String("Double");
        const QString s = number && refused.contains(k) ? e.def : raw.value(k, e.def);
        bool ok = false;
        if (e.type == QLatin1String("Int")) {
            const double v = s.toDouble(&ok); // "12.0" is 12 to the tiler too
            out[k] = ok && v == std::floor(v) ? int(v) : e.def.toInt();
        } else if (e.type == QLatin1String("Double")) {
            const double v = s.toDouble(&ok);
            out[k] = ok ? v : e.def.toDouble();
        } else if (e.type == QLatin1String("Bool")) {
            out[k] = s == QLatin1String("true") ? true : s == QLatin1String("false") ? false : e.def == QLatin1String("true");
        } else {
            out[k] = s;
        }
    }
    return out;
}

QMap<QString, QString> SettingsModel::raw(const QVariantMap &values) const
{
    QMap<QString, QString> out;
    for (const QString &k : m_keys) {
        const QVariant v = values.value(k);
        out[k] = v.typeId() == QMetaType::Bool ? (v.toBool() ? QStringLiteral("true") : QStringLiteral("false")) : v.toString();
    }
    return out;
}

bool SettingsModel::dirty() const
{
    // kwinrc as it is now, not as last read: the CLI or plasma-keeper may have changed it
    KConfig c(QStringLiteral("kwinrc"));
    const Profile::Values live = Profile::live(liveGroup(c));
    // a refused stored number or switch: Apply writes the default shown in its place
    const QStringList refused = Config::invalidKeys(Profile::reader(live));
    const bool fixable = std::any_of(refused.begin(), refused.end(), [this](const QString &k) { const QString t = m_entries.value(k).type;
        return t == QLatin1String("Int") || t == QLatin1String("Double") || t == QLatin1String("Bool");
    });
    return m_staged != typed(live) || m_pending != m_active || fixable;
}

bool SettingsModel::fail(const QString &why)
{
    m_error = why;
    Q_EMIT changed();
    return false;
}

void SettingsModel::reload(bool notify)
{
    KConfig c(QStringLiteral("kwinrc"));
    const KConfigGroup g = liveGroup(c);
    const Profile::Values live = Profile::live(g);
    m_active = g.readEntry(Profile::ACTIVE_KEY, QString());
    m_live = typed(live);
    m_profiles = Profile::names(m_dir);
    const auto profile = m_active.isEmpty() ? std::nullopt : Profile::load(m_dir, m_active);
    m_modified = profile ? Profile::diff(live, *profile) : QStringList();
    m_invalid = Config::invalidKeys(Profile::reader(live));
    m_error.clear();
    if (notify) {
        Q_EMIT changed();
    }
}

void SettingsModel::refresh()
{
    reload(false);
    m_pending = m_active;
    m_staged = m_live;
    Q_EMIT changed();
}

void SettingsModel::set(const QString &key, const QVariant &value)
{
    if (!m_entries.contains(key) || m_staged.value(key) == value) {
        return;
    }
    m_staged[key] = value;
    Q_EMIT changed();
}

bool SettingsModel::apply()
{
    if (m_keys.isEmpty()) {
        return fail(QStringLiteral("the settings list (ultratiler.kcfg) could not be read"));
    }
    const auto values = raw(m_staged);
    // With no profile, a new one; never an existing "default" (it may hold other settings).
    const QString name = m_pending.isEmpty() ? Profile::freeName(m_dir, QStringLiteral("default")) : m_pending;
    // The profile first: kwinrc then never names a profile that was not saved, and plasma-keeper
    // never sees the live values differ from the active profile.
    if (!Profile::save(m_dir, name, values)) {
        return fail(QStringLiteral("could not save profile \"%1\"; nothing was applied").arg(name));
    }
    KConfig c(QStringLiteral("kwinrc"));
    KConfigGroup g = liveGroup(c);
    if (!Profile::writeLive(g, values, name)) { // one sync for every key
        refresh();
        return fail(QStringLiteral("profile \"%1\" saved, but kwinrc could not be written").arg(name));
    }
    const bool reloaded = m_reload(); // one reload: the effect re-tiles once
    refresh();
    if (!reloaded) {
        fail(QStringLiteral("settings written, but KWin did not reload ultra-tiler; they load at the next login"));
    }
    return true; // written: a failed reload is reported, not undone
}

void SettingsModel::discard()
{
    refresh();
}

void SettingsModel::selectProfile(const QString &name)
{
    if (name == m_pending) {
        return; // re-picking the shown profile keeps the staged edits
    }
    const auto values = Profile::load(m_dir, name);
    if (!values) {
        fail(QStringLiteral("no profile named \"%1\"").arg(name));
        return;
    }
    m_staged = typed(*values);
    m_pending = name;
    Q_EMIT changed();
}

void SettingsModel::revert()
{
    const auto values = Profile::load(m_dir, m_pending);
    if (!values) {
        fail(m_pending.isEmpty() ? QStringLiteral("no profile to revert to") : QStringLiteral("profile \"%1\" cannot be read").arg(m_pending));
        return;
    }
    m_staged = typed(*values);
    Q_EMIT changed();
}

bool SettingsModel::setActive(const QString &name)
{
    KConfig c(QStringLiteral("kwinrc"));
    KConfigGroup g = liveGroup(c);
    return Profile::setActive(g, name);
}

bool SettingsModel::saveAs(const QString &name)
{
    if (!Profile::validName(name)) {
        return fail(NAME_RULE);
    }
    if (Profile::names(m_dir).contains(name)) { // the folder, not the list: it may have changed
        return fail(QStringLiteral("a profile named \"%1\" exists; delete it first or pick another name").arg(name));
    }
    if (!Profile::save(m_dir, name, raw(m_staged))) {
        return fail(QStringLiteral("could not save profile \"%1\"").arg(name));
    }
    m_pending = name; // Apply makes it the active profile
    reload();
    return true;
}

bool SettingsModel::renameProfile(const QString &from, const QString &to)
{
    if (!Profile::validName(to)) {
        return fail(NAME_RULE);
    }
    if (m_profiles.contains(to)) {
        return fail(QStringLiteral("a profile named \"%1\" exists").arg(to));
    }
    if (!Profile::rename(m_dir, from, to)) {
        return fail(QStringLiteral("could not rename \"%1\" to \"%2\"").arg(from, to));
    }
    if (from == m_active && !setActive(to)) {
        return fail(QStringLiteral("renamed, but kwinrc still names \"%1\": it could not be written").arg(from));
    }
    if (m_pending == from) {
        m_pending = to;
    }
    reload(); // the user's staged edits and selection stay
    return true;
}

bool SettingsModel::deleteProfile(const QString &name)
{
    if (!Profile::remove(m_dir, name)) {
        return fail(QStringLiteral("could not delete \"%1\"").arg(name));
    }
    if (name == m_active && !setActive(QString())) { // the live settings stay as they are
        return fail(QStringLiteral("deleted, but kwinrc still names \"%1\": it could not be written").arg(name));
    }
    if (name == m_pending) {
        refresh(); // its staged values go with it
    } else {
        reload();
    }
    return true;
}
