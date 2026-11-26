// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QColor>
#include <QObject>

/// Something one wrote about a moment of a video.
struct Note
{
    QString id;
    Video video;
    double time = 0;
    QString text;
    QStringList tags;
    int color = 0; // one of Notes::colors()
    qint64 made = 0, changed = 0;
};

/// Every note, kept in notes.json beside the library.
class Notes : public QObject
{
    Q_OBJECT
public:
    static Notes &self();
    const QList<Note> &all() const { return m_all; }
    QList<Note> of(const QString &videoId) const; // in the order of the video
    const Note *find(const QString &id) const;
    QString add(Note n); // its id
    void change(const Note &n);
    void remove(const QString &id);
    void restore(const Note &n); // undoing a removal
    /// Tags in use, the most used first.
    QStringList tags() const;
    int count(const QString &videoId) const;

    static int colors();
    static QColor color(int i);
    static QString colorName(int i);
    /// "#word" in a text, as tags.
    static QStringList tagsIn(const QString &text);
    /// Tags typed with commas or spaces, "#" or not; each once.
    static QStringList parseTags(const QString &text);
    /// Readable, grouped by video, with links to each moment.
    static QString markdown(const QList<Note> &notes);
    static QString plain(const QList<Note> &notes);

Q_SIGNALS:
    void changed();

private:
    Notes();
    void load();
    void save();
    void later();
    QList<Note> m_all;
    class QTimer *m_save;
};
