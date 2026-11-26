// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "dialogs/SignInDialog.h"

#include "services/Engine.h"
#include "theme/Glass.h"
#include "theme/Glyphs.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

SignInDialog::SignInDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Sign in"));
    setAttribute(Qt::WA_DeleteOnClose);
    Glass::install(this, parent && Glass::of(parent) && Glass::of(parent)->active());
    auto *col = new QVBoxLayout(this);
    auto *how = new QLabel(tr("Open the page below in your browser, enter this code and allow access. Google may say “YouTube on TV”, "
                              "because the app signs in the same way a TV does. Your password is never typed into this app."));
    how->setWordWrap(true);
    how->setMinimumWidth(qMin(400, parent ? qMax(260, parent->window()->width() - 60) : 400));
    col->addWidget(how);
    m_code = new QLabel(u"· · ·"_s);
    QFont f = m_code->font();
    f.setPointSizeF(f.pointSizeF() * 2.6);
    f.setBold(true);
    f.setLetterSpacing(QFont::AbsoluteSpacing, 3);
    m_code->setFont(f);
    m_code->setAlignment(Qt::AlignCenter);
    m_code->setMargin(14);
    m_code->setTextInteractionFlags(Qt::TextSelectableByMouse);
    col->addWidget(m_code);
    auto *row = new QHBoxLayout;
    m_open = new QPushButton(Glyphs::theme("internet-web-browser"), tr("Open page"));
    m_copy = new QPushButton(Glyphs::theme("edit-copy"), tr("Copy code"));
    m_retry = new QPushButton(Glyphs::theme("view-refresh"), tr("New code"));
    row->addStretch();
    for (auto *b : {m_open, m_copy, m_retry})
        row->addWidget(b);
    row->addStretch();
    col->addLayout(row);
    m_status = new QLabel;
    m_status->setAlignment(Qt::AlignCenter);
    m_status->setWordWrap(true);
    m_status->setForegroundRole(QPalette::PlaceholderText);
    col->addWidget(m_status);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    col->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto &e = Engine::self();
    const auto begin = [this, &e] {
        m_open->setEnabled(false);
        m_copy->setEnabled(false);
        m_retry->hide();
        m_status->setText(tr("Getting a code…"));
        e.startSignIn();
    };
    connect(&e, &Engine::signInCode, this, [this](const QString &code, const QString &url) {
        m_url = url;
        m_code->setText(code);
        m_open->setEnabled(true);
        m_copy->setEnabled(true);
        m_status->setText(tr("Waiting for you to allow access at %1").arg(QUrl(url).host() + QUrl(url).path()));
    });
    connect(&e, &Engine::signInFailed, this, &SignInDialog::fail);
    connect(&e, &Engine::signInDone, this, [this, &e] { e.signedIn() ? accept() : fail(tr("The code expired or access was not allowed.")); });
    connect(m_open, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl(m_url)); });
    connect(m_copy, &QPushButton::clicked, this, [this] { QGuiApplication::clipboard()->setText(m_code->text()); });
    connect(m_retry, &QPushButton::clicked, this, begin);
    connect(this, &QDialog::rejected, &e, &Engine::cancelSignIn);
    begin();
}

void SignInDialog::fail(const QString &error)
{
    m_code->setText(u"· · ·"_s);
    m_status->setText(error);
    m_open->setEnabled(false);
    m_copy->setEnabled(false);
    m_retry->show();
}
