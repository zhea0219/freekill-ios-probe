# FreeKill iOS compatibility probe

This is an unofficial build experiment, not a playable game. It uses Qt Quick, an embedded Lua chunk and the original ClientSocket from FreeKill v0.5.27. A temporary TCP listener on 127.0.0.1 sends a locally generated CBOR frame to the client. No external game connection, remote scripts, accounts, game assets or signing material are involved.

Run the manual workflow on a public repository with a standard macOS runner. It verifies the downloaded source hashes, builds an unsigned arm64 device app, then runs a separate native macOS self-test. A passing host test does not prove that the app can be installed or run on a phone. The unsigned IPA requires signing before use. The project deliberately omits game login, package management and gameplay.

For a local macOS self-test, use Python 3.12+, Qt 6.11.3, OpenSSL 3, CMake and Ninja. Run `python3 fetch.py`, then use the native build commands in the workflow. Downloaded dependencies stay under the ignored vendor directory.

Source license: [GPL-3.0-or-later](https://www.gnu.org/licenses/gpl-3.0.html). Upstream [FreeKill network sources](https://github.com/Qsgs-Fans/FreeKill/tree/90a199780781b774025c07bf9446c6a127375f71/src/network) retain their license. Third-party components: [Qt](https://www.qt.io/licensing/open-source-lgpl-obligations), [Lua](https://www.lua.org/license.html), [OpenSSL](https://www.openssl.org/source/license.html).
