// SPDX-License-Identifier: GPL-3.0-or-later
// Host-only integration test. All traffic is local and credentials are synthetic.
#include "Lobby.h"
#include "Keychain.h"
#include <QQmlApplicationEngine>
#include <openssl/pem.h>
#include <openssl/rsa.h>

// Host fixture only. Never link this backend into an iPhone build.
namespace LoginStore {
static QHash<QByteArray,QByteArray> records;
Result read(const QByteArray &scope,QByteArray &value) {
    if(!records.contains(scope))return Missing;
    value=records.value(scope);
    return Ok;
}
bool save(const QByteArray &scope,const QByteArray &value) {
    records.insert(scope,value);return true;
}
bool remove(const QByteArray &scope) {
    records.remove(scope);return true;
}
}

static QByteArray event(const QByteArray &cmd, const QCborValue &body, bool compress=false) {
    auto bytes=body.toCbor();
    return QCborValue(QCborArray{-2,compress?0x1421:0x421,cmd,compress?qCompress(bytes):bytes}).toCbor();
}
static bool until(std::function<bool()> ready) {
    QElapsedTimer t;t.start();
    while (!ready() && t.elapsed()<4500) {
        QCoreApplication::processEvents(QEventLoop::AllEvents,10);QThread::msleep(3);
    }
    return ready();
}

#define CHECK(c) if(!(c)){qWarning()<<"Lobby test failed at line"<<__LINE__;return 5;}
int mockLobby() {
    QTemporaryDir dir;
    QTcpServer srv;
    QUdpSocket udp;
    CHECK(srv.listen(QHostAddress::LocalHost,0))
    CHECK(udp.bind(QHostAddress(QHostAddress::LocalHost),srv.serverPort()))
    int udpResult=-1;
    QObject::connect(&udp,&QUdpSocket::readyRead,&udp,[&]{
        auto req=udp.receiveDatagram();
        if(req.data().startsWith("fkGetDetail,"))
            udpResult=int(udp.writeDatagram(QByteArray("[\"0.5.25+\",\"\",\"\",20,4]"),req.senderAddress(),quint16(req.senderPort())));
    });
    QByteArray scripts;
    QDataStream out(&scripts,QIODevice::WriteOnly);
    out<<QByteArray("packages/fixture/init.lua")<<QByteArray("return {}");
    const auto packed=qCompress(scripts);
    const auto hash=QCryptographicHash::hash(packed,QCryptographicHash::Sha256).toHex();
    auto save=[&](const QString &name,const QByteArray &data){
        QFile f(dir.filePath(name));return f.open(QIODevice::WriteOnly)&&f.write(data)==data.size();
    };
    CHECK(save("Scripts.fk",packed))
    auto key=EVP_RSA_gen(2048);
    CHECK(key)
    auto *pub=EVP_PKEY_get1_RSA(key);
    auto *bio=BIO_new(BIO_s_mem());
    CHECK(pub && bio && PEM_write_bio_RSAPublicKey(bio,pub))
    char *ptr=nullptr;
    auto n=BIO_get_mem_data(bio,&ptr);
    QByteArray pem(ptr,n);
    BIO_free(bio); RSA_free(pub);EVP_PKEY_free(key);
    QJsonObject cfg{{"host","127.0.0.1"},{"port",int(srv.serverPort())},{"scripts",QString::fromLatin1(hash)},
        {"count",1},{"packages",1},{"pin",QString::fromLatin1(QCryptographicHash::hash(pem,QCryptographicHash::Sha256).toHex())}};
    CHECK(save("Lobby.json",QJsonDocument(cfg).toJson()))
    Lobby lobby;
    CHECK(lobby.configure(dir.path()) && lobby.view()["ready"].toBool())
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"session",QVariant::fromValue<QObject*>(&lobby)}});
    engine.loadFromModule("Lab.Probe","Hall");
    CHECK(!engine.rootObjects().isEmpty())
    const bool ready=until([&]{return lobby.view()["status"].toString().startsWith("4 / 20");});
    qInfo()<<"Mock UDP response bytes"<<udpResult<<"decoded"<<ready;
    CHECK(ready)
    for(int i=0;i<5;i++) {
        if(i<=2)CHECK(LoginStore::records.isEmpty())
        if(i==4) {
            Lobby restarted;
            CHECK(restarted.configure(dir.path()))
            CHECK(restarted.view()["savedName"].toString()=="fixture")
            CHECK(LoginStore::records.size()==1 && LoginStore::records.cbegin().value()==QByteArray("fixture\0fake",12))
            lobby.loginSaved("different");
            CHECK(!lobby.view()["busy"].toBool())
            lobby.loginSaved("fixture");
        } else {
            lobby.login("fixture",i==3 ? "incorrect" : "fake");
        }
        CHECK(until([&]{return srv.hasPendingConnections();}))
        auto *peer=srv.nextPendingConnection();
        auto hello=event("NetworkDelayTest",i?pem:QByteArray("other"));
        peer->write(hello.left(12));peer->flush();
        QCoreApplication::processEvents();
        peer->write(hello.mid(12));
        if(i==0) {
            CHECK(until([&]{return !lobby.view()["busy"].toBool();}))
            CHECK(peer->bytesAvailable()==0 && lobby.view()["message"].toString().contains("公钥"))
            continue;
        }
        CHECK(until([&]{return peer->bytesAvailable()>0;}))
        auto frame=QCborValue::fromCbor(peer->readAll()).toArray();
        CHECK(frame.at(2).toByteArray()=="Setup" && frame.at(1).toInteger()==0x412)
        auto args=QCborValue::fromCbor(frame.at(3).toByteArray()).toArray();
        CHECK(args.size()==5 && args.at(1).toByteArray().size()==256 && args.at(2).toString().size()==32)
        if(i==1) {
            peer->write(event("UpdatePackage",QCborArray{}));
            CHECK(until([&]{return !lobby.view()["busy"].toBool();}))
            CHECK(lobby.view()["message"].toString().contains("扩展"))
            continue;
        }
        if(i==3) {
            peer->write(event("ErrorDlg",QString("password")));
            CHECK(until([&]{return !lobby.view()["busy"].toBool();}))
            CHECK(lobby.view()["savedName"].toString()=="fixture")
            continue;
        }
        if(i==2)CHECK(LoginStore::records.isEmpty())
        peer->write(event("Setup",QCborArray{1,QByteArray("fixture"),QByteArray("p")})+
            event("EnterLobby",QCborValue())+event("UpdatePlayerNum",QCborArray{2,4})+
            event("Heartbeat",QCborValue()));
        QByteArray replies;
        CHECK(until([&]{replies+=peer->readAll();return replies.contains("RefreshRoomList") && replies.contains("Heartbeat");}))
        peer->write(event("UpdateRoomList",QCborArray{QCborArray{7,QByteArray("Test"),QByteArray("demo"),1,2,true,false}},true));
        CHECK(until([&]{return lobby.view()["rooms"].toList().size()==1;}))
        CHECK(lobby.view()["online"].toBool() && lobby.view()["rooms"].toList().first().toMap()["locked"].toBool())
        lobby.logout();
        CHECK(lobby.view()["savedName"].toString()=="fixture")
        CHECK(!lobby.view()["online"].toBool() && lobby.view()["rooms"].toList().isEmpty())
    }
    lobby.forgetLogin();
    CHECK(lobby.view()["savedName"].toString().isEmpty() && LoginStore::records.isEmpty())
    qInfo()<<"PASS: save on lobby, restore, wrong account, failed replacement, saved login, forget (in-memory fixture)";
    CHECK(save("Scripts.fk",packed+"x"))
    Lobby invalid;
    CHECK(invalid.configure(dir.path()) && !invalid.view()["ready"].toBool())
    qInfo()<<"PASS: status, key mismatch, setup, package mismatch, lobby, heartbeat, rooms, logout, corrupt inventory";
    return 0;
}
