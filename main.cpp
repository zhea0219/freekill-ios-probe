// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtCore/QtCore>
#include <QtNetwork/QtNetwork>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <lua.hpp>
#include "network/client_socket.h"
#include "Lobby.h"

// Run an embedded, fixed Lua chunk. No library for file access or downloaded code.
static bool checkLua() {
    lua_State *L = luaL_newstate();
    if (!L) return false;
    const bool ok = luaL_dostring(L, "local p = {19, 23}; return p[1]+p[2]") == LUA_OK
        && lua_isinteger(L, -1) && lua_tointeger(L, -1) == 42;
    lua_close(L);
    return ok;
}

class Probe : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool luaOk READ luaOk CONSTANT)
    Q_PROPERTY(int state READ state NOTIFY changed)
public:
    bool luaOk() const { return lua; }
    int state() const { return status; }
    Q_INVOKABLE void run() {
        if (status == 1) return;
        status = 1;
        emit changed();
        auto *test = new QObject(this);
        auto *server = new QTcpServer(test);
        auto *client = new ClientSocket();
        client->setParent(test);
        auto finish = [this, test](bool ok) {
            if (active != test) return;
            active = nullptr;
            status = ok ? 2 : 3;
            test->deleteLater();
            emit changed();
        };
        active = test;
        if (!server->listen(QHostAddress::LocalHost, 0)) {
            finish(false);
            return;
        }
        const QByteArray nonce = QUuid::createUuid().toRfc4122();
        const QCborArray payload{17, nonce, QCborArray{1, 2}};
        connect(server, &QTcpServer::newConnection, test, [server, payload] {
            auto *peer = server->nextPendingConnection();
            server->close();
            if (peer) peer->write(QCborValue(payload).toCbor());
        });
        connect(client, &ClientSocket::message_got, test,
                [finish, payload](const QCborArray &a) { finish(a == payload); });
        connect(client, &ClientSocket::error_message, test,
                [finish](const QString &) { finish(false); });
        QTimer::singleShot(4000, test, [finish] { finish(false); });
        client->connectToHost(QStringLiteral("127.0.0.1"), server->serverPort());
    }
signals:
    void changed();
private:
    const bool lua = checkLua();
    int status = 0;
    QObject *active = nullptr;
};

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setOrganizationName("FKProbe");
    app.setApplicationName("FKProbe");
#ifndef Q_OS_IOS
    if (app.arguments().contains("--lobby-test")) {
        extern int mockLobby();
        return mockLobby();
    }
#endif
    Probe probe;
    Lobby lobby;
    QQmlApplicationEngine engine;
    if (!app.arguments().contains("--self-test") && lobby.configure(app.applicationDirPath())) {
        engine.setInitialProperties({{"session", QVariant::fromValue<QObject *>(&lobby)}});
        engine.loadFromModule("Lab.Probe", "Hall");
        if (engine.rootObjects().isEmpty()) return 2;
        return app.exec();
    }
    engine.setInitialProperties({{"probe", QVariant::fromValue<QObject *>(&probe)}});
    engine.loadFromModule("Lab.Probe", "Main");
    if (engine.rootObjects().isEmpty()) return 2;
    if (app.arguments().contains("--self-test")) {
        QObject::connect(&probe, &Probe::changed, &app, [&] {
            if (probe.state() < 2) return;
            qInfo() << "Lua" << probe.luaOk() << "CBOR" << (probe.state() == 2);
            app.exit(probe.luaOk() && probe.state() == 2 ? 0 : 3);
        });
        QTimer::singleShot(8000, &app, [&] { app.exit(4); });
    }
    QTimer::singleShot(0, &probe, &Probe::run);
    return app.exec();
}
#include "main.moc"
