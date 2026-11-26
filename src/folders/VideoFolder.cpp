// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "folders/VideoFolder.h"

#include "app/TabPage.h"
#include "comments/CommentsPanel.h"
#include "downloads/DownloadDialog.h"
#include "media/Thumbnails.h"
#include "model/Duration.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptPanel.h"
#include "widgets/ChipBar.h"
#include "widgets/FlatButton.h"
#include "youtube/Engine.h"
#include "youtube/YouTube.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

VideoFolder *VideoFolder::in(const QWidget *tab)
{
    return qobject_cast<VideoFolder *>(Folder::in(tab));
}

VideoFolder *VideoFolder::open(QWidget *from, const Video &v, Part part, const QRect &origin)
{
    TabPage *host = hostOf(from);
    return host && !v.id.isEmpty() ? new VideoFolder(host, from, v, part, origin) : nullptr;
}

VideoFolder::VideoFolder(TabPage *host, QWidget *from, const Video &v, Part part, const QRect &origin)
    : Folder(host, from, origin)
    , m_video(v)
{
    auto *col = new QVBoxLayout(box());
    col->setContentsMargins(16, 14, 12, 10);
    col->setSpacing(8);
    auto *head = new QHBoxLayout;
    head->setSpacing(14);
    m_cover = new QLabel;
    m_cover->setFixedSize(144, 81);
    head->addWidget(m_cover, 0, Qt::AlignTop);
    auto *words = new QVBoxLayout;
    words->setSpacing(2);
    m_title = new QLabel(v.title);
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 1.2);
    f.setBold(true);
    m_title->setFont(f);
    m_title->setWordWrap(true);
    m_title->setTextFormat(Qt::PlainText);
    m_title->setMinimumWidth(80);
    words->addWidget(m_title);
    m_info = new QLabel;
    m_info->setForegroundRole(QPalette::PlaceholderText);
    m_info->setTextFormat(Qt::PlainText);
    m_info->setWordWrap(true);
    words->addWidget(m_info);
    words->addStretch();
    head->addLayout(words, 1);
    auto *shut = flatButton("window-close", {}, tr("Close (Esc)"));
    connect(shut, &QToolButton::clicked, this, [this] { close(); });
    head->addWidget(shut, 0, Qt::AlignTop);
    col->addLayout(head);
    auto *row = new QHBoxLayout;
    m_chips = new ChipBar({tr("Transcript"), tr("Comments")});
    row->addWidget(m_chips, 1);
    auto *watch = flatButton("media-playback-start", {}, tr("Play"));
    auto *save = flatButton("folder-download", {}, tr("Download…"));
    row->addWidget(watch);
    row->addWidget(save);
    col->addLayout(row);
    m_stack = new QStackedWidget;
    m_transcript = new TranscriptPanel;
    m_transcript->setReading();
    m_comments = new CommentsPanel;
    m_stack->addWidget(m_transcript);
    m_stack->addWidget(m_comments);
    col->addWidget(m_stack, 1);
    connect(m_chips, &ChipBar::picked, this, [this](const QString &n) { show(n == tr("Comments") ? Comments : Transcript); });
    connect(watch, &QToolButton::clicked, this, [this] { play(-1); });
    connect(save, &QToolButton::clicked, this, [this] { DownloadDialog::ask(m_video, window()); });
    connect(m_transcript, &TranscriptPanel::seek, this, &VideoFolder::play);
    connect(m_comments, &CommentsPanel::seek, this, &VideoFolder::play);
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, &VideoFolder::header);
    header();
    show(part);
    start();
}

void VideoFolder::show(Part part)
{
    m_part = part;
    m_chips->pick(part == Comments ? tr("Comments") : tr("Transcript"));
    m_stack->setCurrentIndex(part);
    if (std::exchange(m_asked[part], true))
        return;
    const bool real = YouTube::isReal(m_video.id);
    if (part == Transcript) {
        m_transcript->wait(tr("Looking for a transcript…"));
        if (!real) {
            VideoInfo i = YouTube::sample(m_video);
            if (m_video.live) // as streams are
                i.subtitles.clear();
            m_transcript->setInfo(i);
            return;
        }
        YouTube::info(m_video.id, this, [this](VideoInfo i, const QString &error) {
            if (!error.isEmpty()) {
                m_asked[Transcript] = false; // choosing it again asks again
                m_transcript->wait(error);
                return;
            }
            const Video known = m_video;
            m_video = i.video;
            m_video.channelId = known.channelId.isEmpty() ? i.video.channelId : known.channelId;
            m_video.shorts = known.shorts;
            m_video.image = known.image;
            i.video = m_video;
            fit(box()->size());
            header();
            m_transcript->setInfo(i);
        });
        return;
    }
    m_comments->setVideo(m_video);
    m_comments->setDuration(m_video.live ? 0 : m_video.seconds);
    if (!real || !Engine::live())
        return;
    Engine::self().call(u"metadata"_s, {{u"videoId"_s, m_video.id}}, this, [this](const QJsonObject &o, const QString &error) {
        if (!error.isEmpty()) {
            m_asked[Comments] = false;
            m_comments->problem(error);
            return;
        }
        m_comments->setLive(o["commentsKey"_L1].toString());
    });
}

void VideoFolder::header()
{
    QStringList info;
    for (const QString &s : {m_video.channel, m_video.views, m_video.age, m_video.seconds > 0 ? Duration::clock(m_video.seconds) : QString()})
        if (!s.isEmpty())
            info << s;
    m_info->setText(info.join(u" · "_s));
    const qreal dpr = devicePixelRatioF();
    QPixmap round(m_cover->size() * dpr);
    round.setDevicePixelRatio(dpr);
    round.fill(Qt::transparent);
    QPainter p(&round);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath path;
    path.addRoundedRect(QRectF(QPointF(), m_cover->size()), 9, 9);
    p.setClipPath(path);
    p.drawPixmap(m_cover->rect(), Thumbnails::self().get(m_video, m_cover->size(), dpr));
    p.end();
    m_cover->setPixmap(round);
}

void VideoFolder::play(double at)
{
    Video v = m_video;
    if (at >= 0)
        v.linkSeconds = at;
    TabPage *tab = host();
    close(false);
    tab->goVideo(v);
}

QWidget *VideoFolder::focusTarget()
{
    return m_part == Comments ? static_cast<QWidget *>(m_comments) : m_transcript->list();
}

bool VideoFolder::escape()
{
    if (m_part != Transcript || m_transcript->filter()->text().isEmpty())
        return false;
    m_transcript->filter()->clear();
    return true;
}

void VideoFolder::fit(const QSize &s)
{
    const bool room = s.height() >= Metrics::px(380);
    m_cover->setVisible(room && s.width() > Metrics::px(380));
    m_info->setVisible(room);
    m_title->setWordWrap(room);
    m_title->setToolTip(m_video.title);
    m_title->setText(room ? m_video.title : m_title->fontMetrics().elidedText(m_video.title, Qt::ElideRight, qMax(60, s.width() - 80)));
}
