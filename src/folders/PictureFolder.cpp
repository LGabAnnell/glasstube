// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "folders/PictureFolder.h"

#include "app/TabPage.h"
#include "library/Library.h"
#include "media/Thumbnails.h"
#include "theme/Metrics.h"
#include "widgets/FlatButton.h"
#include "widgets/Links.h"

#include <QClipboard>
#include <QDir>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QToolButton>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

QString PictureFolder::sized(const QString &picture, int px)
{
    static const QRegularExpression size(u"=s\\d+(?=-|$)"_s);
    QString p = picture;
    return p.replace(size, u"=s%1"_s.arg(px));
}

PictureFolder *PictureFolder::open(QWidget *from, const QString &picture, const QString &name, const QString &channel, const QRect &origin)
{
    TabPage *host = hostOf(from);
    return host ? new PictureFolder(host, from, {picture, name, channel}, origin) : nullptr;
}

void PictureFolder::attach(QLabel *label, std::function<Person()> who)
{
    class Press : public QObject
    {
    public:
        Press(QLabel *l, std::function<Person()> w)
            : QObject(l)
            , m_who(std::move(w))
        {
            l->installEventFilter(this);
            l->setCursor(Qt::PointingHandCursor);
            l->setToolTip(PictureFolder::tr("View picture"));
        }

    protected:
        bool eventFilter(QObject *o, QEvent *e) override
        {
            auto *l = static_cast<QLabel *>(o);
            if (e->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton
                && l->rect().contains(static_cast<QMouseEvent *>(e)->position().toPoint())) {
                const Person p = m_who();
                if (!p.name.isEmpty())
                    PictureFolder::open(l, p.picture, p.name, p.channel, QRect(l->mapToGlobal(QPoint()), l->size()));
                return true;
            }
            return e->type() == QEvent::MouseButtonPress && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton; // or its release goes elsewhere
        }

    private:
        std::function<Person()> m_who;
    };
    new Press(label, std::move(who));
}

PictureFolder::PictureFolder(TabPage *host, QWidget *from, const Person &p, const QRect &origin)
    : Folder(host, from, origin)
    , m_who(p)
{
    auto *col = new QVBoxLayout(box());
    col->setContentsMargins(16, 12, 12, 12);
    auto *head = new QHBoxLayout;
    auto *name = new QLabel(p.name);
    QFont f = font();
    f.setBold(true);
    f.setPointSizeF(f.pointSizeF() * 1.15);
    name->setFont(f);
    name->setTextFormat(Qt::PlainText);
    name->setMinimumWidth(40);
    name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    head->addWidget(name, 1);
    auto *shut = flatButton("window-close", {}, tr("Close (Esc)"));
    connect(shut, &QToolButton::clicked, this, [this] { close(); });
    head->addWidget(shut);
    col->addLayout(head);
    m_picture = new QLabel;
    m_picture->setAlignment(Qt::AlignCenter);
    m_picture->setMinimumSize(40, 40);
    m_picture->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    col->addWidget(m_picture, 1);
    auto *row = new QHBoxLayout;
    row->addStretch();
    auto *go = flatButton("im-user", tr("Open channel"));
    auto *save = flatButton("document-save", tr("Save…"));
    auto *copy = flatButton("edit-copy", tr("Copy"));
    go->setVisible(!p.channel.isEmpty());
    for (auto *b : {go, save, copy})
        row->addWidget(b);
    row->addStretch();
    col->addLayout(row);
    connect(go, &QToolButton::clicked, this, [this, host] {
        const QString c = m_who.channel, n = m_who.name;
        close(false);
        if (c.startsWith("UC"_L1) || !c.startsWith('@'_L1))
            host->goSection(u"Channel:%1|%2"_s.arg(c, n));
        else
            Links::self().open(Link::fromUrl(u"https://www.youtube.com/"_s + c), false);
    });
    const auto full = [this] {
        const QPixmap pm = m_who.picture.isEmpty() ? QPixmap() : Thumbnails::self().raw(sized(m_who.picture, 900));
        return pm.isNull() ? Thumbnails::self().avatar({}, m_who.name.startsWith('@'_L1) ? m_who.name.mid(1) : m_who.name, 512, 1) : pm;
    };
    connect(copy, &QToolButton::clicked, this, [full] {
        QGuiApplication::clipboard()->setPixmap(full());
        Q_EMIT Library::self().notice(tr("Picture copied"), {});
    });
    connect(save, &QToolButton::clicked, this, [this, full] {
        static const QRegularExpression bad(u"[/\\\\:*?\"<>|\\x00-\\x1f]"_s);
        const QPixmap pm = full();
        const QString path = QFileDialog::getSaveFileName(
            window(), tr("Save picture"), QDir::home().filePath(QString(m_who.name).replace(bad, u"_"_s).left(80) + u".png"_s), tr("Pictures (*.png *.jpg)"));
        if (!path.isEmpty())
            Q_EMIT Library::self().notice(pm.save(path) ? tr("Picture saved") : tr("Could not write %1").arg(path), {});
    });
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, &PictureFolder::draw);
    start();
}

QSize PictureFolder::wanted(const QSize &most)
{
    const int side = qMin(Metrics::px(460), qMin(most.width(), most.height() - 96));
    return {qMax(220, side), qMax(200, side + 96)};
}

void PictureFolder::fit(const QSize &)
{
    QMetaObject::invokeMethod(this, [this] { draw(); }, Qt::QueuedConnection); // once the label has its size
    draw();
}

void PictureFolder::draw()
{
    const int side = qMax(40, qMin(m_picture->width(), m_picture->height()) - 8);
    const qreal dpr = devicePixelRatioF();
    QPixmap pm;
    if (!m_who.picture.isEmpty()) {
        pm = Thumbnails::self().url(sized(m_who.picture, 900), {side, side}, dpr, true);
        if (pm.isNull()) // the small one until the large one is here
            pm = Thumbnails::self().url(m_who.picture, {side, side}, dpr, true);
    }
    if (pm.isNull())
        pm = Thumbnails::self().avatar({}, m_who.name.startsWith('@'_L1) ? m_who.name.mid(1) : m_who.name, side, dpr);
    m_picture->setPixmap(pm);
}
