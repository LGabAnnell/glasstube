// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "comments/CommentsPanel.h"

#include "comments/CommentArchive.h"
#include "comments/CommentItem.h"
#include "comments/CommentsDialog.h"
#include "comments/CommentSources.h"
#include "comments/Composer.h"
#include "folders/PictureFolder.h"
#include "library/Library.h"
#include "widgets/FlatButton.h"
#include "widgets/RichText.h"
#include "widgets/SeeThrough.h"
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
#include <numeric>
using namespace Qt::StringLiterals;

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

CommentsPanel::CommentsPanel(QWidget *parent)
    : QWidget(parent)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(6, 8, 0, 0);
    col->addLayout(buildHeader());
    addSearch(col);
    m_composer = new Composer(tr("Add a comment…"), tr("Comment"), true);
    m_composer->setClock([this] { return m_position; });
    col->addWidget(m_composer);
    m_area = new QScrollArea;
    seeThrough(m_area);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    col->addWidget(m_area, 1);
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this](int i) { setSort(Sort(i)); });
    connect(m_composer, &Composer::posted, this, &CommentsPanel::post);
}

/// How many, timed comments only, saving, searching and sorting.
QLayout *CommentsPanel::buildHeader()
{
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
    return head;
}

/// The search field opens from the header; searching reaches further than what is loaded.
void CommentsPanel::addSearch(QVBoxLayout *col)
{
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
}

/// Made-up videos keep comments here; real ones need the account.
void CommentsPanel::post(const QString &t)
{
    if (!m_live) {
        Library::self().comments(m_video).prepend(ownComment(t));
        rebuild();
        return;
    }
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
        Comment c = ownComment(t);
        c.id = comment;
        c.mine = !comment.isEmpty();
        m_list.push_front(c);
        addItem(&m_list.front(), 0);
        m_area->verticalScrollBar()->setValue(0);
        Q_EMIT Library::self().notice(tr("Comment posted"), {});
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
            m_list.push_back(commentFromEngine(c.toObject()));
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
