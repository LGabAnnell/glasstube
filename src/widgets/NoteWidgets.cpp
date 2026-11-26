// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/NoteWidgets.h"

#include "data/Library.h"
#include "theme/Glyphs.h"
#include "widgets/Common.h"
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

Swatch::Swatch(int color, QWidget *parent)
    : QAbstractButton(parent)
    , m_color(color)
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setToolTip(Notes::colorName(color));
    setAccessibleName(Notes::colorName(color));
    setFocusPolicy(Qt::TabFocus);
}

void Swatch::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(3, 3, -3, -3);
    if (isChecked() || hasFocus()) {
        p.setPen(QPen(palette().color(isChecked() ? QPalette::WindowText : QPalette::Highlight), 2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QRectF(rect()).adjusted(1, 1, -1, -1));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(Notes::color(m_color));
    p.drawEllipse(isChecked() ? r.adjusted(1.5, 1.5, -1.5, -1.5) : r);
}

// ---------------------------------------------------------------- editor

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
    m_time->setText(tr("at %1").arg(Sample::duration(m_note.time)));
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

// ---------------------------------------------------------------- row

void removeNote(const Note &n)
{
    Notes::self().remove(n.id);
    Q_EMIT Library::self().notice(QObject::tr("Note deleted"), [n] { Notes::self().restore(n); });
}

NoteRow::NoteRow(const Note &n, QWidget *parent)
    : QWidget(parent)
    , m_note(n)
{
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(12, 4, 4, 4);
    outer->setSpacing(0);
    m_view = new QWidget;
    auto *col = new QVBoxLayout(m_view);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(2);
    auto *top = new QHBoxLayout;
    top->setSpacing(0);
    auto *marks = new QWidget; // the moment and the tags, on as many lines as they need
    auto *flow = new FlowLayout(marks, 0);
    marks->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto *time = new QToolButton;
    time->setAutoRaise(true);
    time->setText(Sample::duration(n.time));
    time->setToolTip(tr("Play from here"));
    time->setCursor(Qt::PointingHandCursor);
    time->setForegroundRole(QPalette::Highlight);
    QFont bold = time->font();
    bold.setBold(true);
    time->setFont(bold);
    connect(time, &QToolButton::clicked, this, [this] { Q_EMIT seek(m_note.time); });
    flow->addWidget(time);
    for (const QString &t : n.tags) {
        auto *b = new QToolButton;
        b->setAutoRaise(true);
        b->setText(u"#"_s + t);
        b->setToolTip(tr("Notes with this tag"));
        b->setCursor(Qt::PointingHandCursor);
        b->setForegroundRole(QPalette::PlaceholderText);
        connect(b, &QToolButton::clicked, this, [this, t] { Q_EMIT tagClicked(t); });
        flow->addWidget(b);
    }
    top->addWidget(marks, 1);
    m_more = flatButton("overflow-menu", {}, tr("More"));
    if (m_more->icon().isNull())
        m_more->setText(u"⋮"_s);
    QSizePolicy keep = m_more->sizePolicy();
    keep.setRetainSizeWhenHidden(true);
    m_more->setSizePolicy(keep);
    m_more->hide();
    connect(m_more, &QToolButton::clicked, this, [this] { menu(m_more->mapToGlobal(QPoint(0, m_more->height()))); });
    top->addWidget(m_more);
    col->addLayout(top);
    if (!n.text.isEmpty()) {
        auto *text = new QLabel(n.text);
        text->setTextFormat(Qt::PlainText);
        text->setWordWrap(true);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        text->setContentsMargins(6, 0, 4, 2);
        QSizePolicy wraps = text->sizePolicy(); // keeps its height for its width
        wraps.setHorizontalPolicy(QSizePolicy::Ignored);
        text->setSizePolicy(wraps);
        text->setMinimumWidth(40);
        col->addWidget(text);
    }
    outer->addWidget(m_view);
    setToolTip(Notes::colorName(n.color));
}

void NoteRow::setCurrent(bool on)
{
    if (on != m_current) {
        m_current = on;
        update();
    }
}

bool NoteRow::editing() const
{
    return m_editor && m_editor->isVisible();
}

bool NoteRow::matches(const QString &words) const
{
    const QString all = m_note.text + ' '_L1 + m_note.tags.join(' '_L1) + ' '_L1 + Notes::colorName(m_note.color) + ' '_L1 + m_note.video.title;
    for (const QString &w : words.split(' '_L1, Qt::SkipEmptyParts)) {
        const QString x = w.startsWith('#'_L1) ? w.mid(1) : w;
        if (!x.isEmpty() && !all.contains(x, Qt::CaseInsensitive))
            return false;
    }
    return true;
}

void NoteRow::startEditing()
{
    if (!m_editor) {
        m_editor = new NoteEditor;
        layout()->addWidget(m_editor);
        connect(m_editor, &NoteEditor::canceled, this, [this] {
            m_editor->hide();
            m_view->show();
        });
        connect(m_editor, &NoteEditor::saved, this, [this](const Note &n) {
            m_editor->hide();
            m_view->show();
            Notes::self().change(n); // the list is made again
        });
    }
    m_editor->begin(m_note);
    m_view->hide();
    m_editor->show();
    m_editor->edit()->setFocus();
}

void NoteRow::menu(const QPoint &global)
{
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    connect(m->addAction(Glyphs::theme("media-playback-start"), tr("Play from here")), &QAction::triggered, this, [this] { Q_EMIT seek(m_note.time); });
    connect(m->addAction(Glyphs::theme("document-edit"), tr("Edit")), &QAction::triggered, this, &NoteRow::startEditing);
    QMenu *colors = m->addMenu(tr("Color"));
    for (int i = 0; i < Notes::colors(); ++i) {
        QPixmap dot(16, 16);
        dot.fill(Qt::transparent);
        QPainter p(&dot);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(Notes::color(i));
        p.drawEllipse(2, 2, 12, 12);
        p.end();
        auto *a = colors->addAction(QIcon(dot), Notes::colorName(i));
        a->setCheckable(true);
        a->setChecked(i == m_note.color);
        connect(a, &QAction::triggered, this, [n = m_note, i]() mutable {
            n.color = i;
            Notes::self().change(n);
        });
    }
    connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy")), &QAction::triggered, this,
            [this] { QGuiApplication::clipboard()->setText(u"%1  %2"_s.arg(Sample::duration(m_note.time), m_note.text)); });
    m->addSeparator();
    connect(m->addAction(Glyphs::theme("edit-delete"), tr("Delete")), &QAction::triggered, this, [n = m_note] { removeNote(n); });
    m->popup(global);
}

void NoteRow::contextMenuEvent(QContextMenuEvent *e)
{
    menu(e->globalPos());
}

void NoteRow::enterEvent(QEnterEvent *)
{
    m_more->setVisible(!editing());
}

void NoteRow::leaveEvent(QEvent *)
{
    m_more->hide();
}

void NoteRow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (m_current || underMouse()) {
        QColor c = palette().color(QPalette::Highlight);
        c.setAlphaF(m_current ? 0.18f : 0.08f);
        p.setBrush(c);
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 7, 7);
    }
    p.setBrush(Notes::color(m_note.color));
    p.drawRoundedRect(QRectF(3, 6, 4, height() - 12), 2, 2);
}
