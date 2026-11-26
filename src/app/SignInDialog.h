// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QDialog>
class QLabel;
class QPushButton;

/// Signs in the way a TV does: a short code entered on Google's own page.
class SignInDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SignInDialog(QWidget *parent);

private:
    void fail(const QString &error);
    QLabel *m_code, *m_status;
    QPushButton *m_open, *m_copy, *m_retry;
    QString m_url;
};
