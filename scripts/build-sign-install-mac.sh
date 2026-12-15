#!/usr/bin/env bash
# Build, test, ad-hoc sign, and install YodoKnightCopyCat for Apple Silicon.
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "$script_dir/.." && pwd)"
install_only=false
bundle=""
if [[ "${1:-}" == "--help" || "${1:-}" == "-h" ]]; then
    cat <<'HELP'
Usage:
  bash scripts/build-sign-install-mac.sh [extra CMake configure arguments]
  bash scripts/build-sign-install-mac.sh --install-only "/path/to/YodoKnightCopyCat.vst3"

Installs YodoKnightCopyCat.vst3 and, when needed, Knightcat.vst3 in:
  ~/Library/Audio/Plug-Ins/VST3/

Uses an existing Apple Silicon Knightcat in the user, system or selected
install directory. If Knightcat is missing, builds it from pinned upstream
source. This also applies in --install-only mode.

Requires an Apple Silicon Mac. Source builds require Xcode Command Line
Tools and CMake 3.22+. Fetching Knightcat also requires Git and internet access.
Optional: YODO_KNIGHT_COPY_CAT_BUILD_DIR and YODO_KNIGHT_COPY_CAT_INSTALL_DIR override the directories.
Close your DAW before installing; restart it or rescan plugins afterwards.
HELP
    exit 0
fi
if [[ "${1:-}" == "--install-only" ]]; then
    [[ $# -eq 2 ]] || { echo "Usage: $0 --install-only '/path/to/YodoKnightCopyCat.vst3'" >&2; exit 2; }
    install_only=true
    bundle="$2"
fi
[[ "$(uname -s)" == "Darwin" ]] || { echo "This script requires macOS." >&2; exit 1; }
[[ "$(uname -m)" == "arm64" ]] || { echo "Run from a native Apple Silicon terminal (disable Rosetta)." >&2; exit 1; }
for tool in codesign ditto file; do
    command -v "$tool" >/dev/null || { echo "Missing required tool: $tool" >&2; exit 1; }
done
require_build_tools() {
    local tool
    for tool in cmake "$@"; do
        command -v "$tool" >/dev/null || {
            echo "Missing required tool: $tool. Install Xcode Command Line Tools and CMake 3.22+." >&2
            exit 1
        }
    done
}
if [[ "$install_only" == false ]]; then
    require_build_tools ctest
    build_dir="${YODO_KNIGHT_COPY_CAT_BUILD_DIR:-$project_dir/build-mac}"
    cmake -S "$project_dir" -B "$build_dir" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
        -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 "$@"
    cmake --build "$build_dir" --config Release --parallel 3
    ctest --test-dir "$build_dir" -C Release --output-on-failure
    bundle="$build_dir/YodoKnightCopyCat_artefacts/Release/VST3/YodoKnightCopyCat.vst3"
fi
[[ -d "$bundle/Contents" ]] || { echo "VST3 bundle not found: $bundle" >&2; exit 1; }
[[ -f "$bundle/Contents/MacOS/YodoKnightCopyCat" ]] || { echo "Not a YodoKnightCopyCat macOS VST3 bundle: $bundle" >&2; exit 1; }
install_dir="${YODO_KNIGHT_COPY_CAT_INSTALL_DIR:-$HOME/Library/Audio/Plug-Ins/VST3}"
mkdir -p "$install_dir"
staging="$(mktemp -d "$install_dir/.YodoKnightCopyCat-install.XXXXXX")"
destination="$install_dir/YodoKnightCopyCat.vst3"
cleanup() {
    if [[ "$installed" != true && "$knightcat_added" == true ]]; then
        if ! mv "$knightcat_destination" "$staging/Knightcat.vst3"; then
            echo "Knightcat remains installed at: $knightcat_destination" >&2
        fi
    fi
    if [[ -d "$staging/previous.vst3" ]]; then
        if [[ ! -e "$destination" && ! -L "$destination" ]]; then
            if ! mv "$staging/previous.vst3" "$destination"; then
                echo "Could not restore the previous installation. Backup retained at: $staging" >&2
                return
            fi
        else
            # After a successful install, the new destination replaces the backup.
            if [[ "$installed" != true ]]; then
                echo "Previous installation retained at: $staging/previous.vst3" >&2
                return
            fi
        fi
    fi
    rm -rf "$staging"
}
installed=false
knightcat_destination="$install_dir/Knightcat.vst3"
knightcat_added=false
trap cleanup EXIT

has_arm64_knightcat() {
    local binary="$1/Contents/MacOS/Knightcat"
    local description
    [[ -f "$binary" ]] || return 1
    description="$(file -b -L "$binary")" || return 1
    [[ "$description" == *Mach-O* && "$description" == *arm64* ]]
}

needs_knightcat=true
for existing in "$knightcat_destination" \
    "$HOME/Library/Audio/Plug-Ins/VST3/Knightcat.vst3" \
    "/Library/Audio/Plug-Ins/VST3/Knightcat.vst3"; do
    if has_arm64_knightcat "$existing"; then
        printf 'Using installed Knightcat: %s\n' "$existing"
        needs_knightcat=false
        break
    fi
done

if [[ "$needs_knightcat" == true ]]; then
    require_build_tools git
    if [[ -e "$knightcat_destination" || -L "$knightcat_destination" ]]; then
        echo "Move the existing incompatible Knightcat bundle out of the install directory first: $knightcat_destination" >&2
        exit 1
    fi

    knightcat_revision=9c39e59e5512301c7cb38631d22279aacea9e387
    knightcat_source="$staging/knightcat-source"
    knightcat_build="$staging/knightcat-build"
    git init --quiet "$knightcat_source"
    git -C "$knightcat_source" fetch --quiet --depth 1 https://github.com/knightsnare/knightcat.git "$knightcat_revision"
    git -C "$knightcat_source" checkout --quiet --detach FETCH_HEAD
    cmake -S "$knightcat_source" -B "$knightcat_build" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
    cmake --build "$knightcat_build" --config Release --target Knightcat_VST3 --parallel 3
    knightcat_bundle="$knightcat_build/Knightcat_artefacts/Release/VST3/Knightcat.vst3"
    has_arm64_knightcat "$knightcat_bundle" || { echo "Knightcat arm64 VST3 build not found: $knightcat_bundle" >&2; exit 1; }
    ditto "$knightcat_bundle" "$staging/Knightcat.vst3"
    mkdir -p "$staging/Knightcat.vst3/Contents/Resources"
    cp "$knightcat_source/LICENSE" "$knightcat_source/ARTWORK-LICENSE.md" "$staging/Knightcat.vst3/Contents/Resources/"
    codesign --force --deep --sign - "$staging/Knightcat.vst3"
    codesign --verify --deep --strict "$staging/Knightcat.vst3"
fi

ditto "$bundle" "$staging/YodoKnightCopyCat.vst3"
codesign --force --deep --sign - "$staging/YodoKnightCopyCat.vst3"
codesign --verify --deep --strict "$staging/YodoKnightCopyCat.vst3"

if [[ "$needs_knightcat" == true ]]; then
    mv "$staging/Knightcat.vst3" "$knightcat_destination"
    knightcat_added=true
fi
if [[ -e "$destination" ]]; then mv "$destination" "$staging/previous.vst3"; fi
mv "$staging/YodoKnightCopyCat.vst3" "$destination"
installed=true
if [[ "$knightcat_added" == true ]]; then
    printf 'Installed Knightcat: %s\n' "$knightcat_destination"
fi
printf 'Installed YodoKnightCopyCat: %s\nRestart or rescan plugins in your VST3 DAW.\n' "$destination"
