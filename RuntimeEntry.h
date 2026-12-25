// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDir>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QUrl>

namespace RuntimeEntry {
inline bool start(QQmlApplicationEngine &engine, const QString &corePath) {
    const QString core = QDir(corePath).canonicalPath();
    if (core.isEmpty()) return false;
    QFile file(core + "/Fk/main.qml");
    if (!file.open(QIODevice::ReadOnly)) return false;
    QByteArray source = file.readAll();
    if (file.error() != QFileDevice::NoError || source.isEmpty()) return false;

    // main.qml explicitly imports Fk. Give it a virtual URL one level up
    // so Qt cannot also import Fk/qmldir implicitly through a sandbox alias.
    // Keep its one relative debugger link valid. Never edit the shipped script.
    source.replace("Qt.resolvedUrl(\"Tools/", "Qt.resolvedUrl(\"Fk/Tools/");
    engine.addImportPath(core);
    engine.loadData(source, QUrl::fromLocalFile(core + "/MobileEntry.qml"));
    return true;
}
}
