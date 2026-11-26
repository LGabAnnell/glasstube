// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "app/TabPage.h"

#include "cards/VideoDelegate.h"
#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "folders/Folder.h"
#include "media/Thumbnails.h"
#include "media/VideoSurface.h"
#include "pages/Page.h"
#include "settings/Settings.h"
#include "theme/Glyphs.h"
#include "theme/Hero.h"
#include "watch/WatchPage.h"
using namespace Qt::StringLiterals;

TabPage::TabPage(const QString &clip, QWidget *parent)
    : QStackedWidget(parent)
    , m_clip(clip)
{
}

void TabPage::go(const Place &p)
{
    m_asleep = false;
    while (auto *f = Folder::in(this))
        f->close();
    if (m_at >= 0 && p.section == place().section && p.video.id == place().video.id)
        return;
    m_history.resize(m_at + 1);
    m_history << p;
    ++m_at;
    apply();
}

void TabPage::later(const Video &v)
{
    m_history.resize(m_at + 1);
    m_history << Place {{}, v};
    ++m_at;
    m_asleep = true;
    Q_EMIT changed();
}

void TabPage::wake()
{
    if (!m_asleep)
        return;
    m_asleep = false;
    apply();
    if (m_watch)
        m_watch->surface()->setPaused(true);
}

void TabPage::resizeEvent(QResizeEvent *e)
{
    QStackedWidget::resizeEvent(e);
}

void TabPage::forgetSections()
{
    for (Page *p : std::as_const(m_sections)) {
        removeWidget(p);
        p->deleteLater();
    }
    m_sections.clear();
    if (m_at >= 0 && !onVideo())
        apply();
}

bool TabPage::canBack() const
{
    return m_at > 0 || Folder::in(this);
}

void TabPage::step(int d)
{
    if (auto *f = Folder::in(this)) { // back is out of the folder
        f->close();
        if (d < 0)
            return;
    }
    if (m_at + d < 0 || m_at + d >= m_history.size())
        return;
    m_at += d;
    m_asleep = false;
    apply();
}

QString TabPage::title() const
{
    if (onVideo())
        return place().video.title.isEmpty() ? tr("Loading…") : place().video.title;
    return Page::title(place().section);
}

void TabPage::apply(bool restart)
{
    const auto open = [this](const Video &v, bool newTab) {
        if (newTab)
            Q_EMIT openInNewTab(v);
        else
            goVideo(v);
    };
    if (onVideo()) {
        if (!m_watch) {
            m_watch = new WatchPage;
            m_watch->setClip(m_clip);
            addWidget(m_watch);
            connect(m_watch, &WatchPage::openVideo, this, open);
            connect(m_watch, &WatchPage::previousRequested, this, &TabPage::back);
            connect(m_watch, &WatchPage::fullscreenRequested, this, &TabPage::fullscreenRequested);
            connect(m_watch, &WatchPage::theaterRequested, this, &TabPage::theaterRequested);
            connect(m_watch, &WatchPage::playbackChanged, this, &TabPage::playbackChanged);
            connect(m_watch, &WatchPage::openSection, this, &TabPage::goSection);
            connect(m_watch, &WatchPage::infoChanged, this, [this] {
                for (Place &p : m_history)
                    if (p.section.isEmpty() && p.video.id == m_watch->video().id)
                        p.video = m_watch->video();
                Q_EMIT changed();
            });
            connect(m_watch, &WatchPage::pipReturned, this, [this] {
                Q_EMIT activateRequested();
                if (!onVideo())
                    goVideo(m_watch->video());
            });
        }
        if (m_watch->leftBehind()) // it comes back where it was
            m_watch->setPip(false);
        // Copy: play() can be re-entered through signals that replace the history.
        const Video v = place().video;
        setCurrentWidget(m_watch);
        m_watch->play(v, restart);
    } else {
        // Leaving a playing video does not stop it, unless that is wanted.
        QImage frame;
        QRect from;
        const bool shorts = place().section == "Shorts"_L1 || place().section.startsWith("Short:"_L1);
        if (m_watch && shorts) { // they have sound of their own
            if (m_watch->leftBehind())
                m_watch->setPip(false);
            if (!m_watch->pip())
                m_watch->surface()->setPaused(true);
        } else if (m_watch && !m_watch->outside()) {
            const QString leave = appSettings().value("player/leave", u"pip"_s).toString();
            const bool going = m_watch->surface()->playing() || (m_watch->surface()->loading() && !m_watch->surface()->paused());
            if (going && leave == "pip"_L1) {
                if (m_watch->isVisible())
                    m_watch->setPip(true, true);
            } else if (!going || leave != "sound"_L1) {
                m_watch->surface()->setPaused(true);
                if (m_watch->isVisible() && m_watch->surface()->position() > 0) // a paused one goes back into its card
                    frame = m_watch->surface()->grabFramebuffer(), from = QRect(m_watch->surface()->mapToGlobal(QPoint()), m_watch->surface()->size());
            }
        }
        const QString key = place().section;
        if (restart)
            if (Page *old = m_sections.take(key)) {
                removeWidget(old);
                old->deleteLater();
            }
        Page *&page = m_sections[key];
        if (!page) {
            page = Page::create(key);
            addWidget(page);
            connect(page, &Page::openVideo, this, open);
            connect(page, &Page::openSection, this, &TabPage::goSection, Qt::QueuedConnection); // the page may be mid-signal
        }
        setCurrentWidget(page);
        if (!frame.isNull())
            for (auto *v : page->findChildren<VideoView *>()) {
                if (!v->isVisible() || !v->model())
                    continue;
                for (int row = 0; row < v->model()->rowCount(); ++row) {
                    const QModelIndex i = v->model()->index(row, 0);
                    if (i.data(VideoModel::VideoRole).value<Video>().id != m_watch->video().id)
                        continue;
                    const QRect t = VideoDelegate::thumbRect(v->layout(), v->visualRect(i));
                    if (v->viewport()->visibleRegion().intersects(t))
                        Hero::back(window(), QPixmap::fromImage(frame), from, QRect(v->viewport()->mapToGlobal(t.topLeft()), t.size()));
                    row = v->model()->rowCount();
                }
            }
    }
    Q_EMIT changed();
}

bool TabPage::audible() const
{
    return m_watch && m_watch->surface()->playing();
}

QIcon TabPage::icon() const
{
    const auto picture = [this](const QString &id, const QString &name) {
        return QIcon(Thumbnails::self().avatar(Thumbnails::self().channelPicture(id), name.isEmpty() ? u"?"_s : name, 20, devicePixelRatioF()));
    };
    if (onVideo()) // the channel's picture, as a site's icon would be
        return picture(place().video.channelId, place().video.channel);
    const QString &s = place().section;
    if (s.startsWith("Channel:UC"_L1))
        return picture(s.section(':'_L1, 1).section('|'_L1, 0, 0), s.section('|'_L1, 1));
    return Glyphs::theme(Page::icon(s));
}
