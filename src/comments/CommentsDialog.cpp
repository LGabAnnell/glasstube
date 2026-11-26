// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "comments/CommentsDialog.h"

#include "comments/SaveCommentsDialog.h"
#include "library/Library.h"
#include "settings/Settings.h"
#include "theme/Glyphs.h"
#include "widgets/FileNames.h"
#include "youtube/YouTube.h"

#include <QCheckBox>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

QString CommentsDialog::exportName(const Video &v)
{
    return QObject::tr("%1 - comments").arg(FileNames::safe(v.title.isEmpty() ? v.id : v.title, 110));
}

QStringList CommentsDialog::filters()
{
    return {QObject::tr("Text (*.txt)"), QObject::tr("Spreadsheet (*.csv)"), QObject::tr("JSON (*.json)"), QObject::tr("Markdown (*.md)")};
}

QString CommentsDialog::askFile(QWidget *parent, const Video &v)
{
    QString filter;
    QString path = QFileDialog::getSaveFileName(parent, QObject::tr("Export comments"), QDir::home().filePath(exportName(v) + u".txt"_s),
                                                filters().join(u";;"_s), &filter);
    if (path.isEmpty())
        return path;
    static const QRegularExpression suffix(u"\\*\\.(\\w+)"_s);
    const QString want = suffix.match(filter).captured(1), has = QFileInfo(path).suffix().toLower();
    if (!want.isEmpty() && has != want && QStringList {u"txt"_s, u"csv"_s, u"json"_s, u"md"_s, QString()}.contains(has) && (has.isEmpty() || has == "txt"_L1)) {
        const QString other = (has.isEmpty() ? path : path.chopped(4)) + '.'_L1 + want; // the kind was chosen, the name kept its old ending
        if (!QFileInfo::exists(other)) // never over a file nobody was asked about
            path = other;
    }
    return path;
}

void CommentsDialog::ask(QWidget *parent, const Video &v, const QString &key)
{
    auto *d = new SaveCommentsDialog(parent->window(), v, key);
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->open();
}

void CommentsDialog::askLink(QWidget *parent)
{
    const QString clip = QGuiApplication::clipboard()->text();
    bool ok = false;
    const QString t = QInputDialog::getText(parent->window(), QObject::tr("Save comments"), QObject::tr("YouTube link:"), QLineEdit::Normal,
                                            YouTube::parseLink(clip).isEmpty() ? QString() : clip.trimmed(), &ok);
    if (!ok)
        return;
    Video v;
    v.id = YouTube::parseLink(t);
    if (v.id.isEmpty() && YouTube::isReal(t.trimmed()))
        v.id = t.trimmed();
    v.title = v.id;
    if (v.id.isEmpty())
        Q_EMIT Library::self().notice(QObject::tr("No YouTube link found"), {});
    else
        ask(parent, v);
}

void CommentsDialog::addTo(QMenu *m, const Video &v, QWidget *owner)
{
    if (v.kind != Video::Video_ || v.id.isEmpty() || v.live || v.upcoming)
        return;
    auto *a = m->addAction(Glyphs::theme("dialog-messages"),
                           CommentArchive::self().fetching(v.id) ? QObject::tr("Saving comments…") : QObject::tr("Save comments…"));
    a->setEnabled(!CommentArchive::self().fetching(v.id));
    QObject::connect(a, &QAction::triggered, owner, [owner, v] { ask(owner, v); });
}
