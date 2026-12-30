#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu

build_kit="${PRISM_GLASS_BUILDKIT:-/private/tmp/prism-glass-buildkit}"
launcher="$build_kit/prism/prismlauncher.app/Contents/MacOS/prismlauncher"

if [ ! -x "$launcher" ]; then
    printf 'Prism Launcher build is missing: %s\n' "$launcher" >&2
    exit 1
fi

qt_plugins="$build_kit/qt/6.8.3/macos/plugins"
if [ -d "$qt_plugins" ]; then
    export QT_PLUGIN_PATH="$qt_plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
fi

exec "$launcher" "$@"
