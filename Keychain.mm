// SPDX-License-Identifier: GPL-3.0-or-later
#import <Foundation/Foundation.h>
#import <Security/Security.h>
#include "Keychain.h"

namespace LoginStore {
// One entry per pinned endpoint. Neither the name nor password is searchable metadata.
static NSDictionary *identity(const QByteArray &scope) {
    return @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: @"org.example.fkprobe.game-login.v1",
        (__bridge id)kSecAttrAccount: [NSString stringWithUTF8String:scope.constData()],
        (__bridge id)kSecAttrSynchronizable: @NO
    };
}

Result read(const QByteArray &scope, QByteArray &value) {
    @autoreleasepool {
        NSMutableDictionary *query = [identity(scope) mutableCopy];
        query[(__bridge id)kSecReturnData] = @YES;
        query[(__bridge id)kSecMatchLimit] = (__bridge id)kSecMatchLimitOne;
        CFTypeRef raw = nullptr;
        OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &raw);
        NSData *data = CFBridgingRelease(raw);
        if (status == errSecItemNotFound) return Missing;
        if (status != errSecSuccess || data.length < 3 || data.length > 193) return Unavailable;
        value = QByteArray(static_cast<const char *>(data.bytes), qsizetype(data.length));
        return Ok;
    }
}

bool save(const QByteArray &scope, const QByteArray &value) {
    @autoreleasepool {
        NSDictionary *key = identity(scope);
        NSDictionary *changes = @{
            (__bridge id)kSecAttrAccessible: (__bridge id)kSecAttrAccessibleWhenUnlockedThisDeviceOnly,
            (__bridge id)kSecValueData: [NSData dataWithBytes:value.constData() length:value.size()]
        };
        OSStatus status = SecItemUpdate((__bridge CFDictionaryRef)key, (__bridge CFDictionaryRef)changes);
        if (status != errSecItemNotFound) return status == errSecSuccess;
        NSMutableDictionary *item = [key mutableCopy];
        [item addEntriesFromDictionary:changes];
        return SecItemAdd((__bridge CFDictionaryRef)item, nullptr) == errSecSuccess;
    }
}

bool remove(const QByteArray &scope) {
    @autoreleasepool {
        OSStatus status = SecItemDelete((__bridge CFDictionaryRef)identity(scope));
        return status == errSecSuccess || status == errSecItemNotFound;
    }
}
}
