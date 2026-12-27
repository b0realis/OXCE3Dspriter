#!/bin/sh
set -eu
here=$(CDPATH='' cd "$(dirname "$0")" && pwd)
if [ -d "$here/../Resources/data" ]; then
    data="$here/../Resources/data"
    root="$HOME/Library/Application Support"
    user=${SPRITER_USER:-"$root/OpenXcom3D"}
    if [ -z "${SPRITER_USER:-}" ] && [ ! -d "$user/UFO" ] && [ ! -d "$user/TFTD" ] && [ -d "$root/OpenXcom" ]; then
        user="$root/OpenXcom"
    fi
    editor="$here/OXCE3Dspriter"
else
    data="$here/data"
    user=${SPRITER_USER:-"$here/user"}
    editor="$here/bin/OXCE3Dspriter"
fi
if [ "${1:-}" = -version ]; then exec "$editor" -version; fi
if [ ! -d "$user/UFO" ] && [ ! -d "$user/TFTD" ]; then
    msg="OXCE3Dspriter needs your original game data. Put UFO or TFTD inside $user and start Spriter again. See the included guide to use another profile."
    printf '%s\n' "$msg" >&2
    if [ "$(uname)" = Darwin ]; then /usr/bin/osascript -e 'on run argv' -e 'display alert "OXCE3Dspriter" message (item 1 of argv)' -e 'end run' "$msg"; fi
    exit 1
fi
exec "$editor" -data "$data/" -user "$user/" -cfg "${SPRITER_CFG:-$user}/" "$@"
