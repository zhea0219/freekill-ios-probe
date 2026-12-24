set -euo pipefail
command -v swig || python -m pip install --only-binary=:all: swig==4.3.1 || brew install swig
swig -version
cd vendor
git init -q upstream
cd upstream
git remote add origin https://github.com/Qsgs-Fans/FreeKill.git
git -c protocol.version=2 fetch -q --filter=blob:none --depth=1 origin 90a199780781b774025c07bf9446c6a127375f71
git config remote.origin.promisor true
git config remote.origin.partialclonefilter blob:none
git sparse-checkout init --no-cone
printf '/src/\n' > .git/info/sparse-checkout
git checkout -q --detach FETCH_HEAD
echo "Native sources ready"
cd ../..
python prepare.py
swig -c++ -lua -o vendor/upstream/src/swig/freekill-wrap.cxx vendor/upstream/src/swig/freekill.i
"$QT_BASE/ios/bin/qt-cmake" -S . -B build-ios -G Xcode \
  -DQT_HOST_PATH="$QT_BASE/macos" -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO \
  -DCMAKE_XCODE_ATTRIBUTE_COMPILER_INDEX_STORE_ENABLE=NO -DCMAKE_XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL=s
cmake --build build-ios --target FKProbe --config Release --parallel 4 -- -quiet CODE_SIGNING_ALLOWED=NO > "$RUNNER_TEMP/build.log" 2>&1 || {
  tail -35 "$RUNNER_TEMP/build.log" | cut -c1-400
  grep 'referenced from:' "$RUNNER_TEMP/build.log" | cut -c1-190 | head -100 || true
  grep -E -C 3 'error:|Undefined symbols|duplicate symbol|symbol\(s\) not found|ld: |failed' "$RUNNER_TEMP/build.log" | cut -c1-400 | tail -140
  exit 1
}
app="$(find build-ios -type d -name FKProbe.app -print -quit)"
test -f "$app/FKProbe"
xcrun lipo "$app/FKProbe" -verify_arch arm64
xcrun vtool -show-build "$app/FKProbe" | grep -E 'platform +IOS$'
mkdir -p out/Payload
ditto "$app" out/Payload/FKProbe.app
cd out
ditto -c -k --keepParent Payload FKProbe-unsigned.ipa
unzip -tq FKProbe-unsigned.ipa
shasum -a 256 FKProbe-unsigned.ipa > SHA256SUMS
cat SHA256SUMS
