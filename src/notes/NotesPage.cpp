// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

// Every note, from every video: found by words, tags and colors.
#include "notes/NotesPage.h"

#include "library/Library.h"
#include "media/Thumbnails.h"
#include "notes/NoteRow.h"
#include "notes/Notes.h"
#include "notes/Swatch.h"
#include "theme/Glyphs.h"
#include "theme/Metrics.h"
#include "widgets/EmptyState.h"
#include "widgets/FlatButton.h"
#include "widgets/FlowLayout.h"
#include "widgets/SeeThrough.h"

#include <QComboBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QSaveFile>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
using namespace Qt::StringLiterals;

NotesPage::NotesPage()
    : Page(tr("Notes"))
{
    m_search = new QLineEdit;
    m_search->setObjectName(u"search"_s);
    m_search->setPlaceholderText(tr("Search notes"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(Metrics::px(220));
    addHeader(m_search);
    m_sort = new QComboBox;
    m_sort->addItems({tr("Latest first"), tr("Title"), tr("Channel")});
    addHeader(m_sort);
    auto *save = flatButton("document-export", tr("Export…"), tr("The notes shown here, in one file"));
    save->setPopupMode(QToolButton::InstantPopup);
    auto *m = new QMenu(save);
    connect(m->addAction(tr("Markdown…")), &QAction::triggered, this, [this] { exportShown(true); });
    connect(m->addAction(tr("Text…")), &QAction::triggered, this, [this] { exportShown(false); });
    save->setMenu(m);
    addHeader(save);

    auto *filters = new QWidget;
    auto *fr = new QVBoxLayout(filters);
    fr->setContentsMargins(6, 0, 6, 4);
    fr->setSpacing(2);
    auto *colors = new QHBoxLayout;
    colors->setSpacing(2);
    for (int i = 0; i < Notes::colors(); ++i) {
        auto *s = new Swatch(i);
        s->setToolTip(tr("Only %1 notes").arg(Notes::colorName(i).toLower()));
        connect(s, &QAbstractButton::toggled, this, [this] { fill(); });
        colors->addWidget(s);
        m_swatches << s;
    }
    colors->addStretch();
    fr->addLayout(colors);
    m_tagBox = new QWidget;
    m_tagFlow = new FlowLayout(m_tagBox, 2);
    fr->addWidget(m_tagBox);
    body()->addWidget(filters);

    m_stack = new QStackedWidget;
    m_area = new QScrollArea;
    seeThrough(m_area);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_stack->addWidget(m_area);
    m_empty = new EmptyState(u"document-edit"_s, tr("No notes yet"), tr("While a video plays, press N or the pen button to write a note at that moment."));
    m_stack->addWidget(m_empty);
    body()->addWidget(m_stack, 1);

    auto *wait = new QTimer(this);
    wait->setSingleShot(true);
    wait->setInterval(150);
    connect(m_search, &QLineEdit::textChanged, wait, qOverload<>(&QTimer::start));
    connect(wait, &QTimer::timeout, this, [this] { fill(); });
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { fill(); });
    connect(
        &Notes::self(), &Notes::changed, this,
        [this] {
            const auto rows = m_area->findChildren<NoteRow *>();
            if (std::any_of(rows.begin(), rows.end(), [](NoteRow *r) { return r->editing(); }))
                return; // after it is saved
            tags();
            fill();
        },
        Qt::QueuedConnection);
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, [this] { pictures(); });
    tags();
    fill();
}

void NotesPage::tags()
{
    while (auto *i = m_tagFlow->takeAt(0)) {
        delete i->widget();
        delete i;
    }
    const QStringList all = Notes::self().tags();
    m_chosen.removeIf([&](const QString &t) { return !all.contains(t); });
    for (const QString &t : all) {
        auto *b = flatButton(nullptr, u"#"_s + t);
        b->setCheckable(true);
        b->setChecked(m_chosen.contains(t));
        b->setToolTip(tr("Only notes with this tag"));
        connect(b, &QToolButton::toggled, this, [this, t](bool on) {
            on ? m_chosen.append(t) : void(m_chosen.removeAll(t));
            fill();
        });
        m_tagFlow->addWidget(b);
    }
    m_tagBox->setVisible(!all.isEmpty());
}

QList<Note> NotesPage::shown() const
{
    QSet<int> colors;
    for (auto *s : m_swatches)
        if (s->isChecked())
            colors.insert(s->color());
    const QStringList words = m_search->text().split(' '_L1, Qt::SkipEmptyParts);
    QList<Note> l;
    for (const Note &n : Notes::self().all()) {
        if (!colors.isEmpty() && !colors.contains(n.color))
            continue;
        if (std::any_of(m_chosen.begin(), m_chosen.end(), [&](const QString &t) { return !n.tags.contains(t, Qt::CaseInsensitive); }))
            continue;
        const QString all = n.text + ' '_L1 + n.tags.join(' '_L1) + ' '_L1 + n.video.title + ' '_L1 + n.video.channel + ' '_L1 + Notes::colorName(n.color);
        if (std::any_of(words.begin(), words.end(), [&](QString w) {
                if (w.startsWith('#'_L1))
                    w.remove(0, 1);
                return !all.contains(w, Qt::CaseInsensitive);
            }))
            continue;
        l << n;
    }
    return l;
}

void NotesPage::fill()
{
    const QList<Note> list = shown();
    // One group per video, in the chosen order; in each, the order of the video.
    QHash<QString, QList<Note>> groups;
    QHash<QString, qint64> latest;
    QStringList order;
    for (const Note &n : list) {
        if (!groups.contains(n.video.id))
            order << n.video.id;
        groups[n.video.id] << n;
        latest[n.video.id] = qMax(latest.value(n.video.id), n.changed);
    }
    const int sort = m_sort->currentIndex();
    std::stable_sort(order.begin(), order.end(), [&](const QString &a, const QString &b) {
        const Video &x = groups[a].first().video, &y = groups[b].first().video;
        if (sort == 1)
            return x.title.localeAwareCompare(y.title) < 0;
        if (sort == 2 && x.channel != y.channel)
            return x.channel.localeAwareCompare(y.channel) < 0;
        return latest[a] > latest[b];
    });
    auto *box = new QWidget;
    auto *col = new QVBoxLayout(box);
    col->setContentsMargins(6, 0, 10, 10);
    col->setSpacing(2);
    m_pictures.clear();
    for (const QString &id : std::as_const(order)) {
        auto &g = groups[id];
        std::stable_sort(g.begin(), g.end(), [](const Note &a, const Note &b) { return a.time < b.time; });
        const Video v = g.first().video;
        auto *head = new QWidget;
        auto *hr = new QHBoxLayout(head);
        hr->setContentsMargins(0, 10, 0, 2);
        auto *pic = new QLabel;
        pic->setFixedSize(96, 54);
        pic->setProperty("video", QVariant::fromValue(v.id));
        m_pictures << pic;
        hr->addWidget(pic);
        auto *words = new QLabel(u"<b>%1</b><br><small>%2</small>"_s.arg(
            v.title.toHtmlEscaped(), QStringList {v.channel, (g.size() == 1 ? tr("1 note") : tr("%1 notes").arg(g.size()))}.join(u" · "_s).toHtmlEscaped()));
        words->setWordWrap(true);
        QSizePolicy wraps = words->sizePolicy();
        wraps.setHorizontalPolicy(QSizePolicy::Ignored);
        words->setSizePolicy(wraps);
        hr->addWidget(words, 1);
        auto *open = flatButton("media-playback-start", tr("Open"));
        connect(open, &QToolButton::clicked, this, [this, v] { Q_EMIT openVideo(v, false); });
        hr->addWidget(open, 0, Qt::AlignTop);
        col->addWidget(head);
        for (const Note &n : std::as_const(g)) {
            auto *r = new NoteRow(n);
            connect(r, &NoteRow::seek, this, [this, v](double s) {
                Video at = v;
                at.linkSeconds = s;
                Q_EMIT openVideo(at, false);
            });
            connect(r, &NoteRow::tagClicked, this, [this](const QString &t) {
                for (auto *b : m_tagBox->findChildren<QToolButton *>())
                    if (b->text() == u"#"_s + t)
                        b->setChecked(true);
            });
            col->addWidget(r);
        }
    }
    col->addStretch();
    const int at = m_area->verticalScrollBar()->value();
    m_area->setWidget(box);
    box->setAutoFillBackground(false);
    m_area->verticalScrollBar()->setValue(at);
    pictures();
    if (Notes::self().all().isEmpty())
        m_empty->set(u"document-edit"_s, tr("No notes yet"), tr("While a video plays, press N or the pen button to write a note at that moment."));
    else
        m_empty->set(u"search"_s, tr("No notes match"), tr("Try other words, or fewer colors and tags."));
    m_stack->setCurrentIndex(list.isEmpty() ? 1 : 0);
}

void NotesPage::pictures()
{
    const qreal dpr = devicePixelRatioF();
    for (QLabel *l : std::as_const(m_pictures)) {
        const QPixmap t = Thumbnails::self().get(l->property("video").toString(), l->size(), dpr);
        QPixmap round(l->size() * dpr);
        round.setDevicePixelRatio(dpr);
        round.fill(Qt::transparent);
        QPainter p(&round);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath path;
        path.addRoundedRect(QRectF(QPointF(), l->size()), 6, 6);
        p.setClipPath(path);
        p.drawPixmap(l->rect(), t);
        p.end();
        l->setPixmap(round);
    }
}

void NotesPage::exportShown(bool markdown)
{
    const QList<Note> list = shown();
    if (list.isEmpty())
        return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString path = QFileDialog::getSaveFileName(this, tr("Export notes"), dir + (markdown ? u"/Notes.md"_s : u"/Notes.txt"_s),
                                                      markdown ? tr("Markdown (*.md)") : tr("Text (*.txt)"));
    if (path.isEmpty())
        return;
    QSaveFile f(path);
    if (f.open(QIODevice::WriteOnly) && f.write((markdown ? Notes::markdown(list) : Notes::plain(list)).toUtf8()) >= 0 && f.commit())
        Q_EMIT Library::self().notice((list.size() == 1 ? tr("1 note saved") : tr("%1 notes saved").arg(list.size())), {});
    else
        Q_EMIT Library::self().notice(tr("Could not write %1").arg(path), {});
}
