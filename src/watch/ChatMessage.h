// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QColor>
#include <QJsonArray>
#include <QPalette>
#include <QString>
#include <QStringList>
#include <QTextDocument>

#include <memory>

/// How a chat line is laid out: picture size, the gap after it and the padding around a line.
namespace ChatLayout
{
constexpr int pic = 28, gap = 9, pad = 5;
}

/// One line of a live chat, as it is drawn.
struct Message
{
    QString id, author, photo, role, amount, note, channelId;
    QStringList badges;
    QJsonArray runs;
    QString plain;
    QColor ground, ink;
    std::shared_ptr<QTextDocument> doc;
    int width = -1;
    bool removed = false;
};

/// The color of a name: owners, moderators and members stand out, readable on light and dark themes.
QColor roleColor(const QString &role, const QPalette &palette);
