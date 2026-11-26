// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "widgets/Links.h"

#include <QColor>
#include <QLabel>
#include <QObject>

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
