// Settings page behind the configure button next to ultra-tiler in Desktop Effects. It only
// opens ultra-tiler-settings, so one program writes the settings.
#include <KCModule>
#include <KPluginFactory>

#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QVBoxLayout>

class UltraTilerKcm : public KCModule
{
    Q_OBJECT

public:
    UltraTilerKcm(QObject *parent, const KPluginMetaData &data)
        : KCModule(parent, data)
    {
        setButtons(NoAdditionalButton);
        auto *layout = new QVBoxLayout(widget());
        auto *text = new QLabel(QStringLiteral("ultra-tiler's layouts, gaps, window lists, appearance and profiles are set in its own app."));
        text->setWordWrap(true);
        auto *open = new QPushButton(QIcon::fromTheme(QStringLiteral("preferences-system-windows")), QStringLiteral("Open ultra-tiler settings"));
        connect(open, &QPushButton::clicked, this, [text] {
            if (!QProcess::startDetached(QStringLiteral("ultra-tiler-settings"), {})) {
                text->setText(QStringLiteral("Could not start ultra-tiler-settings: is it installed?"));
            }
        });
        layout->addWidget(text);
        layout->addWidget(open, 0, Qt::AlignLeft);
        layout->addStretch();
    }
};

K_PLUGIN_CLASS(UltraTilerKcm)

#include "ultratilerkcm.moc"
