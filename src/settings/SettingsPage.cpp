// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "settings/SettingsPage.h"

#include "cards/CardMenu.h"
#include "cards/CardPreview.h"
#include "cards/CardSize.h"
#include "desktop/Desktop.h"
#include "downloads/Downloader.h"
#include "library/Library.h"
#include "media/Screenshot.h"
#include "model/Duration.h"
#include "notifications/Notifier.h"
#include "settings/Settings.h"
#include "sponsorblock/SponsorContrib.h"
#include "theme/Metrics.h"
#include "transcripts/Transcripts.h"
#include "widgets/SeeThrough.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QInputDialog>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStandardPaths>
#include <QTimeEdit>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

class SettingsPage : public Page
{
public:
    SettingsPage()
        : Page(tr("Settings"))
    {
        auto *area = new QScrollArea;
        seeThrough(area);
        area->setWidgetResizable(true);
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *box = new QWidget;
        m_col = new QVBoxLayout(box);
        m_col->setContentsMargins(6, 0, 14, 16);
        area->setWidget(box);
        box->setAutoFillBackground(false);
        body()->addWidget(area, 1);

        group(tr("Notifications"));
        auto *on = check(tr("Notify me, also when GlassTube is closed"), Notifier::enabled(), {});
        auto *state = text(tr("A small background service looks every few minutes. While it waits it uses almost nothing."));
        connect(on, &QCheckBox::clicked, this, [on, state](bool v) {
            const QString error = Notifier::setEnabled(v);
            if (!error.isEmpty()) {
                on->setChecked(!v);
                state->setText(error);
            } else {
                state->setText(v ? tr("The service is running.") : tr("The service is off and removed."));
            }
        });
        const auto option = [this](const QString &t, bool NotifyOptions::*field) {
            check(t, NotifyOptions::load().*field, [field](bool v) {
                auto o = NotifyOptions::load();
                o.*field = v;
                o.save();
            });
        };
        option(tr("New videos from channels I subscribe to"), &NotifyOptions::videos);
        option(tr("Live streams, when they start"), &NotifyOptions::live);
        option(tr("Premieres, when they are announced"), &NotifyOptions::premieres);
        option(tr("New Shorts"), &NotifyOptions::shorts);
        option(tr("Replies to my comments and everything else in YouTube’s bell"), &NotifyOptions::bell);
        choice(tr("Look every"), {{tr("5 minutes"), 5}, {tr("10 minutes"), 10}, {tr("30 minutes"), 30}, {tr("hour"), 60}}, NotifyOptions::load().minutes,
               [](const QVariant &v) {
                   auto o = NotifyOptions::load();
                   o.minutes = v.toInt();
                   o.save();
               });
        option(tr("Quiet hours"), &NotifyOptions::quiet);
        auto *from = new QTimeEdit(NotifyOptions::load().quietFrom), *to = new QTimeEdit(NotifyOptions::load().quietTo);
        auto *hours = new QWidget;
        auto *hl = new QHBoxLayout(hours);
        hl->setContentsMargins(0, 0, 0, 0);
        hl->addWidget(from);
        hl->addWidget(new QLabel(tr("to")));
        hl->addWidget(to);
        hl->addStretch();
        row(tr("From"), hours);
        const auto times = [from, to] {
            auto o = NotifyOptions::load();
            o.quietFrom = from->time();
            o.quietTo = to->time();
            o.save();
        };
        connect(from, &QTimeEdit::timeChanged, this, times);
        connect(to, &QTimeEdit::timeChanged, this, times);
        auto *muted = new QLineEdit(NotifyOptions::load().muted.join(u", "_s));
        muted->setPlaceholderText(tr("Channel names, separated by commas"));
        row(tr("Never about"), muted);
        connect(muted, &QLineEdit::editingFinished, this, [muted] {
            auto o = NotifyOptions::load();
            o.muted.clear();
            for (const QString &s : muted->text().split(','_L1, Qt::SkipEmptyParts))
                o.muted << s.trimmed();
            o.save();
        });
        auto *tests = new QWidget;
        auto *tl = new QHBoxLayout(tests);
        tl->setContentsMargins(0, 0, 0, 0);
        auto *test = new QPushButton(tr("Show a test notification")), *now = new QPushButton(tr("Look now"));
        tl->addWidget(test);
        tl->addWidget(now);
        tl->addStretch();
        m_col->addWidget(tests);
        connect(test, &QPushButton::clicked, this, [] {
            Video v;
            v.id = u"jNQXAC9IVRw"_s;
            v.title = tr("This is how a new video is announced");
            v.channel = u"GlassTube"_s;
            Notifier::self().tell({Notifier::News::NewVideo, v});
        });
        connect(now, &QPushButton::clicked, this, [now, state] {
            now->setEnabled(false);
            Notifier::self().check([now = QPointer(now), state = QPointer(state)](int n, const QString &error) {
                if (now)
                    now->setEnabled(true);
                if (state)
                    state->setText(!error.isEmpty() ? error : n ? tr("%1 new").arg(n) : tr("Nothing new"));
            });
        });

        group(tr("Watching"));
        setting(tr("Play the next video when one ends"), "player/autoplay", true);
        choice(tr("Wait before the next one"), {{tr("3 seconds"), 3.0}, {tr("6 seconds"), 6.0}, {tr("10 seconds"), 10.0}},
               appSettings().value("player/countdown", 6).toDouble(), [](const QVariant &v) { appSettings().setValue("player/countdown", v); });
        setting(tr("Show the most replayed parts above the seek bar"), "player/heat", true);
        check(tr("Screenshots: also get the best quality there is"), Screenshot::best(), [](bool v) { Screenshot::setBest(v); });
        choice(tr("When I leave a playing video"),
               {{tr("Picture in picture"), u"pip"_s}, {tr("Only its sound goes on"), u"sound"_s}, {tr("Pause it"), u"pause"_s}},
               appSettings().value("player/leave", u"pip"_s), [](const QVariant &v) { appSettings().setValue("player/leave", v); });
        check(tr("Play a silent preview when resting on a video"), CardPreview::wanted(), [](bool v) { CardPreview::setWanted(v); });
        check(tr("Show an arrow with transcript, comments and download on videos I point at"), CardMenu::wanted(), [](bool v) { CardMenu::setWanted(v); });
        setting(tr("Go to the next Short at the end"), "shorts/advance", false);
        setting(tr("Load the first Shorts before I open them"), "shorts/ahead", true);
        setting(tr("Open the tabs I had when I last closed GlassTube"), "look/restore", true);
        check(tr("Do not record what I watch on this computer"), Library::self().historyPaused(), [](bool v) { Library::self().setHistoryPaused(v); });

        group(u"SponsorBlock"_s);
        text(tr("Mark parts of a video with ; while watching, or from the player’s settings, SponsorBlock, “Submit and vote”. What you send is public; your "
                "name is optional."));
        auto *name = new QLineEdit(appSettings().value("sponsorblock/name").toString());
        name->setPlaceholderText(tr("Shown on SponsorBlock’s leaderboard"));
        auto *nameBox = new QWidget;
        auto *nl = new QHBoxLayout(nameBox);
        nl->setContentsMargins(0, 0, 0, 0);
        auto *setName = new QPushButton(tr("Set"));
        nl->addWidget(name, 1);
        nl->addWidget(setName);
        row(tr("Your name"), nameBox);
        auto *sbState = text({});
        sbState->hide();
        connect(setName, &QPushButton::clicked, this, [name, sbState, setName] {
            setName->setEnabled(false);
            SponsorContrib::setUsername(name->text(), setName, [name, sbState, setName](const QString &error) {
                setName->setEnabled(true);
                if (error.isEmpty())
                    appSettings().setValue("sponsorblock/name", name->text().trimmed());
                sbState->setText(error.isEmpty() ? tr("Your name is set.") : error);
                sbState->show();
            });
        });
        auto *sbButtons = new QWidget;
        auto *sl = new QHBoxLayout(sbButtons);
        sl->setContentsMargins(0, 0, 0, 0);
        auto *stats = new QPushButton(tr("What I have given"));
        auto *idButton = new QPushButton(tr("My private ID…"));
        sl->addWidget(stats);
        sl->addWidget(idButton);
        sl->addStretch();
        m_col->addWidget(sbButtons);
        connect(stats, &QPushButton::clicked, this, [stats, sbState] {
            stats->setEnabled(false);
            SponsorContrib::stats(stats, [stats, sbState](const QJsonObject &o, const QString &error) {
                stats->setEnabled(true);
                sbState->show();
                if (!error.isEmpty()) {
                    sbState->setText(error);
                    return;
                }
                const int parts = o["segmentCount"_L1].toInt();
                const double minutes = o["minutesSaved"_L1].toDouble();
                sbState->setText(tr("%1 parts sent · skipped %2 times · %3 of other people’s time saved%4")
                                     .arg(parts)
                                     .arg(QLocale().toString(o["viewCount"_L1].toInteger()))
                                     .arg(Duration::words(minutes * 60))
                                     .arg(o["userName"_L1].toString().size() < 40 ? tr(" · as %1").arg(o["userName"_L1].toString()) : QString()));
            });
        });
        connect(idButton, &QPushButton::clicked, this, [this] {
            bool ok = false;
            const QString now = SponsorContrib::privateId();
            const QString id = QInputDialog::getText(this, tr("SponsorBlock private ID"),
                                                     tr("This is what your parts and votes are sent with. Keep it secret: whoever has it can act as you.\n"
                                                        "To go on with the ID of the browser extension, paste it here (32 characters or more)."),
                                                     QLineEdit::Normal, now, &ok);
            if (ok && id.trimmed() != now && !SponsorContrib::setPrivateId(id))
                QMessageBox::warning(this, tr("SponsorBlock private ID"), tr("That ID is too short; it must be 32 characters or more, without spaces."));
        });

        group(tr("Home"));
        setting(tr("Continue watching"), "home/continue", true);
        setting(tr("A row of Shorts"), "home/shorts", true);
        setting(tr("Picks from what I watch"), "home/picks", true);
        setting(tr("Something different"), "home/different", true);

        group(tr("Look"));
        choice(tr("Card size"), {{tr("Small"), 0.8}, {tr("Normal"), 1.0}, {tr("Large"), 1.25}, {tr("Very large"), 1.6}}, Metrics::cardScale(),
               [](const QVariant &v) {
                   Metrics::setCardScale(v.toDouble());
                   Q_EMIT CardSize::self().changed();
               });

        group(tr("Downloads"));
        auto *folder = new QPushButton(appSettings().value("download/folder", QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)).toString());
        row(tr("Folder"), folder);
        connect(folder, &QPushButton::clicked, this, [this, folder] {
            if (const QString d = QFileDialog::getExistingDirectory(this, tr("Download folder"), folder->text()); !d.isEmpty()) {
                appSettings().setValue("download/folder", d);
                folder->setText(d);
            }
        });
        choice(tr("At the same time"), {{u"1"_s, 1}, {u"2"_s, 2}, {u"3"_s, 3}, {u"4"_s, 4}, {u"6"_s, 6}}, Download::atOnce(),
               [](const QVariant &v) { Download::setAtOnce(v.toInt()); });
        check(tr("Keep the transcript of everything I watch"), Transcripts::automatic(), [](bool v) { Transcripts::setAutomatic(v); });

        group(tr("Desktop"));
        auto *menu = new QPushButton(QFileInfo::exists(Desktop::entryPath()) ? tr("Refresh the entry in the application menu")
                                                                             : tr("Add GlassTube to the application menu"));
        m_col->addWidget(menu, 0, Qt::AlignLeft);
        connect(menu, &QPushButton::clicked, this, [menu] {
            Desktop::installEntry();
            menu->setText(tr("It is in the application menu"));
        });
        m_col->addStretch();
    }

private:
    void group(const QString &t)
    {
        auto *h = heading(t, 1.15);
        h->setContentsMargins(0, m_col->count() ? 16 : 0, 0, 2);
        m_col->addWidget(h);
    }
    QLabel *text(const QString &t)
    {
        auto *l = new QLabel(t);
        l->setWordWrap(true);
        l->setForegroundRole(QPalette::PlaceholderText);
        m_col->addWidget(l);
        return l;
    }
    QCheckBox *check(const QString &t, bool on, std::function<void(bool)> f)
    {
        auto *c = new QCheckBox;
        auto *w = new QWidget; // a box whose words wrap
        auto *l = new QHBoxLayout(w);
        l->setContentsMargins(0, 2, 0, 2);
        l->addWidget(c, 0, Qt::AlignTop);
        auto *words = new QLabel(t);
        words->setWordWrap(true);
        words->setBuddy(c);
        l->addWidget(words, 1);
        c->setChecked(on);
        c->setAccessibleName(t);
        if (f)
            connect(c, &QCheckBox::toggled, this, f);
        m_col->addWidget(w);
        return c;
    }
    void setting(const QString &t, const char *key, bool normal)
    {
        check(t, appSettings().value(QLatin1String(key), normal).toBool(), [key](bool v) { appSettings().setValue(QLatin1String(key), v); });
    }
    void row(const QString &t, QWidget *w)
    {
        auto *r = new QWidget;
        auto *l = new QHBoxLayout(r);
        l->setContentsMargins(0, 2, 0, 2);
        auto *label = new QLabel(t);
        label->setWordWrap(true);
        label->setMinimumWidth(Metrics::px(110));
        l->addWidget(label);
        w->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        w->setMinimumWidth(80);
        l->addWidget(w, 1);
        m_col->addWidget(r);
    }
    void choice(const QString &t, const QList<QPair<QString, QVariant>> &items, const QVariant &now, std::function<void(QVariant)> f)
    {
        auto *c = new QComboBox;
        for (const auto &[n, v] : items)
            c->addItem(n, v);
        for (int i = 0; i < c->count(); ++i)
            if (now.typeId() == QMetaType::QString ? c->itemData(i).toString() == now.toString() : qAbs(c->itemData(i).toDouble() - now.toDouble()) < 0.05)
                c->setCurrentIndex(i);
        connect(c, &QComboBox::currentIndexChanged, this, [c, f] { f(c->currentData()); });
        row(t, c);
    }
    QVBoxLayout *m_col;
};

Page *createSettingsPage()
{
    return new SettingsPage;
}
