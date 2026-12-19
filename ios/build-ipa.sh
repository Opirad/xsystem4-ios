#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
IOS_PLATFORM="${IOS_PLATFORM:-OS64}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD_DIR="$ROOT_DIR/build-ios"
STAGE_DIR="$BUILD_DIR/stage"
OUT_IPA="$ROOT_DIR/Rance03_iOS.ipa"

# Prefer Homebrew keg-only bison 3.x and flex over macOS /usr/bin/bison 2.3
for p in /opt/homebrew/opt/bison/bin /opt/homebrew/opt/flex/bin /usr/local/opt/bison/bin /usr/local/opt/flex/bin; do
  [ -d "$p" ] && export PATH="$p:$PATH"
done
BISON_BIN="$(command -v bison)"
echo "==> Using bison: $BISON_BIN ($("$BISON_BIN" --version | head -n 1))"

echo "==> Configuring CMake superbuild ($IOS_PLATFORM, $BUILD_TYPE)..."
cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
  -DXSYS4_IOS_PLATFORM="$IOS_PLATFORM" \
  -DIOS_DEPLOYMENT_TARGET=14.0 \
  -DBISON_EXECUTABLE="$BISON_BIN"

echo "==> Building static dependencies and libxsystem4.a..."
cmake --build "$BUILD_DIR" --parallel

# Ensure libxsystem4.a, libsys4.a, and libcglm.a are in stage/lib
mkdir -p "$STAGE_DIR/lib"
find "$BUILD_DIR/xsystem4-prefix/src/xsystem4-build" -name "*.a" -exec cp -f {} "$STAGE_DIR/lib/" \; || true
if [ -f "$STAGE_DIR/lib/libSDL2-static.a" ] && [ ! -f "$STAGE_DIR/lib/libSDL2.a" ]; then
  cp -f "$STAGE_DIR/lib/libSDL2-static.a" "$STAGE_DIR/lib/libSDL2.a"
fi
if [ -f "$STAGE_DIR/lib/libpng.a" ] && [ ! -f "$STAGE_DIR/lib/libpng16.a" ]; then
  cp -f "$STAGE_DIR/lib/libpng.a" "$STAGE_DIR/lib/libpng16.a"
fi
if [ -f "$STAGE_DIR/lib/liblibdeflate.a" ] && [ ! -f "$STAGE_DIR/lib/libdeflate.a" ]; then
  cp -f "$STAGE_DIR/lib/liblibdeflate.a" "$STAGE_DIR/lib/libdeflate.a"
fi

echo "==> Staged libraries:"
ls -la "$STAGE_DIR/lib"

echo "==> Generating Xcode project via XcodeGen..."
(cd "$SCRIPT_DIR" && xcodegen generate)

if [ "$IOS_PLATFORM" = "SIMULATORARM64" ]; then
  SDK="iphonesimulator"
else
  SDK="iphoneos"
fi

echo "==> Building XSystem4.app ($SDK, arm64)..."
xcodebuild \
  -project "$SCRIPT_DIR/XSystem4.xcodeproj" \
  -scheme XSystem4 \
  -configuration "$BUILD_TYPE" \
  -sdk "$SDK" \
  -arch arm64 \
  -derivedDataPath "$BUILD_DIR/DerivedData" \
  CODE_SIGNING_ALLOWED=NO \
  CODE_SIGN_IDENTITY="" \
  CODE_SIGNING_REQUIRED=NO \
  build

APP_PATH="$BUILD_DIR/DerivedData/Build/Products/${BUILD_TYPE}-${SDK}/XSystem4.app"
if [ ! -d "$APP_PATH" ]; then
  echo "ERROR: Expected app bundle not found at $APP_PATH" >&2
  exit 1
fi

echo "==> Verifying app bundle Info.plist & resources..."
ls -la "$APP_PATH"
plutil -p "$APP_PATH/Info.plist"

echo "==> Packaging $OUT_IPA..."
PAYLOAD_DIR="$BUILD_DIR/ipa/Payload"
rm -rf "$BUILD_DIR/ipa" "$OUT_IPA"
mkdir -p "$PAYLOAD_DIR"
cp -R "$APP_PATH" "$PAYLOAD_DIR/XSystem4.app"
(cd "$BUILD_DIR/ipa" && zip -qry "$OUT_IPA" Payload)

echo "==> Done: $OUT_IPA"
