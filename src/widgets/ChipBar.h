// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

class QScrollArea;
class QWheelEvent;

/// One row of exclusive choices; scrolls sideways when it does not fit.
class ChipBar : public QWidget
{
    Q_OBJECT
public:
    explicit ChipBar(const QStringList &names, QWidget *parent = nullptr);
    void setNames(const QStringList &names);
    QString current() const { return m_current; }
    void pick(const QString &name); // without telling
Q_SIGNALS:
    void picked(const QString &name);

protected:
    void wheelEvent(QWheelEvent *e) override;

private:
    class QScrollArea *m_area;
    QString m_current;
};
