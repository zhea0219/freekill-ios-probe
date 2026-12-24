set -euo pipefail
prefix="$PWD/vendor/ios-libs"
mkdir -p "$prefix/include" "$prefix/lib"
git init -q vendor/git2
git -C vendor/git2 fetch --quiet --depth=1 https://github.com/libgit2/libgit2.git 0060d9cf5666f015b1067129bd874c6cc4c9c7ac
git -C vendor/git2 checkout -q --detach FETCH_HEAD
cmake -S vendor/git2 -B vendor/git-build -G Ninja -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 -DCMAKE_INSTALL_PREFIX="$prefix" -DBUILD_SHARED_LIBS=OFF \
  -DBUILD_CLI=OFF -DBUILD_TESTS=OFF -DUSE_HTTPS=SecureTransport -DUSE_SSH=OFF -DUSE_NTLMCLIENT=OFF \
  -DUSE_GSSAPI=OFF -DUSE_BUNDLED_ZLIB=ON -DUSE_ICONV=OFF -DREGEX_BACKEND=builtin -DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON
cmake --build vendor/git-build --target install -j 4 > "$RUNNER_TEMP/git-build.log" || { tail -50 "$RUNNER_TEMP/git-build.log"; exit 1; }
xcrun lipo "$prefix/lib/libgit2.a" -verify_arch arm64
cd vendor/openssl-3.5.10
./Configure ios64-xcrun no-shared no-tests no-asm -miphoneos-version-min=17.0
make -j3 build_generated
make -j3 libcrypto.a > "$RUNNER_TEMP/crypto.log" || { tail -30 "$RUNNER_TEMP/crypto.log"; exit 1; }
xcrun lipo libcrypto.a -verify_arch arm64
cp libcrypto.a "$prefix/lib"
cp -RL include/openssl "$prefix/include/"
