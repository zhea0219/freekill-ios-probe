// SPDX-License-Identifier: GPL-3.0-or-later
#include "RuntimeEntry.h"
#include "BuiltinMedia.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDebug>
#include <unistd.h>

int main(int argc, char **argv) {
    QCoreApplication app(argc,argv);
    QTemporaryDir tmp;
    if (!tmp.isValid()) return 1;
    const QString real=tmp.filePath("real"), alias=tmp.filePath("alias");
    const QString sub="/Library/Application Support/Probe/runtime-123/packages/core";
    if (!QDir().mkpath(real+sub+"/Fk/Base") ||
        ::symlink(QFile::encodeName(real).constData(),QFile::encodeName(alias).constData())!=0) return 2;
    auto put=[&](QString name,QByteArray data) {
        QFile f(real+sub+"/Fk/"+name);
        if (!f.open(QIODevice::WriteOnly) || f.write(data)!=data.size()) qFatal("Fixture write failed");
    };
    put("qmldir","module Fk\nimport Fk.Base auto\nCommand 1.0 Base/command.mjs\n");
    put("Base/command.mjs","export const number = 42;\n");
    put("Base/qmldir","module Fk.Base\nRootPage 1.0 RootPage.qml\n");
    put("Base/RootPage.qml","import QtQml\nQtObject { property int result: 0 }\n");
    put("main.qml","import QtQml\nimport Fk\nRootPage { result: Command.number }\n");
    {
        QQmlApplicationEngine engine;
        engine.addImportPath(alias+sub);
        engine.load(QUrl::fromLocalFile(alias+sub+"/Fk/main.qml"));
        qInfo()<<"Legacy alias load root count"<<engine.rootObjects().size();
    }
    for (auto path : {alias+sub, QDir(real+sub).canonicalPath()}) {
        QQmlApplicationEngine engine;
        if (!RuntimeEntry::start(engine,path) || engine.rootObjects().size()!=1
            || engine.rootObjects().first()->property("result").toInt()!=42) return 3;
    }
    qInfo()<<"PASS: module and script on both aliased and canonical paths";
    const auto card=QStringLiteral("packages/standard_cards/image/card/sample.png");
    const auto home=real+sub;
    if(!QDir().mkpath(real+"/BuiltinMedia/packages/standard_cards/image/card"))return 4;
    QFile src(real+"/BuiltinMedia/"+card);
    const QByteArray fixture("sample");
    if(!src.open(QIODevice::WriteOnly) || src.write(fixture)!=fixture.size())return 5;
    src.close();
    const QString sha=QString::fromLatin1(QCryptographicHash::hash(fixture,QCryptographicHash::Sha256).toHex());
    const QJsonObject media{{card,sha}};
    if(BuiltinMedia::install(real,home,QJsonObject{{card,"bad"}})
        || BuiltinMedia::install(real,home,QJsonObject{{"../invalid",sha}})
        || !BuiltinMedia::install(real,home,media))return 6;
    QFile target(home+"/"+card);
    if(!target.open(QIODevice::ReadOnly) || target.readAll()!=fixture)return 7;
    target.close();
    if(!target.open(QIODevice::WriteOnly) || target.write("custom")!=6)return 8;
    target.close();
    if(!BuiltinMedia::install(real,home,media) || !target.open(QIODevice::ReadOnly)
        || target.readAll()!="custom")return 9;
    QJsonObject conf{{"bgmFile","file:///old/runtime-123/audio/system/bgm.mp3"},
                     {"roomBg","file:///custom.jpg"},{"bgmVolume",0}};
    BuiltinMedia::resetStaleDefaults(conf,home);
    if(conf.contains("bgmFile") || !conf.contains("roomBg") || conf["bgmVolume"].toInt(-1)!=0)return 10;
    qInfo()<<"PASS: supplemental media, integrity, preservation and URL migration";
}
