#!/usr/bin/env bash
set -euo pipefail

# Package the deployed Qt tree under usr/ in a separate AppDir.
payload=${1:?Pass the deployed Daymark directory}
[[ ${VERSION:-} =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "Invalid VERSION" >&2; exit 1; }
case "$(uname -m):${ARCH:-}" in
    x86_64:x64)
        cpu=x86_64
        digest=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d ;;
    aarch64:arm64)
        cpu=aarch64
        digest=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444 ;;
    *) echo "Expected a native Linux x64 or arm64 build" >&2; exit 1 ;;
esac

mkdir -p build-ci dist
stage=$(mktemp -d "$PWD/build-ci/appimage.XXXXXXXX")
runtime="$stage/runtime"
if [[ -n ${APPIMAGE_RUNTIME:-} ]]; then
    cp "$APPIMAGE_RUNTIME" "$runtime"
else
    curl --fail --location --retry 3 --output "$runtime" \
        "https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-$cpu"
fi
printf '%s  %s\n' "$digest" "$runtime" | sha256sum --check -

appdir="$stage/Daymark.AppDir"
mkdir "$appdir"
cp -a "$payload" "$appdir/usr"
install -m 755 packaging/appimage/AppRun "$appdir/AppRun"
install -m 644 packaging/appimage/daymark.desktop "$appdir/daymark.desktop"
install -m 644 assets/mark.svg "$appdir/daymark.svg"
ln -s daymark.svg "$appdir/.DirIcon"
if command -v desktop-file-validate >/dev/null; then
    desktop-file-validate "$appdir/daymark.desktop"
fi

# Type 2 AppImages place the SquashFS filesystem immediately after the ELF runtime.
name="Daymark-$VERSION-Linux-$ARCH.AppImage"
image="$stage/$name"
mksquashfs "$appdir" "$stage/payload.squashfs" -noappend -all-root -no-progress -comp gzip
cat "$runtime" "$stage/payload.squashfs" > "$image"
chmod 755 "$image"

# Run the actual image on CI hosts without a FUSE mount or a desktop session.
unset QT_PLUGIN_PATH QML_IMPORT_PATH QML2_IMPORT_PATH LD_LIBRARY_PATH
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software XDG_DATA_HOME="$stage/data"
"$image" --appimage-extract-and-run --check-install
printf '%s\n' '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25","capabilities":{},"clientInfo":{"name":"appimage-check","version":"1"}}}' |
    "$image" --appimage-extract-and-run --mcp |
    python3 -c 'import json,sys; sys.exit(json.load(sys.stdin)["result"]["serverInfo"]["version"] != sys.argv[1])' "$VERSION"
mv "$image" "dist/$name"
