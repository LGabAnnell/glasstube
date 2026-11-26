// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "comments/SaveCommentsDialog.h"

#include "comments/CommentArchive.h"
#include "comments/CommentsDialog.h"
#include "library/Library.h"
#include "settings/Settings.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

static QSpinBox *numberBox(int value)
{
    auto *s = new QSpinBox;
    s->setRange(1, 1000000);
    s->setGroupSeparatorShown(true);
    s->setValue(value);
    return s;
}

/// Widgets side by side on one line, then the rest of the line empty.
static QHBoxLayout *line(std::initializer_list<QWidget *> widgets)
{
    auto *l = new QHBoxLayout;
    for (QWidget *w : widgets)
        l->addWidget(w);
    l->addStretch();
    return l;
}

SaveCommentsDialog::SaveCommentsDialog(QWidget *parent, const Video &video, const QString &key)
    : QDialog(parent)
    , m_video(video)
    , m_key(key)
{
    setWindowTitle(tr("Save comments"));
    auto *col = new QVBoxLayout(this);
    auto *title = new QLabel(video.title);
    title->setWordWrap(true);
    title->setTextFormat(Qt::PlainText);
    QFont f = title->font();
    f.setBold(true);
    title->setFont(f);
    col->addWidget(title);
    addPortion(col);
    addReplies(col);
    auto *hint
        = new QLabel(tr("They come in YouTube's order, best first: about 40 a second, replies slower. You can stop at any time and keep what has arrived."));
    hint->setWordWrap(true);
    hint->setForegroundRole(QPalette::PlaceholderText);
    col->addWidget(hint);
    addButtons(col);
    enableChoices();
}

void SaveCommentsDialog::addPortion(QVBoxLayout *col)
{
    m_all = new QRadioButton(tr("The whole comment section"));
    m_first = new QRadioButton(tr("The first"));
    m_part = new QRadioButton(tr("From number"));
    m_count = numberBox(Settings::CommentExport::count.get());
    m_from = numberBox(Settings::CommentExport::from.get());
    m_to = numberBox(Settings::CommentExport::to.get());
    col->addWidget(m_all);
    col->addLayout(line({m_first, m_count, new QLabel(tr("comments"))}));
    col->addLayout(line({m_part, m_from, new QLabel(tr("to")), m_to}));
    const QString portion = Settings::CommentExport::portion.get();
    (portion == "all"_L1 ? m_all : portion == "part"_L1 ? m_part : m_first)->setChecked(true);
    for (QAbstractButton *b : std::initializer_list<QAbstractButton *> {m_all, m_first, m_part})
        connect(b, &QAbstractButton::toggled, this, &SaveCommentsDialog::enableChoices);
}

void SaveCommentsDialog::addReplies(QVBoxLayout *col)
{
    m_replies = new QCheckBox(tr("With replies, at most"));
    m_replies->setChecked(Settings::CommentExport::replies.get());
    m_each = new QSpinBox;
    m_each->setRange(0, 100000);
    m_each->setSpecialValueText(tr("all"));
    m_each->setValue(Settings::CommentExport::repliesEach.get());
    col->addSpacing(4);
    col->addLayout(line({m_replies, m_each, new QLabel(tr("for each comment"))}));
    connect(m_replies, &QAbstractButton::toggled, this, &SaveCommentsDialog::enableChoices);
}

void SaveCommentsDialog::addButtons(QVBoxLayout *col)
{
    auto *box = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto *file = box->addButton(tr("Export to a file…"), QDialogButtonBox::ActionRole);
    auto *keep = box->addButton(tr("Save"), QDialogButtonBox::AcceptRole);
    keep->setDefault(true);
    col->addWidget(box);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(keep, &QPushButton::clicked, this, [this] { start(false); });
    connect(file, &QPushButton::clicked, this, [this] { start(true); });
}

/// Only the numbers that belong to the choice made can be changed.
void SaveCommentsDialog::enableChoices()
{
    m_count->setEnabled(m_first->isChecked());
    m_from->setEnabled(m_part->isChecked());
    m_to->setEnabled(m_part->isChecked());
    m_each->setEnabled(m_replies->isChecked());
}

/// The next time, the same choices.
void SaveCommentsDialog::remember()
{
    Settings::CommentExport::portion.set(m_all->isChecked() ? u"all"_s : m_part->isChecked() ? u"part"_s : u"first"_s);
    Settings::CommentExport::count.set(m_count->value());
    Settings::CommentExport::from.set(m_from->value());
    Settings::CommentExport::to.set(m_to->value());
    Settings::CommentExport::replies.set(m_replies->isChecked());
    Settings::CommentExport::repliesEach.set(m_each->value());
}

void SaveCommentsDialog::start(bool toFile)
{
    CommentArchive::Options o;
    if (m_first->isChecked()) {
        o.to = m_count->value();
    } else if (m_part->isChecked()) {
        o.from = qMin(m_from->value(), m_to->value());
        o.to = qMax(m_from->value(), m_to->value());
    }
    o.replies = m_replies->isChecked();
    o.repliesEach = m_each->value();
    remember();
    if (toFile && (o.file = CommentsDialog::askFile(this, m_video)).isEmpty())
        return;
    Q_EMIT Library::self().notice(tr("Saving comments…"), {});
    CommentArchive::self().fetch(m_video, o, m_key);
    accept();
}
