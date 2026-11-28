// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>

#include <memory>

/// Serves `body` with byte ranges, as googlevideo.com does; the first `refuse` requests get 403.
struct FakeMediaServer
{
    QTcpServer server;
    QByteArray body;
    int refuse = 0, requests = 0;
    explicit FakeMediaServer(QByteArray data, int refused)
        : body(std::move(data))
        , refuse(refused)
    {
        server.listen(QHostAddress::LocalHost);
        QObject::connect(&server, &QTcpServer::newConnection, &server, [this] {
            while (QTcpSocket *c = server.nextPendingConnection()) {
                auto buffer = std::make_shared<QByteArray>();
                QObject::connect(c, &QTcpSocket::disconnected, c, &QObject::deleteLater);
                QObject::connect(c, &QTcpSocket::readyRead, c, [this, c, buffer] {
                    *buffer += c->readAll();
                    for (qsizetype end; (end = buffer->indexOf("\r\n\r\n")) >= 0;) {
                        const QByteArray head = buffer->left(end).toLower();
                        buffer->remove(0, end + 4);
                        answer(c, head);
                    }
                });
            }
        });
    }
    QString url() const { return QStringLiteral("http://127.0.0.1:%1/videoplayback").arg(server.serverPort()); }

private:
    void answer(QTcpSocket *c, const QByteArray &head)
    {
        if (++requests <= refuse) {
            c->write("HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\n\r\n");
            return;
        }
        qint64 from = 0, to = body.size() - 1;
        const qsizetype r = head.indexOf("range: bytes=");
        if (r >= 0) {
            const QList<QByteArray> span = head.mid(r + 13, head.indexOf('\r', r) - r - 13).split('-');
            from = span.value(0).toLongLong();
            if (!span.value(1).isEmpty())
                to = qMin(to, span.value(1).toLongLong());
        }
        const QByteArray part = body.mid(from, to - from + 1);
        c->write("HTTP/1.1 206 Partial Content\r\nContent-Length: " + QByteArray::number(part.size()) + "\r\nContent-Range: bytes "
                 + QByteArray::number(from) + '-' + QByteArray::number(to) + '/' + QByteArray::number(body.size()) + "\r\n\r\n" + part);
    }
};
