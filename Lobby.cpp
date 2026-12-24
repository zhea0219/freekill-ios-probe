// SPDX-License-Identifier: GPL-3.0-or-later
#include "Lobby.h"
#include "Keychain.h"
#include "network/client_socket.h"
#include <openssl/rand.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <QTextDocumentFragment>

static QByteArray digest(const QByteArray &data, QCryptographicHash::Algorithm kind) {
    return QCryptographicHash::hash(data,kind).toHex();
}

static QByteArray unpack(const QByteArray &data, quint32 limit) {
    if (data.size() < 5) return {};
    const auto expected = qFromBigEndian<quint32>(data.constData());
    if (!expected || expected > limit) return {};
    QByteArray raw = qUncompress(data);
    return raw.size() == expected ? raw : QByteArray();
}

bool Lobby::verify(const QByteArray &compressed, int expected) {
    const auto raw = unpack(compressed,128u*1024*1024);
    qsizetype offset = 0;
    auto take = [&](int limit) -> QByteArray {
        if (raw.size()-offset < 4) return {};
        auto size = qFromBigEndian<quint32>(raw.constData()+offset);
        offset += 4;
        if (size > quint32(limit) || size > raw.size()-offset) {offset = raw.size()+1; return {};}
        offset += size;
        return raw.mid(offset-size,size);
    };
    QCryptographicHash list(QCryptographicHash::Md5);
    QSet<QByteArray> seen;
    for (int i=0;i<expected;i++) {
        const auto path = take(2048);
        const auto data = take(8388608);
        if (!path.startsWith("packages/") || path.contains("/../") || seen.contains(path)
            || !(path.endsWith(".lua")||path.endsWith(".qml")||path.endsWith(".js"))) return false;
        seen.insert(path);
        list.addData(path+"="+digest(data,QCryptographicHash::Md5)+";");
    }
    if (offset!=raw.size() || expected<1) return false;
    checksum=list.result().toHex();
    return true;
}

Lobby::Lobby(QObject *parent) : QObject(parent) {
    fields={{"ready",false},{"busy",false},{"online",false},{"loading",false},
        {"status","未检测"},{"message","未加载本地配置"},{"name",""},{"address",""},
        {"version",""},{"counts",""},{"packages",0},{"rooms",QVariantList{}},{"updated",""},
        {"host",""},{"port",""},{"description",""},{"notice",""},{"icon",""},{"occupancy","? / ??"},
        {"latency",""},{"savedName",""},{"storeWarning",""}};
    for (auto *timer : {&deadline,&statusTimer,&roomTimer}) timer->setSingleShot(true);
    connect(&deadline,&QTimer::timeout,this,[this] {close(phase==Online ?
        "连接已超时，请重新登录。" : "登录超时，请检查网络或服务器状态。");});
    connect(&roomTimer,&QTimer::timeout,this,[this]{
        fields["loading"]=false; fields["message"]="房间列表请求超时，请刷新。"; emit changed();
    });
    connect(&statusTimer,&QTimer::timeout,this,[this]{
        if (udp) {udp->deleteLater();udp=nullptr;}
        fields["status"]="未收到状态，可尝试登录"; emit changed();
    });
}

Lobby::~Lobby() {resetPassword();}

bool Lobby::configure(const QString &dir) {
    QFile file(dir+"/Lobby.json");
    if(!file.open(QIODevice::ReadOnly)) return false;
    fields["message"]="配置或脚本校验失败，请重新打包。";
    const auto cfg=QJsonDocument::fromJson(file.read(4096)).object();
    address=QHostAddress(cfg.value("host").toString());
    const int n=cfg.value("port").toInt();
    pin=cfg.value("pin").toString().toLatin1();
    QFile data(dir+"/Scripts.fk");
    if (address.isNull() || address.isMulticast() || n<1 || n>65535 || pin.size()!=64 ||
        !data.open(QIODevice::ReadOnly) || data.size()>64*1024*1024) return true;
    const auto scripts=data.readAll();
    if (digest(scripts,QCryptographicHash::Sha256)!=cfg.value("scripts").toString().toLatin1()
        || !verify(scripts,cfg.value("count").toInt())) return true;
    port=quint16(n);
    fields["ready"]=true;
    fields["address"]=address.toString()+":"+QString::number(port);
    fields["host"]=address.toString();
    fields["port"]=QString::number(port);
    if(QFile::exists(dir+"/Server.png"))
        fields["icon"]=QUrl::fromLocalFile(dir+"/Server.png").toString();
    fields["packages"]=cfg.value("packages").toInt();
    fields["message"]="";
    scope=digest(fields["address"].toString().toUtf8()+"|"+pin,QCryptographicHash::Sha256);
    readLogin(false);
    query();
    return true;
}

void Lobby::query() {
    if (!port || udp) return;
    auto *sock=new QUdpSocket(this);
    const QHostAddress local(address.protocol()==QAbstractSocket::IPv4Protocol
        ? QHostAddress::AnyIPv4 : QHostAddress::AnyIPv6);
    if (!sock->bind(local,0)) {
        sock->deleteLater();fields["status"]="状态查询不可用，可尝试登录";emit changed();return;
    }
    udp=sock;
    connect(sock,&QUdpSocket::readyRead,this,[this,sock] {
        while (sock==udp && sock->hasPendingDatagrams()) {
            const auto reply=sock->receiveDatagram(32768);
            if(!reply.senderAddress().isEqual(address,QHostAddress::ConvertV4MappedToIPv4)
               || reply.senderPort()!=port) continue;
            const auto a=QJsonDocument::fromJson(reply.data()).array();
            if(a.size()<5 || !a[0].isString() || !a[3].isDouble() || !a[4].isDouble()) continue;
            statusTimer.stop();
            fields["status"]=QString("%1 / %2 在线   ·   %3 ms").arg(a[4].toInt()).arg(a[3].toInt()).arg(watch.elapsed());
            fields["version"]=a[0].toString().left(15);
            fields["occupancy"]=QString("%1/%2").arg(a[4].toInt()).arg(a[3].toInt());
            fields["latency"]=QString("%1 ms").arg(watch.elapsed());
            fields["description"]=QTextDocumentFragment::fromHtml(a[2].toString().left(4096)).toPlainText().trimmed();
            udp=nullptr;
            sock->deleteLater();
            emit changed();
        }
    });
    fields["status"]="正在检测…"; fields["version"]="";
    fields["occupancy"]="? / ??";fields["latency"]="";emit changed();
    watch.start(); statusTimer.start(4000);
    if(sock->writeDatagram(QByteArray("fkGetDetail,ios"),address,port)<0)statusTimer.start(1);
}

static void wipe(QByteArray &data) {
    if(!data.isEmpty()) OPENSSL_cleanse(data.data(),size_t(data.size()));
    data.clear();
}

void Lobby::resetPassword() {
    wipe(pass);
    rememberPending=false;
}

bool Lobby::readLogin(bool usePassword) {
    QByteArray record;
    const auto status=LoginStore::read(scope,record);
    const auto split=record.indexOf('\0');
    const auto name=split>0 ? QString::fromUtf8(record.constData(),split) : QString();
    bool valid=status==LoginStore::Ok && split>0 && split<=64 &&
        record.size()>split+1 && record.size()-split-1<=128 &&
        record.indexOf('\0',split+1)<0 && name.trimmed()==name;
    if(usePassword && valid && name==user) {
        pass=QByteArray(record.constData()+split+1,record.size()-split-1);
    }
    wipe(record);
    fields["savedName"]=valid ? name : QString();
    fields["storeWarning"]=!valid && status!=LoginStore::Missing ?
        QStringLiteral("无法读取本机钥匙串，请解锁后重试或手动输入密码。") : QString();
    return valid && (!usePassword || name==user);
}

void Lobby::rememberLogin() {
    if(rememberPending && !pass.isEmpty()) {
        auto record=user.toUtf8();
        record.append('\0').append(pass);
        if(LoginStore::save(scope,record)) {
            fields["savedName"]=user;
            fields["storeWarning"]="";
        } else {
            fields["storeWarning"]="本次登录成功，但密码未能保存到本机钥匙串。";
        }
        wipe(record);
    }
    resetPassword();
}

void Lobby::forgetLogin() {
    if(phase!=Idle || scope.isEmpty())return;
    if(LoginStore::remove(scope)) {
        fields["savedName"]="";fields["storeWarning"]="";fields["message"]="已清除本机保存的登录信息。";
        user.clear();
    } else fields["storeWarning"]="清除失败，请解锁后重试。";
    emit changed();
}

void Lobby::loginSaved(QString name) {
    if(!port || phase!=Idle || name.isEmpty() || name!=fields["savedName"].toString())return;
    user=name;
    if(!readLogin(true)){close("无法使用已存密码，请重新输入。");return;}
    beginLogin();
}

void Lobby::close(const QString &msg) {
    deadline.stop();roomTimer.stop();
    phase=Idle;
    resetPassword();
    if(client) {
        auto *old=client;client=nullptr;
        QObject::disconnect(old,nullptr,this,nullptr);
        old->disconnectFromHost();
        old->deleteLater();
    }
    fields["busy"]=false;fields["online"]=false;fields["loading"]=false;
    fields["name"]="";fields["counts"]="";fields["rooms"]=QVariantList{};
    fields["message"]=msg;fields["updated"]="";fields["notice"]="";
    emit changed();
}

void Lobby::logout() {close("已断开连接。");}

void Lobby::login(QString name,QString password) {
    if(!port || phase!=Idle) return;
    name=name.trimmed();
    if(name.isEmpty() || name.toUtf8().size()>64 || password.isEmpty() ||
       password.toUtf8().size()>128 || password.contains(QChar::Null) || name.contains(QChar::Null)) {
        close("请检查游戏账号和密码。");return;
    }
    user=name;pass=password.toUtf8();rememberPending=true;
    beginLogin();
}

void Lobby::beginLogin() {
    phase=Connecting;
    fields["busy"]=true;fields["message"]="正在核对服务器身份…";emit changed();
    auto *channel=new ClientSocket;
    channel->setParent(this);
    client=channel;
    connect(channel,&ClientSocket::message_got,this,&Lobby::packet);
    connect(channel,&ClientSocket::error_message,this,[this](const QString &){close("连接失败或已断开，请检查网络。");});
    connect(channel,&ClientSocket::disconnected,this,[this]{close("服务器已断开连接。");});
    deadline.start(15000);
    channel->connectToHost(address.toString(),port);
}

void Lobby::send(const QByteArray &command,const QCborValue &body) {
    if(client) client->send(QCborValue(QCborArray{-2,0x412,command,body.toCbor()}).toCbor());
}

void Lobby::refresh() {
    if(phase!=Online || roomTimer.isActive())return;
    fields["loading"]=true;fields["message"]="";
    roomTimer.start(8000);emit changed();
    send("RefreshRoomList",QCborValue(QString("")));
}

static QString asText(const QCborValue &v) {
    return v.isByteArray()?QString::fromUtf8(v.toByteArray()):v.toString();
}

static QByteArray seal(const QByteArray &key,const QByteArray &password) {
    BIO *bio=BIO_new_mem_buf(key.constData(),int(key.size()));
    if(!bio)return {};
    RSA *rsa=PEM_read_bio_RSAPublicKey(bio,nullptr,nullptr,nullptr);
    BIO_free(bio);
    if(!rsa)return {};
    unsigned char seed[16];
    QByteArray cipher;
    if(RSA_size(rsa)>=256 && RAND_bytes(seed,16)==1) {
        auto plain=QByteArray(reinterpret_cast<const char*>(seed),16).toHex()+password;
        cipher.resize(RSA_size(rsa));
        const int n=RSA_public_encrypt(int(plain.size()),
            reinterpret_cast<const unsigned char*>(plain.constData()),
            reinterpret_cast<unsigned char*>(cipher.data()),rsa,RSA_PKCS1_PADDING);
        OPENSSL_cleanse(plain.data(),size_t(plain.size()));
        OPENSSL_cleanse(seed,sizeof seed);
        if(n!=cipher.size())cipher.clear();
    }
    RSA_free(rsa);return cipher;
}

void Lobby::packet(const QCborArray &frame) {
    if(phase==Idle || frame.size()!=4 || frame[0].toInteger()!=-2) return;
    const auto kind=frame[1].toInteger();
    if((kind & ~0x1000)!=0x421) return;
    const auto cmd=frame[2].toByteArray();
    auto raw=frame[3].toByteArray();
    if(raw.size()>4194304){close("消息过大，已断开。");return;}
    if(kind & 0x1000) raw=unpack(raw,4194304);
    if(cmd=="ErrorDlg" || cmd=="ErrorMsg" || cmd=="UpdatePackage") {
        QString msg="服务器拒绝了请求。";
        if(cmd=="UpdatePackage"||raw.contains("MD5"))msg="扩展已变化，请重新同步脚本包。";
        else if(raw.contains("password"))msg="游戏账号或密码错误。";
        else if(raw.contains("version"))msg="客户端版本与服务器不匹配。";
        else if(raw.contains("full"))msg="服务器人数已满。";
        else if(raw.contains("banned"))msg="此账号或设备暂时无法登录。";
        else if(raw.contains("others logged"))msg="该账号在其他设备登录。";
        if(cmd=="ErrorMsg" && phase==Online){fields["message"]=msg;emit changed();}
        else close(msg);
        return;
    }
    if(cmd=="Heartbeat") {if(phase==Online)deadline.start(180000);send("Heartbeat",QCborValue(QString("")));return;}
    if(cmd=="EnterRoom") {close("该账号正在对局中，请用完整客户端重连。");return;}
    if(cmd=="EnterLobby" && phase==Waiting) {
        rememberLogin();
        phase=Online;fields["busy"]=false;fields["online"]=true;fields["message"]="";
        deadline.start(180000);refresh();return;
    }
    if(cmd!="NetworkDelayTest" && cmd!="Setup" && cmd!="UpdatePlayerNum" && cmd!="UpdateRoomList"
       && cmd!="SetServerSettings")return;
    QCborParserError err;
    const auto data=QCborValue::fromCbor(raw,&err);
    if(err.error!=QCborError::NoError){close("无法识别服务器数据。");return;}
    if(cmd=="NetworkDelayTest" && phase==Connecting) {
        const auto key=data.toByteArray();
        if(key.isEmpty() || digest(key,QCryptographicHash::Sha256)!=pin){
            close("服务器公钥不匹配，未发送登录信息。");return;
        }
        const auto encrypted=seal(key,pass);
        if(!rememberPending) resetPassword();
        if(encrypted.isEmpty()){close("无法加密登录信息。");return;}
        QSettings prefs;
        auto uuid=prefs.value("installId").toString();
        if(uuid.isEmpty()){
            uuid=QUuid::createUuid().toString(QUuid::WithoutBraces);
            prefs.setValue("installId",uuid);
        }
        phase=Authenticating;fields["message"]="正在登录…";emit changed();
        send("Setup",QCborArray{user,encrypted,QString::fromLatin1(checksum),QString("0.5.27"),uuid});
        return;
    }
    const auto a=data.toArray();
    if(cmd=="SetServerSettings" && a.size()>0) {
        fields["notice"]=QTextDocumentFragment::fromHtml(asText(a[0]).left(8192)).toPlainText().trimmed();
        emit changed();
    } else if(cmd=="Setup" && phase==Authenticating) {
        if(a.size()<3 || asText(a[1])!=user){close("账号信息与服务器响应不符。");return;}
        phase=Waiting;fields["name"]=user;fields["message"]="正在进入大厅…";emit changed();
    } else if(cmd=="UpdatePlayerNum" && a.size()>=2) {
        fields["counts"]=QString("大厅 %1 人   /   全服 %2 人").arg(a[0].toInteger()).arg(a[1].toInteger());emit changed();
    } else if(cmd=="UpdateRoomList" && phase==Online && data.isArray()) {
        QVariantList rooms;
        for(const auto &entry:a){
            const auto r=entry.toArray();
            if(r.size()<7 || rooms.size()>=500)continue;
            rooms.append(QVariantMap{{"number",r[0].toInteger()},{"title",asText(r[1]).left(60)},
                {"mode",asText(r[2]).left(48)},{"players",r[3].toInteger()},{"capacity",r[4].toInteger()},
                {"locked",r[5].toBool()},{"old",r[6].toBool()}});
        }
        roomTimer.stop();fields["loading"]=false;fields["rooms"]=rooms;
        fields["updated"]=QTime::currentTime().toString("HH:mm:ss");fields["message"]="";
        emit changed();
    }
}
