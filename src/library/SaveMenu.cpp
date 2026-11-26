// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "library/SaveMenu.h"

#include "library/Library.h"
#include "theme/Glyphs.h"
#include "youtube/Engine.h"

#include <QInputDialog>
#include <QJsonArray>
#include <QMenu>
using namespace Qt::StringLiterals;

void SaveMenu::fill(QMenu *m, const Video &v)
{
    const auto ask = [m] {
        bool ok = false;
        const QString n = QInputDialog::getText(m->parentWidget() ? m->parentWidget()->window() : nullptr, QObject::tr("New playlist"), QObject::tr("Name:"),
                                                QLineEdit::Normal, {}, &ok)
                              .trimmed();
        return ok ? n : QString();
    };
    const bool account = Engine::live() && Engine::self().signedIn() && YouTube::isReal(v.id);
    QAction *create = new QAction(Glyphs::theme("list-add"), QObject::tr("New playlist…"), m);
    if (!account) {
        for (const Playlist &p : Library::self().playlists()) {
            QAction *a = m->addAction(QString(p.name).replace('&'_L1, "&&"_L1));
            a->setCheckable(true);
            a->setChecked(Library::self().inPlaylist(p.name, v));
            QObject::connect(a, &QAction::toggled, m, [n = p.name, v](bool on) { Library::self().setInPlaylist(n, v, on); });
        }
        m->addSeparator();
        m->addAction(create);
        QObject::connect(create, &QAction::triggered, m, [ask, v] {
            if (const QString n = ask(); !n.isEmpty()) {
                Library::self().createPlaylist(n);
                Library::self().setInPlaylist(n, v, true);
            }
        });
        return;
    }
    QAction *wait = m->addAction(QObject::tr("Loading…"));
    wait->setEnabled(false);
    m->addSeparator();
    m->addAction(create);
    QObject::connect(create, &QAction::triggered, m, [ask, v] {
        if (const QString n = ask(); !n.isEmpty())
            Engine::self().act(u"playlistCreate"_s, {{u"name"_s, n}, {u"videoId"_s, v.id}}, [n](const QString &e) {
                if (e.isEmpty())
                    Q_EMIT Library::self().notice(QObject::tr("Saved to %1").arg(n), {});
            });
    });
    Engine::self().call(u"playlistsFor"_s, {{u"videoId"_s, v.id}}, m, [m, wait, v](const QJsonObject &r, const QString &error) {
        if (!error.isEmpty()) {
            wait->setText(error);
            return;
        }
        const auto list = r["list"_L1].toArray();
        for (const auto &pv : list) {
            const QJsonObject p = pv.toObject();
            auto *a = new QAction(QString(p["title"_L1].toString()).replace('&'_L1, "&&"_L1), m);
            a->setCheckable(true);
            a->setChecked(p["selected"_L1].toBool());
            m->insertAction(wait, a);
            QObject::connect(a, &QAction::toggled, m, [p, v](bool on) {
                const QString title = p["title"_L1].toString();
                Engine::self().act(
                    on ? u"playlistAdd"_s : u"playlistRemove"_s, {{u"playlistId"_s, p["id"_L1]}, {u"videoId"_s, v.id}}, [title, on](const QString &e) {
                        if (e.isEmpty())
                            Q_EMIT Library::self().notice(on ? QObject::tr("Saved to %1").arg(title) : QObject::tr("Removed from %1").arg(title), {});
                    });
            });
        }
        m->removeAction(wait);
    });
}
