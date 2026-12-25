// SPDX-License-Identifier: GPL-3.0-or-later
#include "RuntimeEntry.h"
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
}
