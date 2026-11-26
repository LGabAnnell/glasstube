// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "sponsorblock/SegmentPanel.h"

#include "library/Library.h"
#include "media/VideoSurface.h"
#include "model/Duration.h"
#include "settings/Settings.h"
#include "sponsorblock/SponsorBlock.h"
#include "sponsorblock/SponsorSkipper.h"
#include "theme/Glyphs.h"
#include "widgets/FlatButton.h"
#include "widgets/SeeThrough.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

static QIcon dot(const QColor &c)
{
    QPixmap pm(16, 16);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawEllipse(3, 3, 10, 10);
    return QIcon(pm);
}

QString SegmentPanel::timeText(double s)
{
    s = qMax(0.0, s);
    const int tenths = qRound(s * 10);
    return Duration::clock(tenths / 10) + u"."_s + QString::number(tenths % 10);
}

double SegmentPanel::parseTime(const QString &text)
{
    static const QRegularExpression re(u"^\\s*(?:(\\d+):)?(?:(\\d+):)?(\\d+(?:[.,]\\d*)?)\\s*$"_s);
    const auto m = re.match(text);
    if (!m.hasMatch())
        return -1;
    double s = QString(m.captured(3)).replace(','_L1, '.'_L1).toDouble();
    if (m.hasCaptured(2))
        s += m.captured(1).toInt() * 3600 + m.captured(2).toInt() * 60;
    else if (m.hasCaptured(1))
        s += m.captured(1).toInt() * 60;
    return s;
}

SegmentPanel::SegmentPanel(VideoSurface *video, SponsorSkipper *skipper, QWidget *overlay)
    : FloatingPanel(FloatingPanel::Window, overlay)
    , m_video(video)
    , m_skipper(skipper)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(14, 8, 10, 10);
    col->setSpacing(4);
    col->addLayout(buildHead());
    col->addWidget(buildLists(), 1);
    m_status = new QLabel;
    m_status->setWordWrap(true);
    m_status->setForegroundRole(QPalette::PlaceholderText);
    col->addWidget(m_status);

    connect(m_video, &VideoSurface::positionChanged, this, &SegmentPanel::followPosition);
    connect(m_skipper, &SponsorSkipper::segmentsChanged, this, [this] {
        if (isVisible())
            fillTheirs();
    });
    hide();
}

static QFont boldFont(QFont f)
{
    f.setBold(true);
    return f;
}

/// The title, SponsorBlock's guidelines and closing.
QLayout *SegmentPanel::buildHead()
{
    auto *head = new QHBoxLayout;
    auto *title = new QLabel(u"SponsorBlock"_s);
    const QFont f = boldFont(font());
    title->setFont(f);
    head->addWidget(title, 1);
    auto *help = flatButton("help-about", {}, tr("What to mark, in SponsorBlock’s guidelines"));
    connect(help, &QToolButton::clicked, this, [] { QDesktopServices::openUrl(QUrl(u"https://wiki.sponsor.ajay.app/w/Guidelines"_s)); });
    head->addWidget(help);
    auto *shut = flatButton("window-close", {}, tr("Close"));
    connect(shut, &QToolButton::clicked, this, &QWidget::hide);
    head->addWidget(shut);
    return head;
}

/// The parts being marked, with marking and submitting; then the parts already on the video.
QWidget *SegmentPanel::buildLists()
{
    const QFont f = boldFont(font());
    m_area = new QScrollArea;
    seeThrough(m_area);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *box = new QWidget;
    box->setAutoFillBackground(false);
    auto *inner = new QVBoxLayout(box);
    inner->setContentsMargins(0, 0, 4, 0);
    inner->setSpacing(4);
    auto *newTitle = new QLabel(tr("Parts you mark"));
    newTitle->setFont(f);
    inner->addWidget(newTitle);
    m_mineBox = new QWidget;
    m_mine = new QVBoxLayout(m_mineBox);
    m_mine->setContentsMargins(0, 0, 0, 0);
    m_mine->setSpacing(6);
    inner->addWidget(m_mineBox);
    auto *row = new QHBoxLayout;
    auto *add = flatButton("list-add", tr("Mark a part"), tr("Starts a part here; press ; while watching to start and end one"));
    connect(add, &QToolButton::clicked, this, &SegmentPanel::mark);
    row->addWidget(add);
    row->addStretch();
    m_submit = new QPushButton(Glyphs::theme("document-send", "mail-send"), tr("Submit"));
    connect(m_submit, &QPushButton::clicked, this, [this] { submit(); });
    row->addWidget(m_submit);
    inner->addLayout(row);
    m_theirsTitle = new QLabel(tr("Already on this video"));
    m_theirsTitle->setFont(f);
    m_theirsTitle->setContentsMargins(0, 10, 0, 0);
    inner->addWidget(m_theirsTitle);
    m_theirsBox = new QWidget;
    m_theirs = new QVBoxLayout(m_theirsBox);
    m_theirs->setContentsMargins(0, 0, 0, 0);
    m_theirs->setSpacing(0);
    inner->addWidget(m_theirsBox);
    inner->addStretch();
    m_area->setWidget(box);
    return m_area;
}

/// A preview skips the part as it will be skipped; a part being marked grows on the bar as the video plays.
void SegmentPanel::followPosition()
{
    const double pos = m_video->position();
    if (m_previewTo >= 0 && pos >= m_previewFrom && pos < m_previewTo - 0.2) { // as it will be skipped
        m_video->seek(m_previewTo);
        m_previewFrom = m_previewTo = -1;
    }
    if (!m_drafts.isEmpty() && m_drafts.last().end < 0 && m_drafts.last().action != "poi"_L1)
        changed(); // the open part grows on the bar
}

void SegmentPanel::setVideo(const QString &id)
{
    if (id == m_id)
        return;
    m_id = id;
    m_drafts.clear();
    m_previewFrom = m_previewTo = -1;
    say({});
    changed();
    if (isVisible())
        fill();
}

void SegmentPanel::setDrafts(const QList<SponsorContrib::Draft> &d)
{
    m_drafts = d;
    changed();
    fill();
}

QString SegmentPanel::status() const
{
    return m_status->text();
}

void SegmentPanel::say(const QString &text)
{
    m_status->setText(text);
    m_status->setVisible(!text.isEmpty());
}

void SegmentPanel::mark()
{
    const double pos = m_video->position();
    if (!m_drafts.isEmpty() && m_drafts.last().end < 0 && m_drafts.last().action != "poi"_L1) {
        auto &d = m_drafts.last();
        d.end = pos;
        if (d.end < d.start)
            std::swap(d.start, d.end);
        say(tr("Check it with ▶, then submit it."));
        changed();
        open();
        return;
    }
    SponsorContrib::Draft d;
    d.category = Settings::SponsorBlock::lastCategory.get();
    if (!SponsorContrib::submittable().contains(d.category) || d.category == "poi_highlight"_L1)
        d.category = u"sponsor"_s;
    d.start = pos;
    m_drafts << d;
    changed();
    if (isVisible())
        fill();
    else
        say(tr("Started at %1. Press ; again where it ends.").arg(timeText(pos)));
}

void SegmentPanel::open()
{
    fill();
    place();
    show();
    raise();
}

void SegmentPanel::place()
{
    const QWidget *o = parentWidget();
    const int w = qMin(o->width() - 12, 560), h = qMin(o->height() - 70, qMax(260, sizeHint().height() + 40));
    resize(qMax(200, w), qMax(120, h));
    move(qMax(6, o->width() - width() - 14), qMax(6, qMin(20, o->height() - height() - 64)));
}

void SegmentPanel::fill()
{
    fillMine();
    fillTheirs();
    changed();
}

void SegmentPanel::fillMine()
{
    clearLayout(m_mine);
    for (int k = 0; k < m_drafts.size(); ++k)
        m_mine->addWidget(buildDraftCard(k));
    if (!m_drafts.isEmpty())
        return;
    auto *none = new QLabel(tr("Press ; where a sponsor, intro or other part starts, and again where it ends. Check it here, then submit it for everyone."));
    none->setWordWrap(true);
    none->setForegroundRole(QPalette::PlaceholderText);
    m_mine->addWidget(none);
}

/// Empties a list made of widgets; they go once their events are done, since one may be asking for this.
void SegmentPanel::clearLayout(QLayout *layout)
{
    while (auto *i = layout->takeAt(0)) {
        if (i->widget())
            i->widget()->deleteLater();
        delete i;
    }
}

/// One part being marked: its kind and action, its times, and what is wrong with it, if anything.
QWidget *SegmentPanel::buildDraftCard(int k)
{
    auto *card = new QWidget;
    auto *cl = new QVBoxLayout(card);
    cl->setContentsMargins(0, 0, 0, 0);
    cl->setSpacing(2);
    cl->addLayout(buildDraftKind(k));
    cl->addLayout(buildDraftTimes(k));
    const QString problem = SponsorContrib::problem(m_drafts[k], m_video->duration());
    if (!problem.isEmpty()) {
        auto *why = new QLabel(u"⚠ "_s + problem);
        why->setObjectName(u"problem"_s);
        why->setForegroundRole(QPalette::PlaceholderText);
        cl->addWidget(why);
    }
    return card;
}

/// What kind of part it is, skip or mute, preview and remove.
QLayout *SegmentPanel::buildDraftKind(int k)
{
    const SponsorContrib::Draft d = m_drafts[k];
    auto *top = new QHBoxLayout;
    auto *kind = new QComboBox;
    kind->setObjectName(u"kind"_s);
    for (const QString &c : SponsorContrib::submittable())
        kind->addItem(dot(SponsorBlock::category(c).color), SponsorBlock::category(c).name, c);
    kind->setCurrentIndex(qMax(0, kind->findData(d.category)));
    top->addWidget(kind, 1);
    auto *act = new QComboBox;
    act->setObjectName(u"action"_s);
    for (const QString &a : SponsorContrib::actions(d.category))
        act->addItem(a == "skip"_L1 ? tr("Skip") : a == "mute"_L1 ? tr("Mute") : tr("Point"), a);
    act->setCurrentIndex(qMax(0, act->findData(d.action)));
    act->setVisible(act->count() > 1);
    top->addWidget(act);
    auto *play = flatButton("media-playback-start", {}, tr("Preview: plays from just before it, skipping it as others will"));
    auto *drop = flatButton("edit-delete", {}, tr("Remove"));
    top->addWidget(play);
    top->addWidget(drop);
    connect(kind, &QComboBox::currentIndexChanged, this, [this, k, kind] { setDraftKind(k, kind->currentData().toString()); });
    connect(act, &QComboBox::currentIndexChanged, this, [this, k, act] {
        m_drafts[k].action = act->currentData().toString();
        changed();
    });
    connect(play, &QToolButton::clicked, this, [this, k] { preview(k); });
    connect(drop, &QToolButton::clicked, this, [this, k] {
        m_drafts.removeAt(k);
        fill();
    });
    return top;
}

/// Another kind may not allow the action chosen: then the first it allows. The next part starts as this kind.
void SegmentPanel::setDraftKind(int k, const QString &category)
{
    auto &x = m_drafts[k];
    x.category = category;
    const auto allowed = SponsorContrib::actions(x.category);
    if (!allowed.contains(x.action))
        x.action = allowed.first();
    Settings::SponsorBlock::lastCategory.set(x.category);
    QTimer::singleShot(0, this, [this] { fill(); }); // the combo box asking is about to go
}

/// "From … to …", or "At …" for a highlight; each with a button that takes the moment playing now.
QLayout *SegmentPanel::buildDraftTimes(int k)
{
    const bool point = m_drafts[k].action == "poi"_L1;
    auto *times = new QHBoxLayout;
    times->addWidget(new QLabel(point ? tr("At") : tr("From")));
    addTimeField(times, k, true);
    if (!point) {
        times->addWidget(new QLabel(tr("to")));
        addTimeField(times, k, false);
    }
    times->addStretch();
    return times;
}

void SegmentPanel::addTimeField(QHBoxLayout *row, int k, bool start)
{
    const double t = start ? m_drafts[k].start : m_drafts[k].end;
    auto *e = new QLineEdit(t >= 0 ? timeText(t) : QString());
    e->setObjectName(start ? u"start"_s : u"end"_s);
    e->setPlaceholderText(tr("not yet"));
    e->setMaximumWidth(fontMetrics().horizontalAdvance(u"00:00:00.0"_s) + 24);
    auto *now = flatButton("chronometer", {}, tr("Set to now"));
    row->addWidget(e);
    row->addWidget(now);
    connect(e, &QLineEdit::editingFinished, this, [this, e, k, start] { setDraftTime(k, start, e->text()); });
    connect(now, &QToolButton::clicked, this, [this, k, start] {
        (start ? m_drafts[k].start : m_drafts[k].end) = m_video->position();
        fill();
    });
}

/// A typed time; an emptied end means "not marked yet". Text that is no time is left for the user to fix.
void SegmentPanel::setDraftTime(int k, bool start, const QString &text)
{
    const double t = parseTime(text);
    if (t < 0 && !text.trimmed().isEmpty())
        return;
    (start ? m_drafts[k].start : m_drafts[k].end) = text.trimmed().isEmpty() && !start ? -1 : t;
    QTimer::singleShot(0, this, [this] { fill(); });
}

void SegmentPanel::fillTheirs()
{
    clearLayout(m_theirs);
    const auto list = m_skipper->segments();
    m_theirsTitle->setVisible(!list.isEmpty());
    for (const Segment &s : list)
        m_theirs->addWidget(buildSegmentRow(s));
}

/// A part someone marked: what and when (a click plays it), votes, and suggesting another kind.
QWidget *SegmentPanel::buildSegmentRow(const Segment &s)
{
    auto *row = new QWidget;
    row->setObjectName(s.id);
    auto *rl = new QHBoxLayout(row);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->setSpacing(2);
    const auto &c = SponsorBlock::category(s.category);
    auto *what = new QToolButton;
    what->setAutoRaise(true);
    what->setIcon(dot(c.color));
    what->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    const QString when = s.action == "poi"_L1 ? timeText(s.start) : timeText(s.start) + u" – "_s + timeText(s.end);
    what->setText(c.name + u"  "_s + when + (SponsorContrib::isMine(s.id) ? tr("  (yours)") : QString()) + (s.action == "mute"_L1 ? tr("  muted") : QString()));
    what->setToolTip(tr("Play from just before it"));
    connect(what, &QToolButton::clicked, this, [this, s] {
        m_video->seek(qMax(0.0, s.start - 2));
        m_video->setPaused(false);
    });
    rl->addWidget(what, 1, Qt::AlignLeft);
    rl->addWidget(buildVoteButton(s, true));
    rl->addWidget(buildVoteButton(s, false));
    rl->addWidget(buildKindButton(s));
    return row;
}

/// Parts without a real id (made-up ones) cannot be voted on.
static bool canVote(const Segment &s)
{
    return s.id.size() > 8;
}

/// Pressed: a vote. Pressed again: the vote taken back.
QToolButton *SegmentPanel::buildVoteButton(const Segment &s, bool up)
{
    auto *b = new QToolButton;
    b->setObjectName(up ? u"up"_s : u"down"_s);
    b->setAutoRaise(true);
    b->setCheckable(true);
    b->setChecked(SponsorContrib::myVote(s.id) == (up ? 1 : -1));
    b->setIcon(Glyphs::icon(up ? Glyphs::ThumbUp : Glyphs::ThumbDown));
    b->setToolTip(up ? tr("Right: keep it") : tr("Wrong: it should not be skipped"));
    b->setEnabled(canVote(s));
    connect(b, &QToolButton::clicked, this, [this, b, s, up](bool on) {
        b->setEnabled(false);
        const auto v = !on ? SponsorContrib::Undo : up ? SponsorContrib::Up : SponsorContrib::Down;
        SponsorContrib::vote(s.id, v, this, [this, v](const QString &error) {
            say(error.isEmpty() ? (v == SponsorContrib::Undo ? tr("Vote taken back") : tr("Thank you, your vote counts")) : error);
            fillTheirs();
        });
    });
    return b;
}

/// "It is really…": suggests another kind for a part. Highlights are moments, so they have none.
QToolButton *SegmentPanel::buildKindButton(const Segment &s)
{
    auto *more = flatButton("overflow-menu", {}, tr("Another kind"));
    if (more->icon().isNull())
        more->setText(u"⋮"_s);
    more->setEnabled(canVote(s) && s.action != "poi"_L1);
    more->setPopupMode(QToolButton::InstantPopup);
    auto *m = new QMenu(more);
    m->addSection(tr("It is really…"));
    for (const QString &k : SponsorContrib::submittable()) {
        if (k == s.category || k == "poi_highlight"_L1)
            continue;
        connect(m->addAction(dot(SponsorBlock::category(k).color), SponsorBlock::category(k).name), &QAction::triggered, this, [this, s, k] {
            SponsorContrib::changeCategory(s.id, k, this, [this, k](const QString &error) {
                say(error.isEmpty() ? tr("Thank you, suggested as “%1”").arg(SponsorBlock::category(k).name) : error);
            });
        });
    }
    more->setMenu(m);
    return more;
}

void SegmentPanel::changed()
{
    QList<Segment> shown;
    const double pos = m_video->position(), duration = m_video->duration();
    bool ready = !m_drafts.isEmpty();
    for (int k = 0; k < m_drafts.size(); ++k) {
        const auto &d = m_drafts[k];
        const bool open = d.end < 0 && d.action != "poi"_L1;
        shown << Segment {u"draft:%1"_s.arg(k), d.category, d.action, open ? qMin(d.start, pos) : d.start,
                          open                       ? qMax(d.start, pos)
                              : d.action == "poi"_L1 ? d.start
                                                     : d.end};
        ready = ready && SponsorContrib::problem(d, duration).isEmpty();
    }
    m_skipper->setDrafts(shown);
    m_submit->setEnabled(ready && !m_sending && !m_id.isEmpty());
    m_submit->setText(m_drafts.size() > 1 ? tr("Submit %1").arg(m_drafts.size()) : tr("Submit"));
}

void SegmentPanel::preview(int k)
{
    if (k < 0 || k >= m_drafts.size())
        return;
    const auto &d = m_drafts[k];
    if (d.action == "poi"_L1 || d.end < 0) {
        m_video->seek(d.start);
    } else if (d.action == "mute"_L1) {
        m_video->seek(qMax(0.0, d.start - 2));
    } else {
        m_previewFrom = d.start;
        m_previewTo = d.end;
        m_video->seek(qMax(0.0, d.start - 2));
    }
    m_video->setPaused(false);
}

void SegmentPanel::submit(bool asked)
{
    if (!m_submit->isEnabled())
        return;
    if (!asked && !Settings::SponsorBlock::understood.get()) {
        // Once: what sending means.
        QMessageBox box(QMessageBox::Question, tr("Submit to SponsorBlock"),
                        tr("These parts will be public and skipped for everyone who uses SponsorBlock. "
                           "Only send what you checked yourself, following SponsorBlock’s guidelines."),
                        QMessageBox::Cancel, window());
        auto *go = box.addButton(tr("Submit"), QMessageBox::AcceptRole);
        auto *again = new QCheckBox(tr("Do not ask again"));
        box.setCheckBox(again);
        box.exec();
        if (box.clickedButton() != go)
            return;
        if (again->isChecked())
            Settings::SponsorBlock::understood.set(true);
    }
    m_sending = true;
    changed();
    say(tr("Sending…"));
    const QList<SponsorContrib::Draft> sent = m_drafts;
    SponsorContrib::submit(m_id, m_video->duration(), sent, this, [this, sent, id = m_id](const QList<Segment> &made, const QString &error) {
        m_sending = false;
        if (id != m_id)
            return;
        if (!error.isEmpty()) {
            say(error);
            changed();
            return;
        }
        m_drafts.clear();
        m_skipper->add(made);
        fill();
        say(made.size() == 1 ? tr("Thank you. It is on SponsorBlock now.") : tr("Thank you. %1 parts are on SponsorBlock now.").arg(made.size()));
        Q_EMIT Library::self().notice(tr("Sent to SponsorBlock"), {});
        Q_EMIT submitted(int(made.size()));
    });
}
