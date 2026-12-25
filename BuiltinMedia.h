// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>

namespace BuiltinMedia {
// Built-in modules have scripts inside core but media in sibling directories.
// Keep the existing runtime and its user data when updating the app.
inline bool install(const QString &bundle, const QString &home, const QJsonObject &manifest) {
    static const QRegularExpression allowed(QStringLiteral(
        R"(\A(?:packages/(?:standard|standard_cards|maneuvering|test)/(?:image/(?:[a-zA-Z0-9_#-]+/)*[a-zA-Z0-9_#-]+\.(?:png|jpg)|audio/(?:card|skill|death)/(?:[a-zA-Z0-9_#-]+/)*[a-zA-Z0-9_#-]+\.mp3)|audio/system/bgm\.mp3)\z)"));
    const auto root=QDir(home).canonicalPath();
    if(root.isEmpty() || manifest.isEmpty())return false;
    for(auto it=manifest.constBegin();it!=manifest.constEnd();++it) {
        const auto key=it.key();
        if(!allowed.match(key).hasMatch())return false;
        const auto path=root+"/"+key;
        auto parent=root;
        const auto parts=key.split('/');
        for(qsizetype i=0;i+1<parts.size();++i) {
            parent+="/"+parts[i];
            if(QFileInfo(parent).isSymLink() || !QDir().mkpath(parent))return false;
        }
        const QFileInfo dest(path);
        if(dest.isSymLink())return false;
        if(dest.isFile() && dest.size()>0)continue;
        QFile f(bundle+"/BuiltinMedia/"+key);
        if(!f.open(QIODevice::ReadOnly) || f.size()<=0 || f.size()>32*1024*1024)return false;
        const auto data=f.readAll();
        if(data.size()!=f.size() || QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex()
                !=it.value().toString().toLatin1())return false;
        QSaveFile out(path);
        if(!out.open(QIODevice::WriteOnly) || out.write(data)!=data.size() || !out.commit())return false;
    }
    return true;
}

inline void resetStaleDefaults(QJsonObject &obj, const QString &home) {
    // iOS may change the container UUID. Let QML rebuild only the bundled URLs.
    auto reset=[&](const QString &key,const QString &suffix){
        const auto saved=QUrl(obj.value(key).toString()).toLocalFile();
        if(saved.contains("/runtime-") && saved.endsWith(suffix) && saved!=home+suffix)
            obj.remove(key);
    };
    reset("bgmFile","/audio/system/bgm.mp3");
    reset("roomBg","/image/gamebg");
    reset("lobbyBg","/image/background");
    reset("ladyImg","/image/lady");
}
}
