// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/CommentsPanel.h"

#include "app/PictureFolder.h"
#include "data/CommentArchive.h"
#include "data/Library.h"
#include "dialogs/CommentsDialog.h"
#include "services/Engine.h"
#include "theme/Glyphs.h"
#include "widgets/Common.h"
#include "widgets/FlowLayout.h"
#include "widgets/RichText.h"
#include "widgets/VideoCards.h"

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

#include <algorithm>
#include <numeric>
using namespace Qt::StringLiterals;

static const QString me = QStringLiteral("You");

/// A comment of one's own, as it looks until it is loaded again.
static Comment mineNow(const QString &text)
{
    Comment c;
    const Account a = Engine::live() ? Engine::self().current() : Account();
    c.author = a.name.isEmpty() ? me : a.name;
    c.photo = a.image;
    c.text = text;
    c.age = QObject::tr("just now");
    c.mine = true;
    return c;
}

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
            m_edit->insertPlainText(Sample::duration(now()) + ' '_L1);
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

// ---------------------------------------------------------------- what is sent to YouTube

static QString explain(const QString &error)
{
    if (error.contains("permission"_L1, Qt::CaseInsensitive) || error.contains("failed to post"_L1, Qt::CaseInsensitive) || error.contains("403"_L1))
        return QObject::tr("YouTube did not accept it. Your account may not have a channel yet, or writing is limited under this video.");
    return error;
}

void CommentActions::create(QObject *owner, const Video &v, const QString &parent, const QString &text, std::function<void(QString, QString)> done)
{
    QJsonObject p {{u"videoId"_s, v.id}, {u"text"_s, text}};
    if (!parent.isEmpty())
        p[u"parentId"_s] = parent;
    Engine::self().call(parent.isEmpty() ? u"commentCreate"_s : u"commentReply"_s, p, owner,
                        [v, parent, text, done](const QJsonObject &o, const QString &error) {
                            const QString id = o["id"_L1].toString();
                            if (error.isEmpty() && !id.isEmpty())
                                Library::self().wrote({id, parent, text, v, QDateTime::currentSecsSinceEpoch()});
                            done(id, error.isEmpty() ? QString() : explain(error));
                        });
}

void CommentActions::remove(QObject *owner, const QString &video, const QString &id, std::function<void(QString)> done)
{
    Engine::self().act(u"commentDelete"_s, {{u"videoId"_s, video}, {u"id"_s, id}}, [owner = QPointer(owner), id, done](const QString &error) {
        if (error.isEmpty())
            Library::self().unwrote(id);
        if (owner && done)
            done(error);
    });
}

void CommentActions::replace(QWidget *owner, const Video &v, const QString &id, const QString &parent, const QString &text,
                             std::function<void(QString, QString)> done)
{
    // YouTube tells other programs no way to change a comment in place.
    auto *q
        = new QMessageBox(QMessageBox::Question, QObject::tr("Replace the comment?"),
                          QObject::tr("The new text is posted and the old comment is deleted. Its likes and replies are lost."), QMessageBox::Cancel, owner);
    q->setAttribute(Qt::WA_DeleteOnClose);
    QPushButton *go = q->addButton(QObject::tr("Replace"), QMessageBox::AcceptRole);
    QObject::connect(go, &QPushButton::clicked, owner, [owner, v, id, parent, text, done] {
        create(owner, v, parent, text, [owner, v, id, done](const QString &now, const QString &error) {
            if (!error.isEmpty()) {
                Q_EMIT Library::self().notice(QObject::tr("Not replaced: %1").arg(error), {});
                return;
            }
            remove(owner, v.id, id, {});
            if (done)
                done(now, {});
        });
    });
    q->open();
}

static Comment fromEngine(const QJsonObject &o)
{
    Comment c;
    c.id = o["id"_L1].toString();
    c.author = o["author"_L1].toString();
    c.text = o["text"_L1].toString();
    c.age = o["age"_L1].toString();
    c.photo = o["photo"_L1].toString();
    c.likesText = o["likes"_L1].toString();
    c.repliesText = o["replies"_L1].toString();
    c.repliesKey = o["repliesKey"_L1].toString();
    c.vote = o["liked"_L1].toBool() ? 1 : 0;
    c.mine = Library::self().isMine(c.id);
    return c;
}

CommentItem::CommentItem(Comment *thread, int reply, const QString &channel, const QString &liveVideo, double duration, QWidget *parent, const QString &title)
    : QWidget(parent)
    , m_thread(thread)
    , m_index(reply)
    , m_channel(channel)
    , m_live(liveVideo)
    , m_title(title)
    , m_duration(duration)
{
    const Comment &c = data();
    const bool top = reply < 0;
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 6, 0, 2);
    row->setSpacing(10);
    m_pic = new QLabel;
    const int size = top ? 36 : 26;
    m_pic->setFixedSize(size, size);
    const QString letter = c.author.startsWith('@'_L1) ? c.author.mid(1) : c.author;
    m_pic->setPixmap(Thumbs::self().avatar(c.photo, letter, size, devicePixelRatioF()));
    if (!c.photo.isEmpty())
        connect(&Thumbs::self(), &Thumbs::arrived, this, [this, photo = c.photo, letter, size](const QString &u) {
            if (u == photo)
                m_pic->setPixmap(Thumbs::self().avatar(photo, letter, size, devicePixelRatioF()));
        });
    PictureFolder::attach(m_pic,
                          [this] { return PictureFolder::Person {data().photo, data().author, data().author.startsWith('@'_L1) ? data().author : QString()}; });
    row->addWidget(m_pic, 0, Qt::AlignTop);
    auto *col = new QVBoxLayout;
    col->setSpacing(3);
    row->addLayout(col, 1);

    if (c.pinned) {
        auto *pin = new QLabel(tr("Pinned by %1").arg(channel));
        pin->setForegroundRole(QPalette::PlaceholderText);
        QFont f = pin->font();
        f.setPointSizeF(f.pointSizeF() * 0.85);
        pin->setFont(f);
        col->addWidget(pin);
    }
    const bool creator = !channel.isEmpty()
        && (c.author == channel || (c.author.startsWith('@'_L1) && c.author.mid(1).compare(QString(channel).remove(' '_L1), Qt::CaseInsensitive) == 0));
    auto *name = new QLabel(u"<b>%1</b>%2 <small>%3</small>"_s.arg(
        c.author.toHtmlEscaped(), creator ? u" <small>· %1 ·</small>"_s.arg(tr("creator")) : QString(), c.age.toHtmlEscaped()));
    col->addWidget(name);

    m_text = new RichText;
    m_text->setDuration(duration);
    m_text->setFormatted(true);
    QSizePolicy sp(QSizePolicy::Ignored, QSizePolicy::Minimum);
    sp.setHeightForWidth(true);
    m_text->setSizePolicy(sp);
    connect(m_text, &RichText::seek, this, &CommentItem::seek);
    connect(m_text, &RichText::seekLikely, this, &CommentItem::seekLikely);
    col->addWidget(m_text);
    m_readMore = flatButton(nullptr, tr("Read more"));
    connect(m_readMore, &QToolButton::clicked, this, [this] {
        m_open = !m_open;
        refresh();
    });
    col->addWidget(m_readMore, 0, Qt::AlignLeft);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(2);
    m_like = flatButton(nullptr, {}, tr("Like"));
    m_like->setIcon(Glyphs::icon(Glyphs::ThumbUp));
    m_like->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_dislike = flatButton(nullptr, {}, tr("Dislike"));
    m_dislike->setIcon(Glyphs::icon(Glyphs::ThumbDown));
    for (auto *b : {m_like, m_dislike})
        b->setCheckable(true);
    connect(m_like, &QToolButton::clicked, this, [this] { vote(1); });
    connect(m_dislike, &QToolButton::clicked, this, [this] { vote(-1); });
    m_reply = flatButton(nullptr, tr("Reply"));
    connect(m_reply, &QToolButton::clicked, this, [this, top] {
        if (!allowed())
            return;
        if (top)
            openReply({});
        else
            Q_EMIT replyTo(data().author);
    });
    actions->addWidget(m_like);
    actions->addWidget(m_dislike);
    actions->addWidget(m_reply);
    if (c.hearted) {
        auto *heart = new QLabel(u"♥"_s);
        heart->setToolTip(tr("Liked by %1").arg(channel));
        QPalette p = heart->palette();
        p.setColor(QPalette::WindowText, p.color(QPalette::Highlight));
        heart->setPalette(p);
        actions->addWidget(heart);
    }
    actions->addStretch();
    m_more = flatButton("overflow-menu", {}, tr("More"));
    if (m_more->icon().isNull())
        m_more->setText(u"⋮"_s);
    m_more->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(m_more);
    connect(menu->addAction(Glyphs::theme("edit-copy"), tr("Copy text")), &QAction::triggered, this,
            [this] { QGuiApplication::clipboard()->setText(data().text); });
    if (c.mine) {
        connect(menu->addAction(Glyphs::theme("document-edit"), tr("Edit…")), &QAction::triggered, this, &CommentItem::edit);
        connect(menu->addAction(Glyphs::theme("edit-delete"), tr("Delete")), &QAction::triggered, this, &CommentItem::removed);
    }
    m_more->setMenu(menu);
    actions->addWidget(m_more);
    col->addLayout(actions);

    if (top) {
        m_toggle = flatButton(nullptr, {});
        m_toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        connect(m_toggle, &QToolButton::clicked, this, [this] {
            if (!m_live.isEmpty() && !m_fetched && !m_replies->isVisibleTo(this))
                fetchReplies(m_thread->repliesKey);
            else
                expandReplies(!m_replies->isVisibleTo(this));
        });
        col->addWidget(m_toggle, 0, Qt::AlignLeft);
        m_replies = new QWidget;
        m_replyList = new QVBoxLayout(m_replies);
        m_replyList->setContentsMargins(0, 0, 0, 0);
        m_replyList->setSpacing(0);
        m_replies->hide();
        col->addWidget(m_replies);
        m_composer = new Composer(tr("Add a reply…"), tr("Reply"), false);
        m_composer->hide();
        connect(m_composer, &Composer::canceled, m_composer, &QWidget::hide);
        if (!m_live.isEmpty())
            m_composer->setDraftKey(m_live + '/'_L1 + m_thread->id);
        connect(m_composer, &Composer::posted, this, [this](const QString &t) {
            const auto show = [this](const Comment &reply) {
                m_thread->replies << reply;
                m_composer->done();
                m_composer->hide();
                rebuildReplies();
                expandReplies(true);
                Q_EMIT changed();
            };
            if (m_live.isEmpty()) {
                show(mineNow(t));
                return;
            }
            m_composer->setEnabled(false);
            Video v;
            v.id = m_live;
            v.channel = m_channel;
            v.title = m_title;
            CommentActions::create(this, v, m_thread->id, t, [this, show, t](const QString &id, const QString &error) {
                m_composer->setEnabled(true);
                if (!error.isEmpty()) { // keep what was written
                    m_composer->show();
                    m_composer->begin(t);
                    Q_EMIT Library::self().notice(tr("Reply not posted: %1").arg(error), {});
                    return;
                }
                Comment posted = mineNow(t);
                posted.id = id;
                posted.mine = !id.isEmpty();
                if (!m_fetched && !m_thread->repliesKey.isEmpty() && !m_thread->repliesText.isEmpty()) { // the others come first, then this one
                    m_pending = posted;
                    m_composer->done();
                    m_composer->hide();
                    fetchReplies(m_thread->repliesKey);
                    return;
                }
                show(posted);
            });
        });
        col->addWidget(m_composer);
        rebuildReplies();
    }
    refresh();
}

void CommentItem::refresh()
{
    const Comment &c = data();
    m_long = c.text.size() > 260;
    m_text->setPlain(m_long && !m_open ? c.text.left(230).trimmed() + u"…"_s : c.text);
    m_readMore->setVisible(m_long);
    m_readMore->setText(m_open ? tr("Show less") : tr("Read more"));
    m_like->setChecked(c.vote > 0);
    m_dislike->setChecked(c.vote < 0);
    const int n = c.likes + (c.vote > 0);
    m_like->setText(!c.likesText.isEmpty() ? c.likesText : n ? QString::number(n) : QString());
}

QList<double> CommentItem::times() const
{
    return RichText::times(data().text, m_duration);
}

void CommentItem::setCurrent(bool on)
{
    m_current = on;
    update();
}

void CommentItem::paintEvent(QPaintEvent *)
{
    if (!m_current)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QColor c = palette().color(QPalette::Highlight);
    c.setAlphaF(0.18f);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawRoundedRect(rect().adjusted(0, 2, 0, 0), 8, 8);
}

bool CommentItem::allowed()
{
    if (m_live.isEmpty() || Engine::self().signedIn())
        return true;
    Q_EMIT Library::self().notice(tr("Sign in to like and reply"), {});
    return false;
}

void CommentItem::vote(int v)
{
    if (!allowed()) {
        refresh();
        return;
    }
    const int before = data().vote;
    data().vote = before == v ? 0 : v;
    refresh();
    if (m_live.isEmpty())
        return;
    // The engine toggles through the comment's own thread; replies may come without a key.
    const QString key = data().repliesKey;
    const auto undo = [this, before] {
        data().vote = before;
        refresh();
    };
    if (key.isEmpty()) {
        undo();
        Q_EMIT Library::self().notice(tr("This comment cannot be rated here"), {});
        return;
    }
    Engine::self().act(v > 0 ? u"commentLike"_s : u"commentDislike"_s, {{u"key"_s, key}}, [self = QPointer(this), undo](const QString &error) {
        if (self && !error.isEmpty())
            undo();
    });
}

void CommentItem::fetchReplies(const QString &key)
{
    if (m_loading || key.isEmpty())
        return;
    m_loading = true;
    m_toggle->setText(tr("Loading…"));
    Engine::self().call(u"comments"_s, {{u"key"_s, key}}, this, [this](const QJsonObject &o, const QString &error) {
        m_loading = false;
        if (!error.isEmpty()) {
            m_toggle->setText(tr("Could not load replies. Try again"));
            return;
        }
        m_fetched = true;
        QList<Comment> got;
        const auto list = o["comments"_L1].toArray();
        for (const auto &c : list)
            if (Comment r = fromEngine(c.toObject()); r.id != m_thread->id) // the thread repeats its own head
                got << r;
        QSet<QString> have;
        for (const Comment &r : std::as_const(m_thread->replies))
            have.insert(r.id);
        for (const Comment &r : std::as_const(got))
            if (r.id.isEmpty() || !have.contains(r.id)) {
                have.insert(r.id);
                m_thread->replies << r;
            }
        if (!m_pending.text.isEmpty()) {
            if (!have.contains(m_pending.id) || m_pending.id.isEmpty())
                m_thread->replies << m_pending;
            m_pending = {};
            Q_EMIT changed();
        }
        m_nextReplies = o["next"_L1].toString();
        rebuildReplies();
        expandReplies(true);
    });
}

void CommentItem::openReply(const QString &mention)
{
    m_composer->show();
    const QString at = mention.isEmpty() ? QString() : (mention.startsWith('@'_L1) ? mention : '@'_L1 + mention) + ' '_L1;
    if (!at.isEmpty() && !m_composer->edit()->toPlainText().trimmed().isEmpty() && !m_composer->edit()->toPlainText().contains(at.trimmed()))
        m_composer->edit()->setPlainText(at + m_composer->edit()->toPlainText());
    m_composer->begin(at);
    QTimer::singleShot(30, this, [this] { // what is being written is in view
        for (QWidget *w = parentWidget(); w; w = w->parentWidget())
            if (auto *a = qobject_cast<QScrollArea *>(w)) {
                a->ensureWidgetVisible(m_composer, 0, 20);
                break;
            }
    });
}

/// The words go back into a box; sending replaces the comment.
void CommentItem::edit()
{
    if (m_editor)
        return;
    m_editor = new Composer(tr("Change the comment…"), tr("Save"), false);
    static_cast<QVBoxLayout *>(static_cast<QHBoxLayout *>(layout())->itemAt(1)->layout())->insertWidget(1, m_editor);
    m_text->hide();
    m_editor->begin(data().text);
    const auto close = [this] {
        m_text->show();
        m_editor->hide();
        m_editor->deleteLater();
        m_editor = nullptr;
    };
    connect(m_editor, &Composer::canceled, this, close, Qt::QueuedConnection);
    connect(
        m_editor, &Composer::posted, this,
        [this, close](const QString &t) {
            if (m_live.isEmpty()) {
                data().text = t;
                refresh();
                close();
                return;
            }
            Video v;
            v.id = m_live;
            v.channel = m_channel;
            v.title = m_title;
            CommentActions::replace(this, v, data().id, m_index < 0 ? QString() : m_thread->id, t, [this, t](const QString &id, const QString &) {
                data().id = id;
                data().text = t;
                data().likesText.clear();
                refresh();
            });
            close();
        },
        Qt::QueuedConnection);
}

void CommentItem::expandReplies(bool on)
{
    m_replies->setVisible(on);
    const int n = int(m_thread->replies.size());
    const bool more = !m_live.isEmpty() && !m_thread->repliesText.isEmpty();
    m_toggle->setVisible(n > 0 || more);
    m_toggle->setText(more && m_thread->repliesText.contains(QRegularExpression(u"\\d"_s)) ? m_thread->repliesText
                          : n == 1                                                         ? tr("1 reply")
                                                                                           : tr("%1 replies").arg(n));
    m_toggle->setIcon(Glyphs::theme(on ? "arrow-up" : "arrow-down"));
}

int CommentItem::matches(const QStringList &words) const
{
    const auto in = [&](const Comment &c) {
        return std::all_of(words.begin(), words.end(), [&](const QString &w) {
            return w.startsWith('@'_L1) ? c.author.contains(w, Qt::CaseInsensitive)
                                        : c.text.contains(w, Qt::CaseInsensitive) || c.author.contains(w, Qt::CaseInsensitive);
        });
    };
    if (in(*m_thread))
        return 2;
    return std::any_of(m_thread->replies.begin(), m_thread->replies.end(), in) ? 1 : 0;
}

/// One reply, and under it the thread of those who joined in there.
void CommentItem::addReply(int i, const ReplyTree &tree, QVBoxLayout *to, int depth)
{
    auto *r = new CommentItem(m_thread, i, m_channel, m_live, m_duration, nullptr, m_title);
    connect(r, &CommentItem::seek, this, &CommentItem::seek);
    connect(r, &CommentItem::seekLikely, this, &CommentItem::seekLikely);
    connect(r, &CommentItem::replyTo, this, &CommentItem::openReply);
    connect(
        r, &CommentItem::removed, this,
        [this, i] {
            const auto drop = [this, i] {
                m_thread->replies.removeAt(i);
                rebuildReplies();
                Q_EMIT changed();
            };
            if (m_live.isEmpty())
                drop();
            else
                CommentActions::remove(this, m_live, m_thread->replies[i].id, [drop](const QString &e) {
                    if (e.isEmpty())
                        drop();
                });
        },
        Qt::QueuedConnection); // the menu that asked belongs to what gets deleted
    to->addWidget(r);
    const QList<int> below = tree.under.value(i);
    if (below.isEmpty())
        return;
    const int n = tree.inside(i);
    const QStringList who = tree.people(i, m_thread->replies);
    const QString key = m_thread->replies[i].id.isEmpty() ? QString::number(i) : m_thread->replies[i].id;
    auto *box = new QWidget;
    auto *line = new QHBoxLayout(box);
    line->setContentsMargins(depth < 4 ? 14 : 0, 0, 0, 0); // no deeper than one can read
    line->setSpacing(8);
    auto *bar = new QFrame; // what belongs together
    bar->setFixedWidth(2);
    bar->setFrameShape(QFrame::NoFrame);
    bar->setAutoFillBackground(true);
    QPalette p = bar->palette();
    QColor c = palette().color(QPalette::Highlight);
    c.setAlphaF(0.45f);
    p.setColor(QPalette::Window, c);
    bar->setPalette(p);
    line->addWidget(bar);
    auto *inner = new QVBoxLayout;
    inner->setContentsMargins(0, 0, 0, 0);
    inner->setSpacing(0);
    line->addLayout(inner, 1);
    const QString names = who.size() == 1 ? who.first()
        : who.size() == 2                 ? tr("%1 and %2").arg(who[0], who[1])
                                          : tr("%1, %2 and %3 more").arg(who.value(0), who.value(1)).arg(who.size() - 2);
    const QString words = n == 1 ? tr("1 reply · %1").arg(names) : tr("%1 replies · %2").arg(n).arg(names);
    auto *toggle = flatButton("arrow-down", words);
    toggle->setObjectName(u"thread"_s);
    toggle->setToolTip(who.join(u", "_s));
    const auto show = [box, toggle](bool on) {
        box->setVisible(on);
        toggle->setIcon(Glyphs::theme(on ? "arrow-up" : "arrow-down"));
    };
    connect(toggle, &QToolButton::clicked, this, [this, box, show, key] {
        const bool on = !box->isVisibleTo(box->parentWidget());
        on ? void(m_openThreads.insert(key)) : void(m_openThreads.remove(key));
        show(on);
    });
    auto *left = new QHBoxLayout;
    left->setContentsMargins(32, 0, 0, 0);
    left->addWidget(toggle);
    left->addStretch();
    to->addLayout(left);
    to->addWidget(box);
    for (int k : below)
        addReply(k, tree, inner, depth + 1);
    show(m_openThreads.contains(key));
}

void CommentItem::rebuildReplies()
{
    const std::function<void(QLayout *)> empty = [&empty](QLayout *l) {
        while (QLayoutItem *i = l->takeAt(0)) {
            if (QWidget *w = i->widget()) {
                w->hide();
                w->deleteLater();
            } else if (i->layout()) {
                empty(i->layout());
            }
            delete i;
        }
    };
    empty(m_replyList);
    const ReplyTree tree = ReplyTree::build(m_thread->author, m_thread->replies);
    for (int i : tree.root)
        addReply(i, tree, m_replyList, 0);
    if (!m_nextReplies.isEmpty()) {
        auto *b = flatButton("arrow-down", tr("More replies"));
        connect(b, &QToolButton::clicked, this, [this] { fetchReplies(m_nextReplies); }, Qt::QueuedConnection);
        m_replyList->addWidget(b);
    }
    expandReplies(m_replies->isVisibleTo(this));
}

CommentsPanel::CommentsPanel(QWidget *parent)
    : QWidget(parent)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(6, 8, 0, 0);
    auto *head = new QHBoxLayout;
    m_count = new QLabel;
    QFont f = m_count->font();
    f.setBold(true);
    m_count->setFont(f);
    head->addWidget(m_count);
    head->addStretch();
    m_timed = flatButton("clock", tr("Timed"), tr("Only comments about a moment, following the video"));
    m_timed->setCheckable(true);
    m_timed->hide();
    connect(m_timed, &QToolButton::toggled, this, [this](bool on) {
        Q_UNUSED(on)
        filter();
        setPosition(-1);
    });
    head->addWidget(m_timed);
    auto *save = flatButton("document-save", {}, tr("Save or export the comments…"));
    connect(save, &QToolButton::clicked, this, [this] {
        if (!m_video.id.isEmpty())
            CommentsDialog::ask(this, m_video, m_live ? m_key : QString());
    });
    head->addWidget(save);
    m_find = flatButton("search", {}, tr("Search the comments"));
    m_find->setCheckable(true);
    head->addWidget(m_find);
    m_sort = new QComboBox;
    m_sort->addItems({tr("Top"), tr("Newest"), tr("Oldest"), tr("Most liked"), tr("Most replies")});
    m_sort->setToolTip(tr("Sort comments"));
    m_sort->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    head->addWidget(m_sort);
    col->addLayout(head);
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search these comments, or @name"));
    m_search->setClearButtonEnabled(true);
    m_search->hide();
    col->addWidget(m_search);
    m_note = new QLabel;
    m_note->setForegroundRole(QPalette::PlaceholderText);
    m_note->setWordWrap(true);
    m_note->hide();
    col->addWidget(m_note);
    connect(m_find, &QToolButton::toggled, this, [this](bool on) {
        m_search->setVisible(on);
        on ? m_search->setFocus() : m_search->clear();
    });
    auto *typing = new QTimer(this);
    typing->setSingleShot(true);
    typing->setInterval(220);
    connect(m_search, &QLineEdit::textChanged, typing, qOverload<>(&QTimer::start));
    connect(typing, &QTimer::timeout, this, [this] {
        if (!words().isEmpty())
            m_want = qMax(m_want, m_pages + 8); // further than what is shown
        filter();
        goOn();
    });
    m_composer = new Composer(tr("Add a comment…"), tr("Comment"), true);
    m_composer->setClock([this] { return m_position; });
    col->addWidget(m_composer);
    m_area = new QScrollArea;
    seeThrough(m_area);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    col->addWidget(m_area, 1);
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this](int i) { setSort(Sort(i)); });
    connect(m_composer, &Composer::posted, this, [this](const QString &t) {
        if (m_live) {
            if (!Engine::self().signedIn()) {
                m_composer->begin(t);
                Q_EMIT Library::self().notice(tr("Sign in to comment"), {});
                return;
            }
            m_composer->setEnabled(false);
            CommentActions::create(this, m_video, {}, t, [this, t, id = m_video.id](const QString &comment, const QString &error) {
                m_composer->setEnabled(true);
                if (id != m_video.id)
                    return;
                if (!error.isEmpty()) { // keep what was written
                    m_composer->begin(t);
                    Q_EMIT Library::self().notice(tr("Comment not posted: %1").arg(error), {});
                    return;
                }
                m_composer->done();
                Comment c = mineNow(t);
                c.id = comment;
                c.mine = !comment.isEmpty();
                m_list.push_front(c);
                addItem(&m_list.front(), 0);
                m_area->verticalScrollBar()->setValue(0);
                Q_EMIT Library::self().notice(tr("Comment posted"), {});
            });
            return;
        }
        Library::self().comments(m_video).prepend(mineNow(t));
        rebuild();
    });
}

void CommentsPanel::setVideo(const Video &v)
{
    m_video = v;
    m_live = YouTube::isReal(v.id) && Engine::live();
    m_key.clear();
    m_next.clear();
    m_want = 4;
    m_note->hide();
    const QSignalBlocker sorting(m_sort), searching(m_search); // another video starts afresh
    m_sort->setCurrentIndex(Top);
    m_search->clear();
    m_search->hide();
    const QSignalBlocker finding(m_find);
    m_find->setChecked(false);
    m_composer->setVisible(!YouTube::isReal(v.id));
    m_composer->setDraftKey(m_live ? v.id : QString());
    rebuild();
    if (YouTube::isReal(v.id))
        sayCount(m_live ? tr("Loading comments…") : tr("Comments need the SmartTube engine."));
}

void CommentsPanel::setLive(const QString &key)
{
    if (!m_live || (!key.isEmpty() && key == m_key)) // no video yet, or already on it
        return;
    m_key = key;
    if (key.isEmpty()) {
        sayCount(tr("Comments are off for this video."));
        return;
    }
    m_composer->setVisible(true);
    fetch(key, true);
}

void CommentsPanel::problem(const QString &text)
{
    sayCount(text);
    m_count->setWordWrap(true);
}

/// "50 comments", or only the number where there is little room.
void CommentsPanel::sayCount(const QString &text)
{
    m_countText = text;
    static const QRegularExpression number(u"^\\d[\\d.,]*"_s);
    const auto m = number.match(text);
    const bool little = width() < fontMetrics().averageCharWidth() * 56 && m.hasMatch();
    m_count->setText(little ? m.captured() : text);
    m_count->setToolTip(little ? text : QString());
}

QString CommentsPanel::sortedKey(const QString &key, const QString &video, bool newest)
{
    // The key says, packed: these comments of this video, in this order.
    QByteArray raw = QByteArray::fromBase64(QUrl::fromPercentEncoding(key.toLatin1()).toLatin1(), QByteArray::Base64UrlEncoding);
    const QByteArray mark = QByteArray("\x22\x0b", 2) + video.toLatin1() + '\x30';
    const qsizetype at = raw.indexOf(mark);
    if (at < 0 || at + mark.size() >= raw.size())
        return {};
    raw[at + mark.size()] = newest ? 1 : 0;
    return QString::fromLatin1(QUrl::toPercentEncoding(QString::fromLatin1(raw.toBase64(QByteArray::Base64UrlEncoding))));
}

void CommentsPanel::setSort(Sort s)
{
    if (m_sort->currentIndex() != s) {
        m_sort->setCurrentIndex(s); // comes back here
        return;
    }
    if (!m_live) {
        rebuild();
        return;
    }
    if (m_key.isEmpty())
        return;
    if (s < Oldest) { // YouTube's own orders
        const QString key = sortedKey(m_key, m_video.id, s == Newest);
        m_want = 4;
        rebuild();
        m_next.clear();
        collectTimed();
        sayCount(tr("Loading comments…"));
        fetch(s == Top || key.isEmpty() ? m_key : key, true);
        return;
    }
    m_want = qMax(m_want, m_pages + 8); // sorting a handful would say little
    arrange();
    filter();
    goOn();
}

/// What is loaded, in the order that was chosen.
void CommentsPanel::arrange()
{
    if (!m_col)
        return;
    auto all = items();
    const auto how = m_sort->currentIndex();
    const auto value = [how](const CommentItem *i) -> qint64 {
        const Comment &c = *i->thread();
        return how == Oldest ? CommentArchive::ageSeconds(c.age)
            : how == Liked   ? qMax<qint64>(c.likes, CommentArchive::number(c.likesText))
                             : qMax<qint64>(c.replies.size(), CommentArchive::number(c.repliesText));
    };
    QHash<const CommentItem *, qint64> v;
    for (auto *i : std::as_const(all))
        v[i] = value(i);
    std::stable_sort(all.begin(), all.end(), [&](const CommentItem *a, const CommentItem *b) { return v[a] > v[b]; });
    for (int i = 0; i < all.size(); ++i) {
        m_col->removeWidget(all[i]);
        m_col->insertWidget(i, all[i]);
    }
}

QStringList CommentsPanel::words() const
{
    return m_search->text().simplified().split(' '_L1, Qt::SkipEmptyParts);
}

void CommentsPanel::search(const QString &text)
{
    m_find->setChecked(true);
    m_search->setText(text);
}

void CommentsPanel::filter()
{
    const QStringList w = words();
    const auto all = items();
    int shown = 0;
    for (auto *i : all) {
        const int m = w.isEmpty() ? 2 : i->matches(w);
        const bool on = m > 0 && (!m_timed->isChecked() || !i->times().isEmpty());
        i->setVisible(on);
        shown += on;
        if (on && m == 1 && !w.isEmpty())
            i->expandReplies(true); // it is in there
    }
    const bool sorted = m_live && m_sort->currentIndex() >= Oldest;
    m_note->setVisible(!w.isEmpty() || sorted);
    if (!w.isEmpty())
        m_note->setText(m_next.isEmpty() ? tr("%1 of %2 comments").arg(shown).arg(all.size()) : tr("%1 of the %2 loaded so far").arg(shown).arg(all.size()));
    else if (sorted)
        m_note->setText(m_next.isEmpty() ? tr("All %1 comments").arg(all.size()) : tr("Sorted: the %1 loaded so far").arg(all.size()));
    if (m_more)
        m_more->setText(!w.isEmpty() ? tr("Search further") : sorted ? tr("Load more to sort") : tr("More comments"));
}

/// Loads up to what is wanted: a few pages for the moments people talk about, more to search or sort.
void CommentsPanel::goOn()
{
    if (!m_live || m_fetching || m_next.isEmpty() || m_pages >= m_want)
        return;
    const bool asked = !words().isEmpty() || m_sort->currentIndex() >= Oldest;
    QTimer::singleShot(asked || m_pages >= 4 ? 0 : 1500, this, [this, round = m_round] {
        if (round == m_round && !m_fetching && !m_next.isEmpty() && m_pages < m_want)
            fetch(m_next, false);
    });
}

void CommentsPanel::collectTimed()
{
    QList<TimedComment> out;
    const auto all = items();
    for (auto *i : all)
        for (double t : i->times())
            if (t > 0)
                out << TimedComment {t, i->author(), i->photo(), i->text()->plain()};
    std::sort(out.begin(), out.end(), [](const TimedComment &a, const TimedComment &b) { return a.time < b.time; });
    m_moments = out;
    m_timed->setVisible(!out.isEmpty());
    Q_EMIT timedChanged(out);
}

void CommentsPanel::setPosition(double s)
{
    if (s >= 0)
        m_position = s;
    CommentItem *now = nullptr;
    double best = -1;
    if (m_timed->isChecked() && s >= 0) {
        const auto all = items();
        for (auto *i : all)
            for (double t : i->times())
                if (t <= s && s - t < 20 && t > best) {
                    best = t;
                    now = i;
                }
    }
    if (now == m_now)
        return;
    if (m_now && items().contains(m_now))
        m_now->setCurrent(false);
    m_now = now;
    if (now) {
        now->setCurrent(true);
        if (!m_area->underMouse())
            m_area->ensureWidgetVisible(now, 0, 60);
    }
}

void CommentsPanel::fetch(const QString &key, bool first)
{
    if (m_more)
        m_more->setEnabled(false);
    m_fetching = true;
    Engine::self().call(u"comments"_s, {{u"key"_s, key}}, this, [this, first, key, round = m_round](const QJsonObject &o, const QString &error) {
        if (round != m_round || !m_col || !m_more)
            return; // the list has been built anew since
        if (!error.isEmpty()) {
            if (first && m_key == key)
                m_key.clear(); // may be asked again
            sayCount(first ? error : m_countText);
            m_more->setEnabled(true);
            m_fetching = false;
            return;
        }
        sayCount(tr("Comments"));
        const auto list = o["comments"_L1].toArray();
        for (const auto &c : list) {
            m_list.push_back(fromEngine(c.toObject()));
            addItem(&m_list.back());
        }
        m_next = list.isEmpty() ? QString() : o["next"_L1].toString();
        m_more->setVisible(!m_next.isEmpty());
        m_more->setEnabled(true);
        m_fetching = false;
        ++m_pages;
        if (m_list.empty())
            sayCount(tr("No comments yet"));
        if (m_sort->currentIndex() >= Oldest)
            arrange();
        collectTimed();
        filter();
        goOn();
    });
}

void CommentsPanel::addItem(Comment *c, int at)
{
    auto *item = new CommentItem(c, -1, m_video.channel, m_video.id, m_duration, nullptr, m_video.title);
    connect(item, &CommentItem::seek, this, &CommentsPanel::seek);
    connect(item, &CommentItem::seekLikely, this, &CommentsPanel::seekLikely);
    connect(
        item, &CommentItem::removed, this,
        [this, c, item] {
            CommentActions::remove(item, m_video.id, c->id, [item](const QString &e) {
                if (e.isEmpty())
                    item->hide();
            });
        },
        Qt::QueuedConnection);
    m_col->insertWidget(at >= 0 ? at : m_col->count() - 2, item); // before the button and the stretch
}

QList<CommentItem *> CommentsPanel::items() const
{
    return m_area->widget() ? m_area->widget()->findChildren<CommentItem *>(Qt::FindDirectChildrenOnly) : QList<CommentItem *>();
}

void CommentsPanel::count()
{
    qsizetype n = 0;
    for (const Comment &c : std::as_const(Library::self().comments(m_video)))
        n += 1 + c.replies.size();
    sayCount(tr("%1 comments").arg(n));
}

void CommentsPanel::rebuild()
{
    ++m_round;
    m_more = nullptr;
    m_col = nullptr;
    m_now = nullptr;
    m_pages = 0;
    m_fetching = false;
    if (YouTube::isReal(m_video.id)) {
        auto *box = new QWidget;
        m_col = new QVBoxLayout(box);
        m_col->setContentsMargins(0, 0, 6, 8);
        m_more = flatButton("arrow-down", tr("More comments"));
        m_more->hide();
        connect(m_more, &QToolButton::clicked, this, [this] {
            m_want = m_pages + (words().isEmpty() && m_sort->currentIndex() < Oldest ? 1 : 8);
            goOn();
        });
        m_col->addWidget(m_more);
        m_col->addStretch();
        m_area->setWidget(box); // the old items go before the comments they point at
        box->setAutoFillBackground(false);
        m_list.clear();
        return;
    }
    auto &list = Library::self().comments(m_video);
    QList<int> order(list.size());
    std::iota(order.begin(), order.end(), 0);
    const auto how = Sort(m_sort->currentIndex());
    if (how == Oldest) // the list itself is newest first
        std::reverse(order.begin(), order.end());
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        if (how < Oldest && list[a].pinned != list[b].pinned)
            return list[a].pinned;
        if (how < Oldest && list[a].mine != list[b].mine)
            return list[a].mine;
        return how == Top || how == Liked ? list[a].likes > list[b].likes : how == Replied && list[a].replies.size() > list[b].replies.size();
    });
    auto *box = new QWidget;
    auto *col = new QVBoxLayout(box);
    col->setContentsMargins(0, 0, 6, 8);
    for (int i : std::as_const(order)) {
        auto *item = new CommentItem(&list[i], -1, m_video.channel, {}, m_duration);
        connect(item, &CommentItem::seek, this, &CommentsPanel::seek);
        connect(item, &CommentItem::seekLikely, this, &CommentsPanel::seekLikely);
        connect(item, &CommentItem::changed, this, &CommentsPanel::count);
        connect(
            item, &CommentItem::removed, this,
            [this, i] {
                Library::self().comments(m_video).removeAt(i);
                rebuild();
            },
            Qt::QueuedConnection);
        col->addWidget(item);
    }
    col->addStretch();
    m_area->setWidget(box);
    box->setAutoFillBackground(false);
    count();
    collectTimed();
    filter();
}

void CommentsPanel::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    const bool words = width() > fontMetrics().averageCharWidth() * 56; // else only its picture
    m_timed->setToolButtonStyle(words ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
    sayCount(m_countText);
}
