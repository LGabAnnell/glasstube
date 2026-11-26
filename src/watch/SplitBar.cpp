// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/SplitBar.h"

#include "comments/CommentsDialog.h"
#include "theme/Glyphs.h"
#include "theme/Metrics.h"
#include "watch/WatchPage.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

using namespace Qt::StringLiterals;

SplitBar::SplitBar(QWidget *parent)
    : QWidget(parent)
{
    setCursor(Qt::SplitVCursor);
    setToolTip(WatchPage::tr("Drag, or scroll below the video, to change its size. Double-click to switch."));
    setAttribute(Qt::WA_Hover);
}

void SplitBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    QColor c = palette().color(QPalette::WindowText);
    c.setAlpha(underMouse() ? 170 : 80);
    p.setBrush(c);
    const QSizeF s(44, 4);
    p.drawRoundedRect(QRectF(QPointF((width() - s.width()) / 2, (height() - s.height()) / 2), s), 2, 2);
}
