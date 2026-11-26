// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "model/Video.h"

#include <QWidget>

class Composer;
class QLabel;
class QPaintEvent;
class QToolButton;
class QVBoxLayout;
struct ReplyTree;
class RichText;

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
    QLabel *buildPicture(bool top);
    void addHeading(class QVBoxLayout *col);
    void addText(QVBoxLayout *col);
    class QHBoxLayout *buildActions(bool top);
    QToolButton *buildMoreButton();
    void addReplies(QVBoxLayout *col);
    void showReply(const Comment &reply);
    void postReply(const QString &text);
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
