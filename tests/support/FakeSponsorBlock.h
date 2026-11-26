// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

#include <memory>

using namespace Qt::StringLiterals;

/// Stands in for SponsorBlock's server: nothing from the tests reaches the real one.
struct FakeSponsorBlock
{
    QTcpServer server;
    struct Request
    {
        QByteArray method;
        QUrl url;
        QJsonObject body;
    };
    QList<Request> got;
    FakeSponsorBlock()
    {
        server.listen(QHostAddress::LocalHost);
        QObject::connect(&server, &QTcpServer::newConnection, &server, [this] {
            while (QTcpSocket *c = server.nextPendingConnection()) {
                auto buffer = std::make_shared<QByteArray>();
                QObject::connect(c, &QTcpSocket::disconnected, c, &QObject::deleteLater);
                QObject::connect(c, &QTcpSocket::readyRead, c, [this, c, buffer] {
                    *buffer += c->readAll();
                    const qsizetype end = buffer->indexOf("\r\n\r\n");
                    if (end < 0)
                        return;
                    const QList<QByteArray> lines = buffer->left(end).split('\n');
                    qsizetype length = 0;
                    for (const QByteArray &l : lines)
                        if (l.toLower().startsWith("content-length:"))
                            length = l.mid(15).trimmed().toLongLong();
                    if (buffer->size() < end + 4 + length)
                        return;
                    const QList<QByteArray> first = lines.first().trimmed().split(' ');
                    Request r {first.value(0), QUrl(u"http://x"_s + QString::fromUtf8(first.value(1))),
                               QJsonDocument::fromJson(buffer->mid(end + 4, length)).object()};
                    got << r;
                    buffer->clear();
                    int status = 200;
                    QByteArray reply;
                    const QString path = r.url.path();
                    if (path == "/api/skipSegments"_L1 && r.method == "POST") {
                        const auto segs = r.body["segments"_L1].toArray();
                        if (segs.first().toObject()["segment"_L1].toArray().first().toDouble() < 1) {
                            status = 403;
                            reply = "Segments at the very start are locked on this video";
                        } else {
                            QJsonArray out;
                            for (int i = 0; i < segs.size(); ++i)
                                out << QJsonObject {{u"UUID"_s, u"made-uuid-%1-0123456789abcdef"_s.arg(got.size() * 10 + i)},
                                                    {u"category"_s, segs[i].toObject()["category"_L1]},
                                                    {u"segment"_s, segs[i].toObject()["segment"_L1]}};
                            reply = QJsonDocument(out).toJson(QJsonDocument::Compact);
                        }
                    } else if (path == "/api/userInfo"_L1) {
                        reply = R"({"userName":"tester","segmentCount":3,"viewCount":1200,"minutesSaved":95.5})";
                    } else if (path.startsWith("/api/skipSegments/"_L1)) {
                        reply = "[]";
                    }
                    c->write("HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Type: text/plain\r\nConnection: close\r\nContent-Length: "
                             + QByteArray::number(reply.size()) + "\r\n\r\n" + reply);
                    c->disconnectFromHost();
                });
            }
        });
    }
    QString address() const { return u"http://127.0.0.1:%1"_s.arg(server.serverPort()); }
    const Request *last(const QString &path) const
    {
        for (qsizetype i = got.size() - 1; i >= 0; --i)
            if (got[i].url.path() == path)
                return &got[i];
        return nullptr;
    }
};
