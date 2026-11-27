// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "settings/SettingsDialog.h"

#include "settings/SettingsPage.h"
#include "theme/Glass.h"

#include <QDialogButtonBox>
#include <QPointer>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

static QPointer<SettingsDialog> shown;

void SettingsDialog::openFor(QWidget *parent)
{
    if (shown) {
        shown->raise();
        shown->activateWindow();
        return;
    }
    shown = new SettingsDialog(parent ? parent->window() : nullptr);
    shown->open();
}

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Configure GlassTube"));
    setAttribute(Qt::WA_DeleteOnClose);
    Glass::install(this, parent && Glass::of(parent) && Glass::of(parent)->active());
    resize(qMin(680, parent ? parent->width() - 40 : 680), qMin(760, parent ? parent->height() - 40 : 760));
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(12, 12, 12, 12);
    col->addWidget(createSettingsPage(), 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    col->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}
