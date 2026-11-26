// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QColor>
#include <QLabel>
#include <QObject>

/// What a piece of text points at.
struct Link
{
    enum Kind { None, Seek, Video, List, Channel, Handle, Tag, Web };
    Kind kind = None;
    QString id; // video, playlist or channel id, handle, tag
    double seconds = -1; // for Seek, and Video with a time
    QString url; // the real address, for showing and copying
    bool isShort = false;

    /// Understands an address, unwrapping YouTube's redirects. None unless it is safe to open.
    static Link fromUrl(const QString &text);
    static Link fromHref(const QString &href); // as RichText writes them
    static double parseTime(const QString &t); // 90, 90s, 1m30s, 1:30; -1 if not a time
};

/// Every link that is not a seek ends up here; the window decides what to do.
class Links : public QObject
{
    Q_OBJECT
public:
    static Links &self();
    void open(const Link &l, bool newTab) { Q_EMIT opened(l, newTab); }
Q_SIGNALS:
    void opened(const Link &l, bool newTab);
};

/// Text in which times, addresses, @handles, #tags and e-mails work.
class RichText : public QLabel
{
    Q_OBJECT
public:
    explicit RichText(QWidget *parent = nullptr);
    void setPlain(const QString &text);
    /// Times beyond this are left alone; 0 when unknown.
    /// *bold*, _italic_ and -struck- as in YouTube comments.
    void setFormatted(bool on) { m_formatted = on; }
    void setDuration(double seconds);
    QString plain() const { return m_plain; }

    static QString html(const QString &plain, const QColor &accent, double duration = 0, bool formatted = false);
    /// Every linked time in the text, in seconds.
    static QList<double> times(const QString &plain, double duration);

Q_SIGNALS:
    void seek(double seconds);
    void seekLikely(double seconds); // the pointer is on a time

protected:
    void mouseReleaseEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void changeEvent(QEvent *e) override;

private:
    void render();
    void activate(const QString &href, bool newTab);
    QString m_plain, m_hover;
    bool m_formatted = false;
    double m_duration = 0;
};
