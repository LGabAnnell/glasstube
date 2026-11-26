// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "net/Network.h"

#include <QCoreApplication>
#include <QNetworkAccessManager>

QNetworkAccessManager *Network::shared()
{
    static auto *manager = [] {
        auto *m = new QNetworkAccessManager(qApp);
        m->setTransferTimeout(15000); // a stalled line should not leave a request hanging forever
        return m;
    }();
    return manager;
}

QNetworkRequest Network::request(const QUrl &url)
{
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader, "glasstube");
    return r;
}
