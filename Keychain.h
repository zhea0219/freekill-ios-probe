// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>

namespace LoginStore {
enum Result { Ok, Missing, Unavailable };
Result read(const QByteArray &scope, QByteArray &value);
bool save(const QByteArray &scope, const QByteArray &value);
bool remove(const QByteArray &scope);
}
