#pragma once
// Staged edits and profiles behind the settings window.
// Keys, types, labels and defaults are read from ultratiler.kcfg at run time. A new key still needs
// a control in main.qml and a field in Config (both checked by tests).

#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <functional>

class SettingsModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList keys READ keys CONSTANT)
    Q_PROPERTY(QVariantMap labels READ labels CONSTANT)
    Q_PROPERTY(QVariantMap staged READ staged NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(QStringList profiles READ profiles NOTIFY changed)
    Q_PROPERTY(QString activeProfile READ activeProfile NOTIFY changed)
    Q_PROPERTY(QString pendingProfile READ pendingProfile NOTIFY changed)
    Q_PROPERTY(QStringList modifiedKeys READ modifiedKeys NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QStringList invalidKeys READ invalidKeys NOTIFY changed)

public:
    struct Entry {
        QString type, label, def;
    };

    // kcfg: path of ultratiler.kcfg; dir: profiles folder; reload: ask KWin to reload the effect.
    SettingsModel(const QString &kcfg, const QString &dir, std::function<bool()> reload, QObject *parent = nullptr);

    QStringList keys() const { return m_keys; }
    QVariantMap labels() const;
    QVariantMap staged() const { return m_staged; }
    bool dirty() const;
    QStringList profiles() const { return m_profiles; }
    QString activeProfile() const { return m_active; }
    QString pendingProfile() const { return m_pending; }
    QStringList modifiedKeys() const { return m_modified; }
    QString error() const { return m_error; }
    QStringList invalidKeys() const { return m_invalid; } // stored values the tiler replaces by defaults

    Q_INVOKABLE void set(const QString &key, const QVariant &value);
    Q_INVOKABLE bool apply();
    Q_INVOKABLE void discard();
    Q_INVOKABLE void selectProfile(const QString &name);
    Q_INVOKABLE void revert();
    Q_INVOKABLE bool saveAs(const QString &name);
    Q_INVOKABLE bool renameProfile(const QString &from, const QString &to);
    Q_INVOKABLE bool deleteProfile(const QString &name);
    Q_INVOKABLE void refresh(); // re-read kwinrc and the profiles folder, and drop staged edits
    Q_INVOKABLE void reload(bool notify = true); // re-read them; staged edits and selection stay

Q_SIGNALS:
    void changed();

private:
    QVariantMap typed(const QMap<QString, QString> &raw) const; // every key, defaults filled in
    QMap<QString, QString> raw(const QVariantMap &values) const;
    bool fail(const QString &why);
    bool setActive(const QString &name); // activeProfile in kwinrc; empty clears it

    QStringList m_keys;
    QHash<QString, Entry> m_entries;
    QString m_dir;
    std::function<bool()> m_reload;
    QVariantMap m_staged, m_live; // m_live: kwinrc as last read, typed like m_staged (refresh's source)
    QStringList m_profiles, m_modified, m_invalid;
    QString m_active, m_pending, m_error;
};
