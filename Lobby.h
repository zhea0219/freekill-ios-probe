// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QtCore/QtCore>
#include <QtNetwork/QtNetwork>
class ClientSocket;

class Lobby : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap view READ view NOTIFY changed)
public:
    explicit Lobby(QObject *parent = nullptr);
    ~Lobby() override;
    QVariantMap view() const { return fields; }
    bool configure(const QString &dir);
    Q_INVOKABLE void query();
    Q_INVOKABLE void login(QString name, QString password);
    Q_INVOKABLE void loginSaved(QString name);
    Q_INVOKABLE void forgetLogin();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void logout();
signals:
    void changed();
private:
    void close(const QString &message);
    void resetPassword();
    void beginLogin();
    bool readLogin(bool usePassword);
    void rememberLogin();
    void packet(const QCborArray &frame);
    void send(const QByteArray &command, const QCborValue &body);
    bool verify(const QByteArray &snapshot, int expected);
    enum Phase { Idle, Connecting, Authenticating, Waiting, Online } phase = Idle;
    QTimer deadline, statusTimer, roomTimer;
    QElapsedTimer watch;
    QPointer<QUdpSocket> udp;
    ClientSocket *client = nullptr;
    QHostAddress address;
    quint16 port = 0;
    QByteArray pin, pass, checksum, scope;
    bool rememberPending = false;
    QString user;
    QVariantMap fields;
};
