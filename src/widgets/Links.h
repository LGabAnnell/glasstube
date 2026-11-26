// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QObject>

struct Link;

/// What a piece of text points at.
struct Link
{
    enum Kind { None, Seek, Video, List, Channel, Handle, Tag, Search, Web };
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
