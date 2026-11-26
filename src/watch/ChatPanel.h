// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QImage>
#include <QWidget>
class ChatDelegate;
class ChatModel;
class QLabel;
class QListView;
class QToolButton;

/// Live chat with everyone's picture, badges, emoji and Super Chats; connected only while it is visible.
class ChatPanel : public QWidget
{
    Q_OBJECT
public:
    explicit ChatPanel(QWidget *parent = nullptr);
    void setKey(const QString &key); // empty: no chat
    QString key() const { return m_key; }
    int messages() const { return count(); }
    void add(const QJsonObject &message);
    int count() const;
    QImage grabRows() const;

Q_SIGNALS:
    void seek(double seconds);
    void openSection(const QString &section);

protected:
    void showEvent(QShowEvent *) override { open(); }
    void hideEvent(QHideEvent *) override { close(); }
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void open();
    void close();
    QString m_key;
    bool m_open = false, m_follow = true;
    QListView *m_view;
    ChatModel *m_model;
    ChatDelegate *m_delegate;
    QToolButton *m_down;
    QLabel *m_note;
};
