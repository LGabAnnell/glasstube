// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QChar>
#include <QWidget>

#include <functional>

class QEvent;
class QLabel;
class QObject;
class QPlainTextEdit;
class QPushButton;
class QToolButton;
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
