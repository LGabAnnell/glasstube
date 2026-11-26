// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "notes/NoteEditor.h"

#include "model/Duration.h"
#include "notes/Swatch.h"
#include "widgets/FlatButton.h"
#include "widgets/FlowLayout.h"

#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPlainTextEdit>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

NoteEditor::NoteEditor(QWidget *parent)
    : QWidget(parent)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(0, 2, 0, 4);
    col->setSpacing(4);
    auto *top = new QHBoxLayout;
    top->setSpacing(2);
    m_time = flatButton("chronometer", tr("at 0:00"), tr("Set it to the moment playing now"));
    m_time->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(m_time, &QToolButton::clicked, this, [this] {
        if (m_now) {
            m_note.time = m_now();
            showTime();
        }
    });
    top->addWidget(m_time);
    top->addSpacing(6);
    m_colors = new QButtonGroup(this);
    for (int i = 0; i < Notes::colors(); ++i) {
        auto *s = new Swatch(i);
        m_colors->addButton(s, i);
        top->addWidget(s);
    }
    top->addStretch();
    col->addLayout(top);
    m_text = new QPlainTextEdit;
    m_text->setPlaceholderText(tr("Write a note… #words become tags"));
    m_text->setTabChangesFocus(true);
    m_text->setFixedHeight(m_text->fontMetrics().lineSpacing() * 4 + 14);
    m_text->installEventFilter(this);
    col->addWidget(m_text);
    m_tags = new QLineEdit;
    m_tags->setPlaceholderText(tr("Tags, separated by commas"));
    m_tags->setClearButtonEnabled(true);
    m_tags->installEventFilter(this);
    col->addWidget(m_tags);
    m_known = new QWidget; // tags used before, one click away
    m_knownFlow = new FlowLayout(m_known, 2);
    col->addWidget(m_known);
    auto *row = new QHBoxLayout;
    row->addStretch();
    auto *cancel = flatButton(nullptr, tr("Cancel"));
    auto *ok = flatButton("document-save", tr("Save"), tr("Save (Ctrl+Enter)"));
    row->addWidget(cancel);
    row->addWidget(ok);
    col->addLayout(row);
    connect(cancel, &QToolButton::clicked, this, &NoteEditor::canceled);
    connect(ok, &QToolButton::clicked, this, &NoteEditor::save);
    connect(m_tags, &QLineEdit::textChanged, this, &NoteEditor::suggest);
}

void NoteEditor::begin(const Note &n, std::function<double()> now)
{
    m_note = n;
    m_now = std::move(now);
    m_time->setEnabled(bool(m_now));
    showTime();
    m_colors->button(qBound(0, n.color, Notes::colors() - 1))->setChecked(true);
    m_text->setPlainText(n.text);
    QStringList own = n.tags; // those in the words stay in the words
    for (const QString &t : Notes::tagsIn(n.text))
        own.removeAll(t);
    m_tags->setText(own.join(u", "_s));
    suggest();
    m_text->moveCursor(QTextCursor::End);
}

void NoteEditor::showTime()
{
    m_time->setText(tr("at %1").arg(Duration::clock(m_note.time)));
}

void NoteEditor::suggest()
{
    while (auto *i = m_knownFlow->takeAt(0)) {
        delete i->widget();
        delete i;
    }
    const QStringList have = Notes::parseTags(m_tags->text());
    int n = 0;
    for (const QString &t : Notes::self().tags()) {
        if (have.contains(t, Qt::CaseInsensitive) || n >= 8)
            continue;
        ++n;
        auto *b = flatButton(nullptr, u"#"_s + t, tr("Add this tag"));
        connect(b, &QToolButton::clicked, this, [this, t] {
            QStringList l = Notes::parseTags(m_tags->text());
            l << t;
            m_tags->setText(l.join(u", "_s));
        });
        m_knownFlow->addWidget(b);
    }
    m_known->setVisible(n > 0);
}

Note NoteEditor::note() const
{
    Note n = m_note;
    n.text = m_text->toPlainText().trimmed();
    n.color = qMax(0, m_colors->checkedId());
    n.tags = Notes::parseTags(m_tags->text());
    for (const QString &t : Notes::tagsIn(n.text))
        if (!n.tags.contains(t, Qt::CaseInsensitive))
            n.tags << t;
    return n;
}

void NoteEditor::save()
{
    const Note n = note();
    if (n.text.isEmpty() && n.tags.isEmpty()) {
        m_text->setFocus();
        return;
    }
    Q_EMIT saved(n);
}

bool NoteEditor::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::KeyPress) {
        auto *k = static_cast<QKeyEvent *>(e);
        if ((k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) && (k->modifiers() & Qt::ControlModifier || o == m_tags)) {
            save();
            return true;
        }
        if (k->key() == Qt::Key_Escape) {
            Q_EMIT canceled();
            return true;
        }
    }
    return QWidget::eventFilter(o, e);
}
