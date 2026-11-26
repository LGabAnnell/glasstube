// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

class Download;
class Page;
class QContextMenuEvent;
class QEnterEvent;
class QEvent;
class QLabel;
class QMouseEvent;
class QObject;
class QPaintEvent;
class QProgressBar;
class QResizeEvent;
class QToolButton;

/// One download in the Downloads page: its picture, progress, and pausing, playing or opening it.
class DownloadRow : public QWidget
{
public:
    DownloadRow(Download *d, Page *page);
    Download *download() const { return m_d; }

protected:
    void resizeEvent(QResizeEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override; // a finished file can be dragged into other programs
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void play();
    void menu(const QPoint &at);
    void picture();
    void refresh();
    Download *m_d;
    Page *m_page;
    QPoint m_from;
    QLabel *m_pic, *m_about, *m_status;
    QProgressBar *m_bar;
    QToolButton *m_main, *m_folder, *m_play, *m_more;
};
