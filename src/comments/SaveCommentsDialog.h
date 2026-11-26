// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "model/Video.h"

#include <QDialog>

class QCheckBox;
class QRadioButton;
class QSpinBox;

/// How much of a comment section to keep: all of it, the first so many, or a part; with how many replies each.
/// Then saved to the comments page, and to a file if asked.
class SaveCommentsDialog : public QDialog
{
public:
    SaveCommentsDialog(QWidget *parent, const Video &video, const QString &key);

private:
    void addPortion(class QVBoxLayout *col);
    void addReplies(QVBoxLayout *col);
    void addButtons(QVBoxLayout *col);
    void enableChoices();
    void remember();
    void start(bool toFile);

    Video m_video;
    QString m_key;
    QRadioButton *m_all, *m_first, *m_part;
    QSpinBox *m_count, *m_from, *m_to, *m_each;
    QCheckBox *m_replies;
};
