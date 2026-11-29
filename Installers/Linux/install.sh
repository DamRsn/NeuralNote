#!/usr/bin/env bash
# Installs NeuralNote's Standalone app and VST3 from this folder.
set -euo pipefail

usage() {
    cat << EOF
Usage: $0 [--app] [--vst3] [--system] [--uninstall]

Installs the NeuralNote app and VST3 for the current user, in ~/.local and ~/.vst3.

  --app        only the app
  --vst3       only the VST3
  --system     for every user, in /usr/local (run with sudo)
  --uninstall  removes them again, with the same options
EOF
}

app_selected=false
vst3_selected=false
system=false
uninstall=false

for argument in "$@"; do
    case "$argument" in
        --app) app_selected=true ;;
        --vst3) vst3_selected=true ;;
        --system) system=true ;;
        --uninstall) uninstall=true ;;
        -h | --help) usage; exit 0 ;;
        *) usage >&2; exit 2 ;;
    esac
done

if ! $app_selected && ! $vst3_selected; then
    app_selected=true
    vst3_selected=true
fi

if $system; then
    if [[ $EUID -ne 0 ]]; then
        echo "--system installs into /usr/local and needs root: sudo $0 $*" >&2
        exit 1
    fi

    bin_dir=/usr/local/bin
    vst3_dir=/usr/local/lib/vst3
    share_dir=/usr/local/share
else
    if [[ $EUID -eq 0 ]]; then
        echo "Run without sudo to install for your user, or pass --system to install for every user." >&2
        exit 1
    fi

    bin_dir="$HOME/.local/bin"
    vst3_dir="$HOME/.vst3"
    share_dir="${XDG_DATA_HOME:-$HOME/.local/share}"
fi

app="$bin_dir/NeuralNote"
vst3="$vst3_dir/NeuralNote.vst3"
desktop_file="$share_dir/applications/neuralnote.desktop"
icon="$share_dir/icons/hicolor/scalable/apps/neuralnote.svg"

# Best effort: desktop environments without these tools rescan on their own.
refresh_desktop() {
    command -v update-desktop-database > /dev/null && update-desktop-database -q "$share_dir/applications" || true
    command -v gtk-update-icon-cache > /dev/null && gtk-update-icon-cache -q -t "$share_dir/icons/hicolor" || true
}

if $uninstall; then
    if $app_selected; then
        rm -f "$app" "$desktop_file" "$icon"
        refresh_desktop
        echo "Removed the NeuralNote app."
    fi

    if $vst3_selected; then
        rm -rf "$vst3"
        echo "Removed the NeuralNote VST3."
    fi

    echo "Downloaded models and settings stay in each user's ~/.config/NeuralNote; delete it to remove them too."
    exit 0
fi

source_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

files=()
binaries=()

if $app_selected; then
    files+=(NeuralNote neuralnote.svg)
    binaries+=("$source_dir/NeuralNote")
fi

if $vst3_selected; then
    files+=(NeuralNote.vst3)
    binaries+=("$source_dir/NeuralNote.vst3/Contents/x86_64-linux/NeuralNote.so")
fi

for file in "${files[@]}"; do
    if [[ ! -e "$source_dir/$file" ]]; then
        echo "$file is missing from $source_dir. Run install.sh from the extracted NeuralNote folder." >&2
        exit 1
    fi
done

package_hint() {
    if command -v apt-get > /dev/null; then
        echo "sudo apt install $1"
    elif command -v dnf > /dev/null; then
        echo "sudo dnf install $2"
    elif command -v pacman > /dev/null; then
        echo "sudo pacman -S $3"
    fi

    return 0
}

# ldd also reports a C library older than the one NeuralNote needs.
missing="$(ldd "${binaries[@]}" 2>&1 | grep "not found" | sed -E 's/^[[:space:]]+//' | sort -u || true)"

if [[ -n "$missing" ]]; then
    echo "NeuralNote cannot run on this system yet:" >&2
    echo "$missing" | sed 's/^/  /' >&2

    if grep -q GLIBC_ <<< "$missing"; then
        echo "NeuralNote needs glibc 2.35 or later (Ubuntu 22.04, Debian 12, Fedora 36 or later, for example)." >&2
    else
        hint="$(package_hint "libcurl4 libasound2 libfreetype6 libfontconfig1" \
            "libcurl alsa-lib freetype fontconfig" "curl alsa-lib freetype2 fontconfig")"
        if [[ -n "$hint" ]]; then
            echo "Install the missing libraries, e.g. with: $hint" >&2
        fi
    fi

    exit 1
fi

if $app_selected; then
    mkdir -p "$bin_dir" "$(dirname "$desktop_file")" "$(dirname "$icon")"
    install -m 0755 "$source_dir/NeuralNote" "$app"
    install -m 0644 "$source_dir/neuralnote.svg" "$icon"

    cat > "$desktop_file" << EOF
[Desktop Entry]
Type=Application
Name=NeuralNote
Comment=Audio to MIDI transcription
Exec="$app"
Icon=neuralnote
Categories=AudioVideo;Audio;Music;
Terminal=false
EOF

    refresh_desktop
    echo "Installed the NeuralNote app to $app"
fi

if $vst3_selected; then
    mkdir -p "$vst3_dir"
    rm -rf "$vst3"
    cp -R "$source_dir/NeuralNote.vst3" "$vst3"
    echo "Installed the NeuralNote VST3 to $vst3"
fi

# The GPU is optional: without the Vulkan loader, NeuralNote transcribes on the CPU.
# Captured first: piped into grep -q, ldconfig would die of SIGPIPE and fail the pipeline.
libraries="$(/sbin/ldconfig -p 2> /dev/null || ldconfig -p 2> /dev/null || true)"

# The 64-bit loader only: a 32-bit one, which Steam installs, cannot be used.
if ! grep -qF "libvulkan.so.1 (libc6,x86-64" <<< "$libraries"; then
    echo
    echo "Vulkan was not found, so NeuralNote will transcribe on the CPU, which is much slower than on a GPU."
    echo "To use your GPU, install the Vulkan loader (libvulkan.so.1) and your GPU's Vulkan driver."
fi
