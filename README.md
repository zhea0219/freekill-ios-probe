# FreeKill iOS compatibility probe

This unofficial experiment uses Qt Quick, an embedded Lua check and ClientSocket from FreeKill v0.5.27. The public IPA has no endpoint, credentials, signing material or game content. By default it runs a loopback test. A locally configured build adds read-only room browsing after explicit sign-in. Gameplay is out of scope.

The local build expects Lobby.json and Scripts.fk in the unsigned application bundle before signing. The JSON holds host (literal IP), port, pin (SHA-256 of the server public PEM), scripts (SHA-256 of Scripts.fk), count and packages. The snapshot is a qCompress stream of alternating length-prefixed UTF-8 paths and LF-normalized script bytes in server manifest order. It is checked locally, never executed. Keep these files private. The server key is checked before password encryption. This protocol does not provide TLS for the session. Use a dedicated game password. New names may register automatically and an active session can be displaced.

Run the manual workflow on a public repository with a standard macOS runner. It verifies source hashes, builds an unsigned arm64 device app, and runs native macOS tests including a local mock server. The unsigned IPA needs signing before use. These tests do not verify real accounts or a physical phone.

For a local macOS self-test, use Python 3.12+, Qt 6.11.3, OpenSSL 3, CMake and Ninja. Run `python3 fetch.py`, then use the native build commands in the workflow. Downloaded dependencies stay under the ignored vendor directory.

Source license: [GPL-3.0-or-later](https://www.gnu.org/licenses/gpl-3.0.html). Upstream [FreeKill network sources](https://github.com/Qsgs-Fans/FreeKill/tree/90a199780781b774025c07bf9446c6a127375f71/src/network) retain their license. Third-party components: [Qt](https://www.qt.io/licensing/open-source-lgpl-obligations), [Lua](https://www.lua.org/license.html), [OpenSSL](https://www.openssl.org/source/license.html).
