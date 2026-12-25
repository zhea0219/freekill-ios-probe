// SPDX-License-Identifier: GPL-3.0-or-later
#include "pch.h"
#include <QtEndian>
#include "core/c-wrapper.h"
#include "Mobile.h"
#include "RuntimeEntry.h"
#include "BuiltinMedia.h"
#include "Keychain.h"
#include "ui/qmlbackend.h"
#include "core/packman.h"
#include "ui/spine/spineregister.h"
#include <QQuickStyle>
#include <QQuickWindow>
#include <QtConcurrent>
#include <git2.h>
#include <openssl/crypto.h>

namespace Mobile {
static QJsonObject profile;
static QByteArray scope;
static QString home;
static const QString marker = QStringLiteral("•••••••• (Keychain)");
static QByteArray hash(const QByteArray &data) {
    return QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex();
}
static QByteArray readFile(const QString &path) {
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly))return {};
    return f.readAll();
}
static bool writeFile(const QString &path,const QByteArray &bytes) {
    QSaveFile out(path);
    return out.open(QIODevice::WriteOnly) && out.write(bytes)==bytes.size() && out.commit();
}
static void zero(QByteArray &v) {
    if(!v.isEmpty())OPENSSL_cleanse(v.data(),size_t(v.size()));
    v.clear();
}
static QString remembered(QString *password=nullptr,const QString &expected={}) {
    QByteArray record;
    if(scope.isEmpty() || LoginStore::read(scope,record)!=LoginStore::Ok)return {};
    const int split=record.indexOf('\0');
    QString name;
    if(split>0 && split<=64 && record.size()>split+1 && record.size()-split-1<=128) {
        name=QString::fromUtf8(record.constData(),split);
        if(password && name==expected)*password=QString::fromUtf8(record.constData()+split+1,record.size()-split-1);
    }
    zero(record);
    return name;
}
bool matches(const QString &addr,quint16 port) {
    return addr==profile.value("host").toString() && port==profile.value("port").toInt();
}
bool credentials(const QString &name,QString &password,const QString &key,bool owner) {
    if(name.isEmpty() || name.toUtf8().size()>64 || name.contains(QChar::Null))return false;
    if(owner && hash(key.toUtf8())!=profile.value("pin").toString().toLatin1())return false;
    if(password==marker && (!owner || remembered(&password,name)!=name))return false;
    return !password.contains(QChar::Null) && password.toUtf8().size()<=128;
}
void accepted(const QString &name,const QString &password) {
    if(name.isEmpty() || password.isEmpty() || password==marker)return;
    auto record=name.toUtf8();
    record.append('\0').append(password.toUtf8());
    if(!LoginStore::save(scope,record) && Backend)Backend->showToast(QStringLiteral("登录成功，本机钥匙串保存失败。"));
    zero(record);
}
QString load(const QString &json) {
    auto obj=QJsonDocument::fromJson(json.toUtf8()).object();
    BuiltinMedia::resetStaleDefaults(obj,home);
    auto list=obj.value("favoriteServers").toArray();
    auto name=remembered();
    auto host=profile.value("host").toString();
    int port=profile.value("port").toInt();
    for(qsizetype i=list.size();i>0;--i) {
        auto e=list.at(i-1).toObject();
        if(matches(e.value("addr").toString(),e.value("port").toVariant().toInt()))list.removeAt(i-1);
    }
    list.prepend(QJsonObject{{"addr",host},{"port",port},{"name","FreeKill"},
                            {"username",name},{"password",name.isEmpty()?QString():marker}});
    obj["favoriteServers"]=list;
    obj["lastLoginServer"]=host;
    if(!obj.contains("language")) obj["language"]="zh_CN";
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}
static QJsonValue scrub(const QJsonValue &value) {
    if(value.isObject()){
        auto result=value.toObject();
        for(auto k:result.keys()) {
            auto key=k.toLower();
            if(key.contains("password") || key=="savedpassword" || key=="token") result.remove(k);
            else result[k]=scrub(result.value(k));
        }
        return result;
    }
    if(value.isArray()) {
        QJsonArray result;
        for(auto v:value.toArray())result.append(scrub(v));
        return result;
    }
    return value;
}
void save(const QString &json) {
    auto doc=QJsonDocument::fromJson(json.toUtf8());
    if(doc.isObject())writeFile(home+"/freekill.client.config.json",QJsonDocument(scrub(doc.object()).toObject()).toJson());
}
static QJsonObject pack(const QString &name) {
    for(const auto &it:profile.value("packages").toArray())
        if(it.toObject().value("name").toString()==name)return it.toObject();
    return {};
}
bool bundled(const QString &name) {
    return !pack(name).isEmpty() && QFileInfo::exists(home+"/packages/"+name) &&
        !QFileInfo::exists(home+"/packages/"+name+"/.git");
}
// For the first Git update, clone off to the side before touching a shipped pack.
bool stage(const QString &name,const QString &url,const QString &revision) {
    auto entry=pack(name);
    if(entry.isEmpty())return false;
    if(!revision.isEmpty() && entry.value("hash").toString()==revision)return true;
    auto remote=entry.value("url").toString();
    if(remote.isEmpty() || (!url.isEmpty() && remote!=url))return false;
    QTemporaryDir temp(home+"/stage-XXXXXX");
    if(!temp.isValid())return false;
    auto fresh=temp.filePath("checkout");
    git_repository *repo=nullptr;
    if(git_clone(&repo,remote.toUtf8(),fresh.toUtf8(),nullptr)!=0)return false;
    bool ok=true;
    if(!revision.isEmpty()) {
        git_object *target=nullptr;
        git_checkout_options options=GIT_CHECKOUT_OPTIONS_INIT;
        options.checkout_strategy=GIT_CHECKOUT_FORCE;
        ok=git_revparse_single(&target,repo,revision.toUtf8())==0 &&
           git_checkout_tree(repo,target,&options)==0 &&
           git_repository_set_head_detached(repo,git_object_id(target))==0;
        git_object_free(target);
    }
    git_repository_free(repo);
    if(!ok || !QFile::exists(fresh+(name=="freekill-core"?"/Fk/main.qml":"/init.lua")))return false;
    QString dir=home+"/packages/"+name;
    QString backup=home+"/previous-"+name+"-"+QUuid::createUuid().toString(QUuid::WithoutBraces);
    QDir d;
    if(!d.rename(dir,backup))return false;
    if(d.rename(fresh,dir))return true;
    d.rename(backup,dir);
    return false;
}
}
using namespace Mobile;

class Startup : public QObject {
    Q_OBJECT
public:
    Q_INVOKABLE void begin(){if(ready){ready=false;emit start();}}
    Q_INVOKABLE void forget(){
        if(!ready)return;
        emit status(LoginStore::remove(scope)?QStringLiteral("已清除本机登录信息"):QStringLiteral("未能清除，请解锁后重试"),100,true,false);
    }
    bool ready=false;
signals:
    void status(QString text,int percent,bool done,bool hasLogin);
    void start();
};

static QString prepareRuntime(Startup *ui) {
    const auto folder=QCoreApplication::applicationDirPath();
    const auto revision=profile.value("runtime").toString();
    if(!QRegularExpression("^[a-f0-9]{64}$").match(revision).hasMatch())return "资源清单无效";
    auto base=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if(base.isEmpty() || !QDir().mkpath(base))return "无法创建应用目录";
    home=base+"/runtime-"+revision.left(20);
    if(readFile(home+"/.complete")!=revision.toLatin1()) {
        QFile f(folder+"/Runtime.fk");
        if(!f.open(QIODevice::ReadOnly))return "缺少本地资源包";
        if(QStorageInfo(base).bytesAvailable()<f.size()+128*1024*1024)return "需要更多可用空间，请清理手机后重试";
        QTemporaryDir dir(base+"/prepare-XXXXXX");
        if(!dir.isValid())return "无法准备游戏资源目录";
        QCryptographicHash sha(QCryptographicHash::Sha256);
        int percent=-1;
        while(!f.atEnd()) {
            const auto header=f.read(8);
            if(header.size()!=8)return "资源包头不完整";
            auto n=qFromBigEndian<quint32>(header.constData());
            auto len=qFromBigEndian<quint32>(header.constData()+4);
            if(n==0 || n>2048 || len>128*1024*1024)return "资源超过单文件限制";
            const auto name=f.read(n);
            const auto bytes=f.read(len);
            if(name.size()!=n || bytes.size()!=len)return "资源文件不完整";
            sha.addData(header);sha.addData(name);sha.addData(bytes);
            QString path=QString::fromUtf8(name);
            if(path.contains('\\') || path.contains(QChar::Null) || path.contains(':') ||
                path.startsWith('/') || path.split('/').contains("..") || QDir::cleanPath(path)!=path)
                return "资源路径不安全";
            QString dest=dir.filePath(path);
            if(!QDir().mkpath(QFileInfo(dest).absolutePath()))return "无法建立文件夹";
            QFile out(dest);
            if(!out.open(QIODevice::WriteOnly|QIODevice::NewOnly) || out.write(bytes)!=len || !out.flush())
                return "无法释放资源，请检查空间及文件名";
            int p=int(99*f.pos()/f.size());
            if(p!=percent) { percent=p; emit ui->status("首次准备游戏资源",p,false,false); }
        }
        if(sha.result().toHex()!=revision.toLatin1())return "资源校验失败";
        if(!writeFile(dir.filePath(".complete"),revision.toLatin1()) || !QDir().rename(dir.path(),home))
            return "无法启用游戏资源";
        dir.setAutoRemove(false);
    }
    home=QDir(home).canonicalPath();
    if(home.isEmpty() || !QDir::setCurrent(home) || !QFile::exists("packages/freekill-core/Fk/main.qml"))return "无法启动游戏界面";
    if(!BuiltinMedia::install(folder,home,profile.value("builtinMedia").toObject()))
        return "内置资源补充失败，请检查可用空间及安装包完整性";
    QDir().mkpath("recording");QDir().mkpath("assets");
    return {};
}

int main(int argc,char **argv) {
    qputenv("QT_MEDIA_BACKEND","darwin");
    QApplication app(argc,argv);
    app.setOrganizationName("FKProbe");
    app.setApplicationName("FKProbe");
    app.setApplicationVersion(FK_VERSION);
    QQuickStyle::setStyle("Material");
    Startup ui;
    QQmlApplicationEngine splash;
    splash.rootContext()->setContextProperty("DeviceStartup",&ui);
    splash.loadFromModule("Device.Entry","Launch");
    if(splash.rootObjects().isEmpty())return 1;
    auto window=qobject_cast<QQuickWindow*>(splash.rootObjects().first());
    auto path=QCoreApplication::applicationDirPath()+"/Native.json";
    profile=QJsonDocument::fromJson(readFile(path)).object();
    const auto host=profile.value("host").toString();
    const auto port=profile.value("port").toInt();
    scope=hash(host.toUtf8()+":"+QByteArray::number(port)+"|"+profile.value("pin").toString().toLatin1());
    QTranslator translator;
    QFutureWatcher<QString> watcher;
    QObject::connect(&watcher,&QFutureWatcher<QString>::finished,&ui,[&]{
        if(!watcher.result().isEmpty()){emit ui.status(watcher.result(),0,false,false);return;}
        ui.ready=true;
        bool saved=!remembered().isEmpty();
        emit ui.status(saved?"已找到本机保存的登录信息":"游戏资源就绪",100,true,saved);
    });
    QObject::connect(&ui,&Startup::start,&ui,[&]{
        emit ui.status("正在载入界面",100,false,false);
        QTimer::singleShot(50,&ui,[&]{
            if(translator.load("zh_CN.qm"))app.installTranslator(&translator);
            auto *engine=new QQmlApplicationEngine(&app);
            Backend=new QmlBackend;
            Backend->setEngine(engine);
            Pacman=new PackMan;
            auto *ctx=engine->rootContext();
            ctx->setContextProperty("FkVersion",QStringLiteral(FK_VERSION));
            ctx->setContextProperty("Backend",Backend);
            ctx->setContextProperty("ModBackend",static_cast<QObject*>(nullptr));
            ctx->setContextProperty("Pacman",Pacman);
            ctx->setContextProperty("SysLocale",QStringLiteral("zh_CN"));
            ctx->setContextProperty("_quickStartConfig",QVariantMap{});
            ctx->setContextProperty("Debugging",false);
            ctx->setContextProperty("OS",QStringLiteral("Android"));
            ctx->setContextProperty("AppPath",QUrl::fromLocalFile(home));
            registerSpineQmlTypes();
            QString dir=home+"/packages/freekill-core";
            QStringList errors;
            const auto connection=QObject::connect(engine,&QQmlEngine::warnings,&ui,[&](const QList<QQmlError> &items){
                for(const auto &item:items) {
                    QString detail=item.toString();
                    detail.replace(QRegularExpression("file:///private/var/mobile/[^\\n]*?/runtime-[a-f0-9]+/"),"private:/");
                    detail.replace(QRegularExpression("file:///var/mobile/[^\\n]*?/runtime-[a-f0-9]+/"),"app:/");
                    if(!errors.contains(detail))errors<<detail;
                }
            });
            const bool read=RuntimeEntry::start(*engine,dir);
            QObject::disconnect(connection);
            if(!read){emit ui.status("无法读取游戏入口 Fk/main.qml",0,false,false);return;}
            if(engine->rootObjects().isEmpty()) {
                while(errors.size()>10)errors.removeFirst();
                emit ui.status("界面加载失败\n"+errors.join("\n"),0,false,false);return;
            }
            if(window)window->hide();
        });
    });
    if(host.isEmpty() || port<=0 || profile.value("pin").toString().size()!=64)
        emit ui.status("未包含本地服务器配置及游戏资源",0,false,false);
    else watcher.setFuture(QtConcurrent::run([&ui]{return prepareRuntime(&ui);}));
    int code=app.exec();
    watcher.waitForFinished();
    return code;
}
#include "Mobile.moc"
