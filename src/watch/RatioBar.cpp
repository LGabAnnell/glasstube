// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/RatioBar.h"

#include "theme/Glyphs.h"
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

void RatioBar::set(double likes)
{
    m_likes = likes;
    update();
}

void RatioBar::paintEvent(QPaintEvent *)
{
    if (m_likes < 0)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    QColor back = palette().color(QPalette::WindowText);
    back.setAlpha(60);
    p.setBrush(back);
    p.drawRoundedRect(rect(), 1.5, 1.5);
    p.setBrush(palette().color(QPalette::Highlight));
    p.drawRoundedRect(QRectF(0, 0, width() * m_likes, height()), 1.5, 1.5);
}
