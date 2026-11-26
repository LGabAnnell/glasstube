// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "folders/Folder.h"

#include <functional>
class QLabel;

/// Someone's picture, large, over the page.
class PictureFolder : public Folder
{
    Q_OBJECT
public:
    /// `channel`: an id or an @handle, if known; empty otherwise.
    static PictureFolder *open(QWidget *from, const QString &picture, const QString &name, const QString &channel, const QRect &origin = {});
    /// The picture's address in this size.
    static QString sized(const QString &picture, int px);
    /// A press on `label` opens what `who` gives.
    struct Person
    {
        QString picture, name, channel;
    };
    static void attach(QLabel *label, std::function<Person()> who);

protected:
    QWidget *focusTarget() override { return box(); }
    QSize wanted(const QSize &most) override;
    void fit(const QSize &s) override;

private:
    PictureFolder(TabPage *host, QWidget *from, const Person &p, const QRect &origin);
    void draw();
    Person m_who;
    QLabel *m_picture;
};
