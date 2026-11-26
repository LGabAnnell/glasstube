// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/RichText.h"

#include "model/Duration.h"
#include "theme/Glyphs.h"
#include "widgets/Links.h"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QRegularExpression>
#include <QToolTip>
#include <QUrl>
#include <QUrlQuery>
using namespace Qt::StringLiterals;

namespace
{
struct Piece
{
    qsizetype at, length;
    QString href;
    double seconds = -1;
};

/// Finds everything clickable in plain text.
QList<Piece> pieces(const QString &text, double duration)
{
    static const QRegularExpression re(
        uR"((?<url>https?://[^\s<>"'`]+|www\.[^\s<>"'`]+|(?<![\w@./-])(?:[a-z0-9-]+\.)+(?:com|net|org|io|tv|gg|co|me|be|ly|dev|app|shop|store|info|edu|gov|om|uk|de|fr)(?:/[^\s<>"'`]*)?(?![\w@])))"
        uR"(|(?<mail>[\w.+-]+@[\w-]+(?:\.[\w-]+)+))"
        uR"(|(?<handle>(?<![\w@./])@[\p{L}\p{N}][\p{L}\p{N}._-]{2,29}))"
        uR"(|(?<tag>(?<![\w&/#])#[\p{L}_][\p{L}\p{N}_]+))"
        uR"(|(?<time>(?<![\d:.,])(?:\d{1,2}:)?\d{1,2}:\d{2}(?![\d:]|\.\d)))"_s,
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    QList<Piece> out;
    for (auto it = re.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        QString s = m.captured();
        Piece p {m.capturedStart(), 0, {}};
        if (!m.captured(u"url"_s).isEmpty()) {
            // Punctuation after an address belongs to the sentence; closing brackets only when unopened.
            while (!s.isEmpty()
                   && (u".,!?:;'\"…»”"_s.contains(s.back()) || (s.back() == ')'_L1 && s.count(')'_L1) > s.count('('_L1))
                       || (s.back() == ']'_L1 && s.count(']'_L1) > s.count('['_L1))))
                s.chop(1);
            if (Link::fromUrl(s).kind == Link::None)
                continue;
            p.href = u"u:"_s + QString::fromLatin1(QUrl::toPercentEncoding(s));
        } else if (!m.captured(u"mail"_s).isEmpty()) {
            p.href = u"u:"_s + QString::fromLatin1(QUrl::toPercentEncoding(u"mailto:"_s + s));
        } else if (!m.captured(u"handle"_s).isEmpty()) {
            while (u".-_"_s.contains(s.back()))
                s.chop(1);
            p.href = u"c:"_s + s;
        } else if (!m.captured(u"tag"_s).isEmpty()) {
            p.href = u"h:"_s + QString::fromLatin1(QUrl::toPercentEncoding(s));
        } else {
            const auto parts = s.split(':'_L1);
            const int sec = parts.last().toInt(), min = parts[parts.size() - 2].toInt(), hour = parts.size() == 3 ? parts[0].toInt() : 0;
            if (sec > 59 || (hour && min > 59))
                continue;
            p.seconds = hour * 3600 + min * 60 + sec;
            if (duration > 0 && p.seconds > duration)
                continue;
            p.href = u"t:%1"_s.arg(int(p.seconds));
        }
        p.length = s.size();
        out << p;
    }
    return out;
}
}

QString RichText::html(const QString &plain, const QColor &accent, double duration, bool formatted)
{
    const auto text = [formatted](const QString &s) {
        QString t = s.toHtmlEscaped();
        if (formatted) { // *bold*, _italic_ and -struck-, where a word begins and ends
            static const QRegularExpression bold(u"(?<![\\w*])\\*(\\S(?:[^*\\n]*\\S)?)\\*(?![\\w*])"_s, QRegularExpression::UseUnicodePropertiesOption),
                italic(u"(?<![\\w_])_(\\S(?:[^_\\n]*\\S)?)_(?![\\w_])"_s, QRegularExpression::UseUnicodePropertiesOption),
                struck(u"(?<![\\w-])-([^\\s-](?:[^-\\n]*[^\\s-])?)-(?![\\w-])"_s, QRegularExpression::UseUnicodePropertiesOption);
            t.replace(bold, u"<b>\\1</b>"_s).replace(italic, u"<i>\\1</i>"_s).replace(struck, u"<s>\\1</s>"_s);
        }
        return t.replace('\n'_L1, "<br>"_L1);
    };
    QString out;
    qsizetype from = 0;
    const auto list = pieces(plain, duration);
    for (const Piece &p : list) {
        out += text(plain.mid(from, p.at - from));
        out += u"<a href=\"%1\" style=\"color:%2;text-decoration:none\">%3</a>"_s.arg(p.href.toHtmlEscaped(), accent.name(), text(plain.mid(p.at, p.length)));
        from = p.at + p.length;
    }
    return out + text(plain.mid(from));
}

QList<double> RichText::times(const QString &plain, double duration)
{
    QList<double> out;
    const auto list = pieces(plain, duration);
    for (const Piece &p : list)
        if (p.seconds >= 0)
            out << p.seconds;
    return out;
}

RichText::RichText(QWidget *parent)
    : QLabel(parent)
{
    setWordWrap(true);
    setTextFormat(Qt::RichText);
    setTextInteractionFlags(Qt::TextBrowserInteraction); // selectable, and links reachable with Tab
    connect(this, &QLabel::linkActivated, this, [this](const QString &href) { activate(href, QGuiApplication::keyboardModifiers() & Qt::ControlModifier); });
    connect(this, &QLabel::linkHovered, this, [this](const QString &href) {
        m_hover = href;
        const Link l = Link::fromHref(href);
        if (l.kind == Link::Seek)
            Q_EMIT seekLikely(l.seconds);
        setToolTip(href.isEmpty() || l.kind == Link::Seek ? QString() : l.url);
    });
}

void RichText::setPlain(const QString &text)
{
    if (text == m_plain)
        return;
    m_plain = text;
    render();
}

void RichText::setDuration(double seconds)
{
    if (seconds == m_duration)
        return;
    m_duration = seconds;
    render();
}

void RichText::render()
{
    m_hover.clear();
    setText(html(m_plain, palette().color(QPalette::Highlight), m_duration, m_formatted));
}

void RichText::changeEvent(QEvent *e)
{
    QLabel::changeEvent(e);
    if (e->type() == QEvent::PaletteChange && !m_plain.isEmpty())
        render();
}

void RichText::activate(const QString &href, bool newTab)
{
    const Link l = Link::fromHref(href);
    if (l.kind == Link::Seek)
        Q_EMIT seek(l.seconds);
    else if (l.kind != Link::None)
        Links::self().open(l, newTab);
}

void RichText::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::MiddleButton && !m_hover.isEmpty()) {
        activate(m_hover, true);
        return;
    }
    QLabel::mouseReleaseEvent(e);
}

void RichText::contextMenuEvent(QContextMenuEvent *e)
{
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    const QString href = m_hover;
    const Link l = Link::fromHref(href);
    if (l.kind != Link::None) {
        connect(m->addAction(l.kind == Link::Seek ? tr("Go to %1").arg(Duration::clock(l.seconds)) : tr("Open")), &QAction::triggered, this,
                [this, href] { activate(href, false); });
        if (l.kind != Link::Seek) {
            if (l.kind != Link::Web)
                connect(m->addAction(Glyphs::theme("tab-new"), tr("Open in new tab")), &QAction::triggered, this, [this, href] { activate(href, true); });
            connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy link")), &QAction::triggered, this,
                    [l] { QGuiApplication::clipboard()->setText(l.url); });
        }
        m->addSeparator();
    }
    if (hasSelectedText())
        connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy selection")), &QAction::triggered, this,
                [t = selectedText()] { QGuiApplication::clipboard()->setText(t); });
    connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy text")), &QAction::triggered, this, [t = m_plain] { QGuiApplication::clipboard()->setText(t); });
    m->popup(e->globalPos());
}
