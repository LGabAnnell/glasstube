// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "data/ReplyTree.h"
#include "data/Sample.h"

#include <QPlainTextEdit>
#include <QSet>
#include <QWidget>

#include <functional>
#include <list>
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QToolButton;
class QVBoxLayout;
class RichText;

/// Text box that opens into Cancel / Post. Ctrl+Enter posts, Escape cancels.
class Composer : public QWidget
{
    Q_OBJECT
public:
    Composer(const QString &placeholder, const QString &post, bool collapsible, QWidget *parent = nullptr);
    void begin(const QString &text = {});
    QPlainTextEdit *edit() const { return m_edit; }
    /// Words not sent yet are kept under this name.
    void setDraftKey(const QString &key);
    /// Offers the current time of the video.
    void setClock(std::function<double()> f);
    void done(); // it was sent: the draft can go
    void wrap(QChar mark);
    RichText *preview() const { return m_preview; }
Q_SIGNALS:
    void posted(const QString &text);
    void canceled();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void expand(bool on);
    void submit();
    void fit();
    QPlainTextEdit *m_edit;
    QWidget *m_buttons;
    QPushButton *m_post;
    bool m_collapsible;
    void emoji();
    QString m_draft;
    std::function<double()> now;
    RichText *m_preview;
    QLabel *m_count;
    QToolButton *m_emoji, *m_clock, *m_look;
};

/// Writing under videos, and keeping note of it.
namespace CommentActions
{
/// `parent` empty: a comment of its own. Answers with its id, or an error.
void create(QObject *owner, const Video &v, const QString &parent, const QString &text, std::function<void(QString id, QString error)> done);
void remove(QObject *owner, const QString &video, const QString &id, std::function<void(QString error)> done);
/// Asks first: posts the new text, then deletes the old comment.
void replace(QWidget *owner, const Video &v, const QString &id, const QString &parent, const QString &text,
             std::function<void(QString id, QString error)> done);
}

/// One comment, with likes, its replies and a place to answer.
class CommentItem : public QWidget
{
    Q_OBJECT
public:
    /// `thread` is the top-level comment; `reply` is -1 for that comment itself.
    CommentItem(Comment *thread, int reply, const QString &channel, const QString &liveVideo = {}, double duration = 0, QWidget *parent = nullptr,
                const QString &title = {});
    void edit();
    void expandReplies(bool on);
    const Comment *thread() const { return m_thread; }
    /// How well the words are found: 0 not at all, 1 in a loaded reply only, 2 here.
    int matches(const QStringList &words) const;
    Composer *composer() const { return m_composer; }
    QToolButton *replyButton() const { return m_reply; }
    QList<double> times() const;
    QString author() const { return data().author; }
    QString photo() const { return data().photo; }
    void setCurrent(bool on);
    RichText *text() const { return m_text; }
    QToolButton *repliesToggle() const { return m_toggle; }

Q_SIGNALS:
    void seek(double seconds);
    void seekLikely(double seconds);
    void removed();
    void changed(); // counts
    void replyTo(const QString &author);

private:
    Comment &data() const { return m_index < 0 ? *m_thread : m_thread->replies[m_index]; }
    void refresh();
    void vote(int v);
    void openReply(const QString &mention);
    void rebuildReplies();
    void addReply(int i, const ReplyTree &tree, QVBoxLayout *to, int depth);
    QSet<QString> m_openThreads; // the ids under which a thread is open
    void fetchReplies(const QString &key);
    bool allowed();

    Comment *m_thread;
    int m_index;
    QString m_channel, m_live, m_title, m_nextReplies;
    Comment m_pending;
    Composer *m_editor = nullptr;
    RichText *m_text;
    QLabel *m_pic;
    double m_duration = 0;
    bool m_loading = false, m_fetched = false;
    QToolButton *m_like, *m_dislike, *m_reply, *m_more, *m_toggle = nullptr, *m_readMore;
    QWidget *m_replies = nullptr;
    QVBoxLayout *m_replyList = nullptr;
    Composer *m_composer = nullptr;
    bool m_open = false, m_long = false, m_current = false;

protected:
    void paintEvent(QPaintEvent *) override;
};

struct TimedComment
{
    double time;
    QString author, photo, text;
};

class CommentsPanel : public QWidget
{
    Q_OBJECT
public:
    explicit CommentsPanel(QWidget *parent = nullptr);
    void setVideo(const Video &v);
    /// Real comments, once the engine has told their key (may be empty: comments off).
    void setLive(const QString &key);
    void problem(const QString &text);
    enum Sort { Top, Newest, Oldest, Liked, Replied };
    void setSort(Sort s);
    void search(const QString &text);
    QLineEdit *searchField() const { return m_search; }
    /// The same comments, newest first (or best first).
    static QString sortedKey(const QString &key, const QString &video, bool newest);
    void setDuration(double seconds) { m_duration = seconds; }
    int loaded() const { return int(m_list.size()); }
    const Video &video() const { return m_video; }
    /// Follows playback when "Timed" is chosen.
    void setPosition(double seconds);
    QList<CommentItem *> items() const;
    Composer *composer() const { return m_composer; }

protected:
    void resizeEvent(QResizeEvent *e) override;

Q_SIGNALS:
    void seek(double seconds);
    void seekLikely(double seconds);
    void timedChanged(const QList<TimedComment> &list);

private:
    void collectTimed();
    void rebuild();
    void count();
    void fetch(const QString &key, bool first);
    void addItem(Comment *c, int at = -1);
    bool m_live = false;
    QString m_key, m_next;
    double m_duration = 0, m_position = 0;
    std::list<Comment> m_list; // stable addresses
    class QVBoxLayout *m_col = nullptr;
    QToolButton *m_more = nullptr, *m_timed = nullptr;
    QList<TimedComment> m_moments;
    int m_pages = 0, m_round = 0, m_want = 4;
    bool m_fetching = false;
    void sayCount(const QString &text);
    QString m_countText;
    void arrange();
    void filter();
    void goOn();
    QStringList words() const;
    QLineEdit *m_search;
    QToolButton *m_find;
    QLabel *m_note;
    CommentItem *m_now = nullptr;
    Video m_video;
    QLabel *m_count;
    QComboBox *m_sort;
    Composer *m_composer;
    QScrollArea *m_area;
};
