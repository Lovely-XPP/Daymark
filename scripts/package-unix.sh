#!/usr/bin/env bash
set -euo pipefail

: "${QT_ROOT_DIR:?Set QT_ROOT_DIR to the native Qt kit}"
: "${ARCH:?Expected x64 or arm64}"
: "${VERSION:?Expected the Daymark project version}"
case "$(uname -m):$ARCH" in
    x86_64:x64) cpu=x86_64 ;;
    aarch64:arm64|arm64:arm64) cpu=arm64 ;;
    *) echo "Runner architecture does not match $ARCH" >&2; exit 1 ;;
esac

export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
build=build-ci
args=(-G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$QT_ROOT_DIR")
if [[ $(uname -s) == Darwin ]]; then
    args+=("-DCMAKE_OSX_ARCHITECTURES=$cpu")
fi
cmake -S . -B "$build" "${args[@]}" -DBUILD_TESTING=ON -DDAYMARK_UI_TESTS=ON
cmake --build "$build" --parallel 3
ctest --test-dir "$build" --output-on-failure --no-tests=error --timeout 120

# Remove the login probe, UI driver and test-only MCP directory override.
cmake -S . -B "$build" -DBUILD_TESTING=OFF -DDAYMARK_UI_TESTS=OFF
cmake --build "$build" --target Daymark --parallel 3
stage=$(mktemp -d "$PWD/$build/package.XXXXXXXX")
bundle="Daymark-$VERSION"
root="$stage/$bundle"
docs="$root"
if [[ $(uname -s) == Darwin ]]; then
    docs="$root/Documentation"
fi
mkdir -p "$docs" dist
cp QUICKSTART.md docs/{API.md,API.en.md,MCP.md,openapi.json} packaging/ifw/CHANGELOG "$docs/"
if [[ $(uname -s) == Darwin ]]; then
    app="$root/Daymark.app"
    bin="$app/Contents/MacOS"
    ditto "$build/Daymark.app" "$app"
    macdeployqt "$app" "-qmldir=$PWD/qml" "-executable=$bin/DaymarkMcp" -no-codesign
    # macdeployqt normally selects only the Cocoa platform plugin.
    cp "$QT_ROOT_DIR/plugins/platforms/libqoffscreen.dylib" "$app/Contents/PlugIns/platforms/"
    mkdir -p "$app/Contents/Resources/translations"
    cp "$QT_ROOT_DIR/translations/qtbase_zh_CN.qm" "$app/Contents/Resources/translations/"
    for exe in "$bin/Daymark" "$bin/DaymarkMcp"; do
        [[ $(lipo -archs "$exe") == "$cpu" ]]
        if otool -L "$exe" | grep -F "$QT_ROOT_DIR"; then exit 1; fi
    done
    codesign --force --deep --sign - "$app"
    ln -s /Applications "$root/Applications"
    image="$stage/$bundle-macOS-$ARCH.dmg"
    hdiutil create -volname "Daymark $VERSION" -srcfolder "$root" -fs HFS+ -format UDZO "$image"
    hdiutil verify "$image"
    mountpoint="$stage/mounted"
    mkdir "$mountpoint"
    hdiutil attach -readonly -nobrowse -mountpoint "$mountpoint" "$image"
    trap 'hdiutil detach "$mountpoint"' EXIT
    [[ $(readlink "$mountpoint/Applications") == /Applications ]]
    codesign --verify --deep --strict "$mountpoint/Daymark.app"
    bin="$mountpoint/Daymark.app/Contents/MacOS"
else
    cmake --install "$build" --prefix "$root"
    bin="$root/bin"
    for exe in "$bin/Daymark" "$bin/DaymarkMcp"; do
        case "$ARCH" in
            x64) file "$exe" | grep -F 'x86-64' ;;
            arm64) file "$exe" | grep -F 'aarch64' ;;
        esac
    done
    test -f "$root/plugins/platforms/libqxcb.so"
    # Qt's Linux deployment selects xcb and merges translations into qt_zh_CN.qm.
    # Daymark loads qtbase_zh_CN by name and its startup check uses offscreen.
    cp "$QT_ROOT_DIR/plugins/platforms/libqoffscreen.so" "$root/plugins/platforms/"
    cp "$QT_ROOT_DIR/translations/qtbase_zh_CN.qm" "$root/translations/"
fi

# Check the packaged Qt runtime and plugin lookup without the build environment.
unset QT_PLUGIN_PATH QML_IMPORT_PATH QML2_IMPORT_PATH LD_LIBRARY_PATH DYLD_LIBRARY_PATH DYLD_FRAMEWORK_PATH
"$bin/Daymark" --check-install
printf '%s\n' '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25","capabilities":{},"clientInfo":{"name":"package-check","version":"1"}}}' |
    "$bin/DaymarkMcp" |
    python3 -c 'import json,sys; sys.exit(json.load(sys.stdin)["result"]["serverInfo"]["version"] != sys.argv[1])' "$VERSION"

if [[ $(uname -s) == Darwin ]]; then
    hdiutil detach "$mountpoint"
    trap - EXIT
    mv "$image" "dist/$bundle-macOS-$ARCH.dmg"
else
    bash scripts/package-appimage.sh "$root"
fi
