// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QtCore>
namespace Mobile {
QString load(const QString &json);
void save(const QString &json);
bool credentials(const QString &name,QString &password,const QString &key,bool owner);
void accepted(const QString &name,const QString &password);
bool matches(const QString &addr,quint16 port);
bool bundled(const QString &name);
bool stage(const QString &name,const QString &url,const QString &hash);
}
