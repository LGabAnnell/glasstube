// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "dialogs/CommentsDialog.h"

#include "data/Library.h"
#include "data/Settings.h"
#include "services/YouTube.h"
#include "theme/Glyphs.h"
#include "widgets/RichText.h"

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
    static const QRegularExpression bad(u"[/\\\\:*?\"<>|\\x00-\\x1f]"_s);
    return QObject::tr("%1 - comments").arg(QString(v.title.isEmpty() ? v.id : v.title).replace(bad, u"_"_s).left(110));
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
    auto *d = new QDialog(parent->window());
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(QObject::tr("Save comments"));
    auto *col = new QVBoxLayout(d);
    auto *title = new QLabel(v.title);
    title->setWordWrap(true);
    title->setTextFormat(Qt::PlainText);
    QFont f = title->font();
    f.setBold(true);
    title->setFont(f);
    col->addWidget(title);
    auto set = appSettings().value("comments/portion", u"first"_s).toString();
    auto *all = new QRadioButton(QObject::tr("The whole comment section"));
    auto *first = new QRadioButton(QObject::tr("The first"));
    auto *part = new QRadioButton(QObject::tr("From number"));
    const auto spin = [](int v) {
        auto *s = new QSpinBox;
        s->setRange(1, 1000000);
        s->setGroupSeparatorShown(true);
        s->setValue(v);
        return s;
    };
    auto *count = spin(appSettings().value("comments/count", 200).toInt());
    auto *from = spin(appSettings().value("comments/from", 1).toInt());
    auto *to = spin(appSettings().value("comments/to", 100).toInt());
    col->addWidget(all);
    auto *r1 = new QHBoxLayout;
    r1->addWidget(first);
    r1->addWidget(count);
    r1->addWidget(new QLabel(QObject::tr("comments")));
    r1->addStretch();
    col->addLayout(r1);
    auto *r2 = new QHBoxLayout;
    r2->addWidget(part);
    r2->addWidget(from);
    r2->addWidget(new QLabel(QObject::tr("to")));
    r2->addWidget(to);
    r2->addStretch();
    col->addLayout(r2);
    auto *replies = new QCheckBox(QObject::tr("With replies, at most"));
    replies->setChecked(appSettings().value("comments/replies", true).toBool());
    auto *each = new QSpinBox;
    each->setRange(0, 100000);
    each->setSpecialValueText(QObject::tr("all"));
    each->setValue(appSettings().value("comments/each", 0).toInt());
    auto *r3 = new QHBoxLayout;
    r3->addWidget(replies);
    r3->addWidget(each);
    r3->addWidget(new QLabel(QObject::tr("for each comment")));
    r3->addStretch();
    col->addSpacing(4);
    col->addLayout(r3);
    auto *hint = new QLabel(
        QObject::tr("They come in YouTube's order, best first: about 40 a second, replies slower. You can stop at any time and keep what has arrived."));
    hint->setWordWrap(true);
    hint->setForegroundRole(QPalette::PlaceholderText);
    col->addWidget(hint);
    (set == "all"_L1 ? all : set == "part"_L1 ? part : first)->setChecked(true);
    const auto enable = [=] {
        count->setEnabled(first->isChecked());
        from->setEnabled(part->isChecked());
        to->setEnabled(part->isChecked());
        each->setEnabled(replies->isChecked());
    };
    for (QAbstractButton *b : std::initializer_list<QAbstractButton *> {all, first, part, replies})
        QObject::connect(b, &QAbstractButton::toggled, d, enable);
    enable();
    auto *box = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto *file = box->addButton(QObject::tr("Export to a file…"), QDialogButtonBox::ActionRole);
    auto *keep = box->addButton(QObject::tr("Save"), QDialogButtonBox::AcceptRole);
    keep->setDefault(true);
    col->addWidget(box);
    QObject::connect(box, &QDialogButtonBox::rejected, d, &QDialog::reject);
    const auto go = [=](bool toFile) {
        CommentArchive::Options o;
        if (first->isChecked())
            o.to = count->value();
        else if (part->isChecked()) {
            o.from = qMin(from->value(), to->value());
            o.to = qMax(from->value(), to->value());
        }
        o.replies = replies->isChecked();
        o.repliesEach = each->value();
        auto s = appSettings();
        s.setValue("comments/portion", all->isChecked() ? u"all"_s : part->isChecked() ? u"part"_s : u"first"_s);
        s.setValue("comments/count", count->value());
        s.setValue("comments/from", from->value());
        s.setValue("comments/to", to->value());
        s.setValue("comments/replies", o.replies);
        s.setValue("comments/each", o.repliesEach);
        if (toFile && (o.file = askFile(d, v)).isEmpty())
            return;
        Q_EMIT Library::self().notice(QObject::tr("Saving comments…"), {});
        CommentArchive::self().fetch(v, o, key);
        d->accept();
    };
    QObject::connect(keep, &QPushButton::clicked, d, [go] { go(false); });
    QObject::connect(file, &QPushButton::clicked, d, [go] { go(true); });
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
