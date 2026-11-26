// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "comments/CommentItem.h"
#include "comments/Composer.h"
#include "comments/ReplyTree.h"
#include "sample/Sample.h"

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

/// A comment that names a moment of the video, to show over it at that moment.
struct TimedComment
{
    double time;
    QString author, photo, text;
};

/// The comments of the video being watched: sorting, searching, threads of replies, writing and timed comments.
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
    class QLayout *buildHeader();
    void addSearch(class QVBoxLayout *col);
    void post(const QString &text);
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
