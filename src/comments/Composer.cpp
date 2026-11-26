// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "comments/Composer.h"

#include "comments/CommentsDialog.h"
#include "comments/CommentsPanel.h"
#include "folders/PictureFolder.h"
#include "library/Library.h"
#include "model/Duration.h"
#include "widgets/FlatButton.h"
#include "widgets/FlowLayout.h"
#include "widgets/RichText.h"

#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidgetAction>

using namespace Qt::StringLiterals;

Composer::Composer(const QString &placeholder, const QString &post, bool collapsible, QWidget *parent)
    : QWidget(parent)
    , m_collapsible(collapsible)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(3);
    m_edit = new QPlainTextEdit;
    m_edit->setPlaceholderText(placeholder);
    m_edit->setTabChangesFocus(true);
    m_edit->installEventFilter(this);
    col->addWidget(m_edit);
    m_preview = new RichText;
    m_preview->setFormatted(true);
    m_preview->setContentsMargins(8, 4, 8, 4);
    m_preview->hide();
    col->addWidget(m_preview);
    m_buttons = new QWidget;
    auto *row = new FlowLayout(m_buttons, 2);
    const auto tool = [&](const char *icon, const QString &letter, const QString &tip, std::function<void()> f) {
        auto *b = flatButton(icon, {}, tip);
        if (b->icon().isNull())
            b->setText(letter);
        b->setFocusPolicy(Qt::NoFocus); // the words keep the cursor
        connect(b, &QToolButton::clicked, this, f);
        row->addWidget(b);
        return b;
    };
    tool("format-text-bold", u"B"_s, tr("Bold (Ctrl+B)"), [this] { wrap('*'_L1); });
    tool("format-text-italic", u"I"_s, tr("Italic (Ctrl+I)"), [this] { wrap('_'_L1); });
    tool("format-text-strikethrough", u"S"_s, tr("Strike through"), [this] { wrap('-'_L1); });
    m_emoji = tool("smiley", u"☺"_s, tr("Emoji"), [this] { emoji(); });
    m_clock = tool("clock", u"⏱"_s, tr("Insert the current time"), [this] {
        if (now)
            m_edit->insertPlainText(Duration::clock(now()) + ' '_L1);
    });
    m_clock->hide();
    m_look = tool("view-visible", u"👁"_s, tr("Preview"), [this] { fit(); });
    m_look->setCheckable(true);
    m_count = new QLabel;
    m_count->setForegroundRole(QPalette::PlaceholderText);
    row->addWidget(m_count);
    auto *cancel = new QPushButton(tr("Cancel"));
    m_post = new QPushButton(post);
    m_post->setToolTip(tr("Ctrl+Enter"));
    row->addWidget(cancel);
    row->addWidget(m_post);
    col->addWidget(m_buttons);
    connect(m_edit, &QPlainTextEdit::textChanged, this, [this] {
        fit();
        Library::self().setDraft(m_draft, m_edit->toPlainText());
    });
    connect(m_post, &QPushButton::clicked, this, &Composer::submit);
    connect(cancel, &QPushButton::clicked, this, [this] {
        m_edit->clear();
        expand(false);
        Q_EMIT canceled();
    });
    expand(!collapsible);
    fit();
}

/// What was begun and not sent comes back with the same video or thread.
void Composer::setDraftKey(const QString &key)
{
    m_draft.clear(); // clearing the words must not clear the draft
    m_edit->setPlainText(Library::self().draft(key));
    m_draft = key;
    expand(!m_edit->toPlainText().isEmpty());
}

void Composer::setClock(std::function<double()> f)
{
    now = std::move(f);
    m_clock->setVisible(bool(now));
}

/// Puts marks around what is selected, or takes them away.
void Composer::wrap(QChar mark)
{
    QTextCursor c = m_edit->textCursor();
    const QString t = c.selectedText();
    if (t.size() > 1 && t.startsWith(mark) && t.endsWith(mark)) {
        c.insertText(t.mid(1, t.size() - 2));
    } else {
        // Spaces stay outside, or YouTube shows the marks as they are.
        const QString core = t.trimmed();
        const qsizetype lead = core.isEmpty() ? 0 : t.indexOf(core);
        c.insertText(t.left(lead) + mark + core + mark + t.mid(lead + core.size()));
        if (core.isEmpty()) {
            c.movePosition(QTextCursor::Left);
            m_edit->setTextCursor(c);
        }
    }
    m_edit->setFocus();
}

void Composer::emoji()
{
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    auto *box = new QWidget;
    auto *grid = new QGridLayout(box);
    grid->setContentsMargins(6, 6, 6, 6);
    grid->setSpacing(1);
    static const QStringList all
        = u"😀 😂 🤣 😊 😍 🥰 😘 😎 🤩 🤔 😅 😭 😢 😡 🥺 😴 😱 🤯 🙄 😇 🤗 🤝 👍 👎 👏 🙏 💪 👀 🔥 ✨ 🎉 💯 ❤️ 🧡 💛 💚 💙 💜 🖤 🤍 💔 ⭐ 🌙 ☀️ 🌹 🍿 🎵 🎮 ⚽ 🚀 🤖 💀 👻 🐱 🐶 ✅ ❌ ❓ ❗ 💡 📌"_s
              .split(' '_L1);
    for (qsizetype i = 0; i < all.size(); ++i) {
        auto *b = new QToolButton;
        b->setText(all[i]);
        b->setAutoRaise(true);
        QFont f = b->font();
        f.setPointSizeF(f.pointSizeF() * 1.3);
        b->setFont(f);
        connect(b, &QToolButton::clicked, m, [this, m, e = all[i]] {
            m_edit->insertPlainText(e);
            m->close();
            m_edit->setFocus();
        });
        grid->addWidget(b, int(i / 10), int(i % 10));
    }
    auto *w = new QWidgetAction(m);
    w->setDefaultWidget(box);
    m->addAction(w);
    m->popup(m_emoji->mapToGlobal(QPoint(0, m_emoji->height())));
}

void Composer::begin(const QString &text)
{
    if (m_edit->toPlainText().trimmed().isEmpty() && !text.isEmpty())
        m_edit->setPlainText(text);
    expand(true);
    m_edit->setFocus();
    m_edit->moveCursor(QTextCursor::End);
}

void Composer::expand(bool on)
{
    m_buttons->setVisible(on || !m_collapsible);
    fit();
}

void Composer::fit()
{
    const QString t = m_edit->toPlainText();
    m_post->setEnabled(!t.trimmed().isEmpty() && t.size() <= 10000);
    m_count->setText(t.size() > 300 ? u"%1 / 10000"_s.arg(t.size()) : QString());
    m_preview->setVisible(m_look->isChecked() && m_buttons->isVisibleTo(this) && !t.trimmed().isEmpty());
    m_preview->setPlain(t);
    const int lines = qBound(m_buttons->isVisibleTo(this) ? 3 : 1, m_edit->document()->blockCount(), 8);
    m_edit->setFixedHeight(lines * m_edit->fontMetrics().lineSpacing() + 16);
}

void Composer::submit()
{
    const QString t = m_edit->toPlainText().trimmed();
    if (t.isEmpty())
        return;
    const QString key = std::exchange(m_draft, QString()); // kept until YouTube has it
    m_edit->clear();
    m_look->setChecked(false);
    expand(false);
    m_draft = key;
    Q_EMIT posted(t);
}

void Composer::done()
{
    Library::self().setDraft(m_draft, {});
}

bool Composer::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::FocusIn)
        expand(true);
    if (e->type() == QEvent::ShortcutOverride) { // letters belong to the words, not to the player
        e->accept();
        return true;
    }
    if (e->type() == QEvent::KeyPress) {
        auto *k = static_cast<QKeyEvent *>(e);
        if ((k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) && k->modifiers() & Qt::ControlModifier) {
            submit();
            return true;
        }
        if (k->modifiers() == Qt::ControlModifier && (k->key() == Qt::Key_B || k->key() == Qt::Key_I)) {
            wrap(k->key() == Qt::Key_B ? '*'_L1 : '_'_L1);
            return true;
        }
        if (k->key() == Qt::Key_Escape) {
            expand(false);
            m_edit->clearFocus();
            Q_EMIT canceled();
            return true;
        }
    }
    return QWidget::eventFilter(o, e);
}
