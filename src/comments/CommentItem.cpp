// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "comments/CommentItem.h"

#include "comments/CommentsDialog.h"
#include "comments/CommentSources.h"
#include "comments/CommentsPanel.h"
#include "comments/Composer.h"
#include "folders/PictureFolder.h"
#include "library/Library.h"
#include "media/Thumbnails.h"
#include "theme/Glyphs.h"
#include "widgets/FlatButton.h"
#include "widgets/RichText.h"
#include "youtube/Engine.h"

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

using namespace Qt::StringLiterals;

CommentItem::CommentItem(Comment *thread, int reply, const QString &channel, const QString &liveVideo, double duration, QWidget *parent, const QString &title)
    : QWidget(parent)
    , m_thread(thread)
    , m_index(reply)
    , m_channel(channel)
    , m_live(liveVideo)
    , m_title(title)
    , m_duration(duration)
{
    const bool top = reply < 0;
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 6, 0, 2);
    row->setSpacing(10);
    row->addWidget(buildPicture(top), 0, Qt::AlignTop);
    auto *col = new QVBoxLayout;
    col->setSpacing(3);
    row->addLayout(col, 1);
    addHeading(col);
    addText(col);
    col->addLayout(buildActions(top));
    if (top)
        addReplies(col);
    refresh();
}

/// The author's picture; it opens large when clicked.
QLabel *CommentItem::buildPicture(bool top)
{
    const Comment &c = data();
    m_pic = new QLabel;
    const int size = top ? 36 : 26;
    m_pic->setFixedSize(size, size);
    const QString letter = c.author.startsWith('@'_L1) ? c.author.mid(1) : c.author;
    m_pic->setPixmap(Thumbnails::self().avatar(c.photo, letter, size, devicePixelRatioF()));
    if (!c.photo.isEmpty())
        connect(&Thumbnails::self(), &Thumbnails::arrived, this, [this, photo = c.photo, letter, size](const QString &u) {
            if (u == photo)
                m_pic->setPixmap(Thumbnails::self().avatar(photo, letter, size, devicePixelRatioF()));
        });
    PictureFolder::attach(m_pic,
                          [this] { return PictureFolder::Person {data().photo, data().author, data().author.startsWith('@'_L1) ? data().author : QString()}; });
    return m_pic;
}

/// "Pinned by …", then the author, a mark if it is the channel's own, and how long ago.
void CommentItem::addHeading(QVBoxLayout *col)
{
    const Comment &c = data();
    const QString &channel = m_channel;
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
}

void CommentItem::addText(QVBoxLayout *col)
{
    m_text = new RichText;
    m_text->setDuration(m_duration);
    m_text->setFormatted(true);
    QSizePolicy sp(QSizePolicy::Ignored, QSizePolicy::Minimum);
    sp.setHeightForWidth(true);
    m_text->setSizePolicy(sp);
    connect(m_text, &RichText::seek, this, &CommentItem::seek);
    connect(m_text, &RichText::seekLikely, this, &CommentItem::seekLikely);
    col->addWidget(m_text);
    m_readMore = flatButton(nullptr, tr("Read More"));
    connect(m_readMore, &QToolButton::clicked, this, [this] {
        m_open = !m_open;
        refresh();
    });
    col->addWidget(m_readMore, 0, Qt::AlignLeft);
}

/// Like, dislike, reply, the creator's heart and the menu.
QHBoxLayout *CommentItem::buildActions(bool top)
{
    const Comment &c = data();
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
        heart->setToolTip(tr("Liked by %1").arg(m_channel));
        QPalette p = heart->palette();
        p.setColor(QPalette::WindowText, p.color(QPalette::Highlight));
        heart->setPalette(p);
        actions->addWidget(heart);
    }
    actions->addStretch();
    actions->addWidget(buildMoreButton());
    return actions;
}

QToolButton *CommentItem::buildMoreButton()
{
    const Comment &c = data();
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
    return m_more;
}

/// Under a comment: the button that opens its replies, the replies, and the box to write one.
void CommentItem::addReplies(QVBoxLayout *col)
{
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
    connect(m_composer, &Composer::posted, this, &CommentItem::postReply);
    col->addWidget(m_composer);
    rebuildReplies();
}

void CommentItem::showReply(const Comment &reply)
{
    m_thread->replies << reply;
    m_composer->done();
    m_composer->hide();
    rebuildReplies();
    expandReplies(true);
    Q_EMIT changed();
}

/// Sends a reply. Until replies have been loaded, the others are loaded first, then this one goes last.
void CommentItem::postReply(const QString &t)
{
    if (m_live.isEmpty()) {
        showReply(ownComment(t));
        return;
    }
    m_composer->setEnabled(false);
    Video v;
    v.id = m_live;
    v.channel = m_channel;
    v.title = m_title;
    CommentActions::create(this, v, m_thread->id, t, [this, t](const QString &id, const QString &error) {
        m_composer->setEnabled(true);
        if (!error.isEmpty()) { // keep what was written
            m_composer->show();
            m_composer->begin(t);
            Q_EMIT Library::self().notice(tr("Reply not posted: %1").arg(error), {});
            return;
        }
        Comment posted = ownComment(t);
        posted.id = id;
        posted.mine = !id.isEmpty();
        if (!m_fetched && !m_thread->repliesKey.isEmpty() && !m_thread->repliesText.isEmpty()) { // the others come first, then this one
            m_pending = posted;
            m_composer->done();
            m_composer->hide();
            fetchReplies(m_thread->repliesKey);
            return;
        }
        showReply(posted);
    });
}

void CommentItem::refresh()
{
    const Comment &c = data();
    m_long = c.text.size() > 260;
    m_text->setPlain(m_long && !m_open ? c.text.left(230).trimmed() + u"…"_s : c.text);
    m_readMore->setVisible(m_long);
    m_readMore->setText(m_open ? tr("Show Less") : tr("Read More"));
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
            if (Comment r = commentFromEngine(c.toObject()); r.id != m_thread->id) // the thread repeats its own head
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
        auto *b = flatButton("arrow-down", tr("More Replies"));
        connect(b, &QToolButton::clicked, this, [this] { fetchReplies(m_nextReplies); }, Qt::QueuedConnection);
        m_replyList->addWidget(b);
    }
    expandReplies(m_replies->isVisibleTo(this));
}
