/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers.
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QCoreApplication>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>
#include <QRegularExpression>
#include <QTimer>

#include <functional>
#include <string>
#include <unistd.h>

/// Optional, same-user access to the server's existing switch-to-computer action.
class GnomacInputServer : public QLocalServer
{
public:
  using Complete = std::function<void(bool)>;
  using Switch = std::function<void(std::string, Complete)>;

  GnomacInputServer(const QString &path, Switch request)
  {
    setSocketOptions(UserAccessOption);
    setMaxPendingConnections(1);
    connect(this, &QLocalServer::newConnection, this, [this, request] {
      auto *client = nextPendingConnection();
      if (client == nullptr)
        return;
      if (m_client) {
        client->abort();
        client->deleteLater();
        return;
      }
      m_client = client;
      client->setReadBufferSize(102);
      connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
      QTimer::singleShot(650, client, &QLocalSocket::disconnectFromServer);
      auto read = [client, request] {
        if (client->bytesAvailable() < 102 && !client->canReadLine())
          return;
        QObject::disconnect(client, &QLocalSocket::readyRead, client, nullptr);
        const QByteArray name = client->readAll();
        static const QRegularExpression allowed(QStringLiteral("\\A[A-Za-z0-9._-]{1,100}\\n\\z"));
        if (!allowed.match(QString::fromLatin1(name)).hasMatch()) {
          client->write("reject\n");
          client->disconnectFromServer();
          return;
        }

        // Completion runs on the core thread. Touch the socket on the Qt thread only.
        const QPointer<QLocalSocket> socket(client);
        request(name.chopped(1).toStdString(), [socket](bool accepted) {
          QMetaObject::invokeMethod(QCoreApplication::instance(), [socket, accepted] {
            if (socket && socket->state() == QLocalSocket::ConnectedState) {
              socket->write(accepted ? "ok\n" : "reject\n");
              socket->disconnectFromServer();
            }
          }, Qt::QueuedConnection);
        });
      };
      connect(client, &QLocalSocket::readyRead, client, read);
      read();
    });

    // A private parent is required even on systems that ignore socket permissions.
    const QFileInfo file(path);
    const QFileInfo parent(file.absolutePath());
    constexpr auto shared = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup |
                            QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    if (file.isAbsolute() && parent.isDir() && !parent.isSymLink() && parent.ownerId() == geteuid() &&
        !(parent.permissions() & shared))
      listen(path);
  }

private:
  QPointer<QLocalSocket> m_client;
};
