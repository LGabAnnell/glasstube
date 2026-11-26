// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "transcripts/TranscriptMenu.h"

#include "library/Library.h"
#include "settings/Settings.h"
#include "theme/Glyphs.h"
#include "transcripts/Transcripts.h"

#include <QAction>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

namespace
{
/// The language of transcripts that are kept without being opened; remembered.
QComboBox *languages()
{
    auto *box = new QComboBox;
    box->addItem(QObject::tr("Written or spoken language"), QString());
    QStringList codes {QLocale().name().left(2), u"en"_s, u"ar"_s};
    for (const char *c : {"fr", "de", "es", "pt", "it", "tr", "ru", "hi", "ur", "fa", "id", "ja", "ko", "zh"})
        codes << QString::fromLatin1(c);
    codes.removeDuplicates();
    for (const QString &c : std::as_const(codes))
        if (const QString n = QLocale(c).nativeLanguageName(); !n.isEmpty() && c != "C"_L1)
            box->addItem(c == "en"_L1 ? u"English"_s : n, c);
    box->setCurrentIndex(qMax(0, box->findData(appSettings().value("transcripts/language").toString())));
    box->setToolTip(QObject::tr("Where a video does not offer it, YouTube translates"));
    return box;
}

/// `group`: chosen at first. `suggested`: the name a new group would get; it is then the first choice.
QDialog *dialog(QWidget *parent, const QString &title, QWidget *top, const QString &group, const QString &suggested,
                std::function<bool(const QString &language, const QString &group)> go)
{
    auto *d = new QDialog(parent);
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(title);
    auto *col = new QVBoxLayout(d);
    col->addWidget(top);
    auto *form = new QFormLayout;
    auto *lang = languages();
    form->addRow(QObject::tr("Language:"), lang);
    auto *where = new QComboBox;
    where->addItem(QObject::tr("No group"), QString());
    for (const auto &g : Transcripts::self().groups())
        where->addItem(Glyphs::theme("folder"), g.name, g.id);
    where->insertSeparator(where->count());
    where->addItem(Glyphs::theme("folder-new"), QObject::tr("New group"), u"+"_s);
    auto *name = new QLineEdit(suggested);
    name->setPlaceholderText(QObject::tr("Name of the new group"));
    QObject::connect(where, &QComboBox::currentIndexChanged, name, [where, name] {
        name->setVisible(where->currentData().toString() == "+"_L1);
        if (name->isVisible())
            name->setFocus();
    });
    form->addRow(QObject::tr("Group:"), where);
    form->addRow(QString(), name);
    name->hide();
    where->setCurrentIndex(!suggested.isEmpty() ? where->count() - 1 : qMax(0, where->findData(group)));
    name->setVisible(!suggested.isEmpty());
    col->addLayout(form);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto *ok = box->addButton(QObject::tr("Save transcripts"), QDialogButtonBox::AcceptRole);
    col->addWidget(box);
    QObject::connect(box, &QDialogButtonBox::rejected, d, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, d, [d, lang, where, name, go] {
        const QString code = lang->currentData().toString();
        appSettings().setValue("transcripts/language", code);
        QString group = where->currentData().toString();
        if (group == "+"_L1) {
            if (name->text().trimmed().isEmpty()) {
                name->setFocus();
                return;
            }
            group = Transcripts::self().createGroup(name->text());
        }
        if (go(code, group))
            d->accept();
    });
    d->open();
    return d;
}
}

void TranscriptMenu::add(QMenu *m, const Video &v, QWidget *owner, std::function<void(const QString &)> open)
{
    if (v.kind != Video::Video_ || v.id.isEmpty() || v.live || v.upcoming)
        return;
    auto &t = Transcripts::self();
    if (!t.anyKey(v.id).isEmpty()) {
        auto *a = m->addAction(Glyphs::theme("view-list-text"), QObject::tr("Show saved transcript"));
        QObject::connect(a, &QAction::triggered, owner, [open] { open(u"Transcripts"_s); });
    } else if (t.fetching(v.id)) {
        m->addAction(Glyphs::theme("view-list-text"), QObject::tr("Saving transcript…"))->setEnabled(false);
    } else {
        auto *a = m->addAction(Glyphs::theme("view-list-text"), QObject::tr("Save transcript"));
        QObject::connect(a, &QAction::triggered, &t, [v] {
            Q_EMIT Library::self().notice(QObject::tr("Saving transcript…"), {});
            Transcripts::self().fetch({v}, appSettings().value("transcripts/language").toString());
        });
    }
    groups(m->addMenu(Glyphs::theme("folder"), QObject::tr("Transcript to group")), owner, [v](const QString &id) {
        const QString kept = Transcripts::self().anyKey(v.id);
        Transcripts::self().fetch({v}, kept.isEmpty() ? appSettings().value("transcripts/language").toString() : QString(), id);
    });
}

void TranscriptMenu::groups(QMenu *m, QWidget *parent, std::function<void(const QString &)> chosen, const QString &suggested)
{
    QObject::connect(
        m->addAction(Glyphs::theme("folder-new", "list-add"), QObject::tr("New group…")), &QAction::triggered, parent, [parent, chosen, suggested] {
            bool ok = false;
            const QString n = QInputDialog::getText(parent->window(), QObject::tr("New group"), QObject::tr("Name:"), QLineEdit::Normal, suggested, &ok);
            if (ok && !n.trimmed().isEmpty())
                chosen(Transcripts::self().createGroup(n));
        });
    if (!Transcripts::self().groups().isEmpty())
        m->addSeparator();
    for (const auto &g : Transcripts::self().groups())
        QObject::connect(m->addAction(Glyphs::theme("folder"), QString(g.name).replace('&'_L1, u"&&"_s)), &QAction::triggered, parent,
                         [chosen, id = g.id] { chosen(id); });
}

void TranscriptMenu::askLinks(QWidget *parent, const QString &group)
{
    auto *top = new QWidget;
    auto *col = new QVBoxLayout(top);
    col->setContentsMargins(0, 0, 0, 0);
    col->addWidget(new QLabel(QObject::tr("YouTube links or playlists, one per line:")));
    auto *edit = new QPlainTextEdit;
    edit->setMinimumSize(qMin(440, qMax(260, parent->window()->width() - 80)), 130);
    const QString clip = QGuiApplication::clipboard()->text();
    if (clip.contains("youtu"_L1) && clip.size() < 4000)
        edit->setPlainText(clip.trimmed() + '\n'_L1);
    col->addWidget(edit);
    dialog(parent, QObject::tr("Save transcripts"), top, group, {}, [edit](const QString &language, const QString &to) {
        if (Transcripts::self().fetchLinks(edit->toPlainText(), language, to))
            return true;
        Q_EMIT Library::self().notice(QObject::tr("No YouTube link found"), {});
        return false;
    });
    edit->setFocus();
}

void TranscriptMenu::start(const QList<Video> &videos, const QString &group)
{
    Transcripts::self().fetch(videos, appSettings().value("transcripts/language").toString(), group);
    Q_EMIT Library::self().notice(QObject::tr("Saving %1 transcripts…").arg(videos.size()), {});
}

void TranscriptMenu::askAll(QWidget *parent, const QList<Video> &videos, const QString &suggested)
{
    auto *label = new QLabel(QObject::tr("Save the transcripts of these %1 videos?").arg(videos.size()));
    dialog(parent, QObject::tr("Save transcripts"), label, {}, suggested, [videos](const QString &language, const QString &group) {
        Transcripts::self().fetch(videos, language, group);
        return true;
    });
}
