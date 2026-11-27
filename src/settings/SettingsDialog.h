// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QDialog>

/// Configure GlassTube: every setting, in a dialog as KDE applications have it. Changes apply as they are made.
class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    /// Opens one, or brings the one already open to the front.
    static void openFor(QWidget *parent);

private:
    explicit SettingsDialog(QWidget *parent);
};
