# SPDX-FileCopyrightText: (C) 2026 Seamline contributors
# SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception

set -eu
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
work=$(pwd -P)
mount="$work/mount"
app=/Applications/Seamline.app
stage=
mounted=false
backup=false
swapped=false
reason='Could not prepare the update.'

cleanup() {
    status=$?
    trap - EXIT
    set +e
    if "$mounted"; then
        hdiutil detach "$mount" >/dev/null 2>&1
    fi
    if [ "$status" -ne 0 ]; then
        if "$swapped" && ! mv "$app" "$stage/failed.app"; then
            reason="Could not move the failed update. The previous bundle is in $stage/previous.app."
            stage=
        elif "$backup" && ! mv "$stage/previous.app" "$app"; then
            reason="Could not restore the previous version. Its bundle is in $stage/previous.app."
            stage=
        fi
        original=${SEAMLINE_UPDATE_EXE%/Contents/MacOS/*}
        if [ -d "$original" ]; then open -n "$original"; fi
        osascript -e 'on run argv' -e 'display alert "Seamline update failed" message (item 1 of argv)' -e 'end run' "$reason"
    fi
    if [ -n "$stage" ]; then rm -rf "$stage"; fi
    cd /
    rm -rf "$work"
    exit "$status"
}
trap cleanup EXIT

reason='Seamline did not quit. Try the update again.'
i=0
while kill -0 "$SEAMLINE_UPDATE_PID" 2>/dev/null; do
    [ "$i" -lt 60 ] || exit 1
    sleep 1
    i=$((i + 1))
done

reason='The downloaded disk image failed verification.'
digest=$(shasum -a 256 < "$SEAMLINE_UPDATE_FILE")
[ "${digest%% *}" = "$SEAMLINE_UPDATE_SHA256" ]

reason='Could not open the downloaded disk image.'
mkdir "$mount"
printf 'Y\n' | hdiutil attach "$SEAMLINE_UPDATE_FILE" -nobrowse -readonly -mountpoint "$mount" >/dev/null
mounted=true

reason='Could not copy or validate the new Seamline app.'
stage=$(mktemp -d /Applications/.seamline-update.XXXXXX)
new="$stage/new.app"
ditto "$mount/Seamline.app" "$new"
[ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$new/Contents/Info.plist")" = io.github.tox9c.seamline ]
codesign --verify --deep --strict "$new"
xattr -dr com.apple.quarantine "$new"
hdiutil detach "$mount" >/dev/null
mounted=false

reason='Could not replace Seamline in /Applications. Check the folder permissions.'
if [ -e "$app" ]; then
    [ ! -L "$app" ]
    [ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$app/Contents/Info.plist")" = io.github.tox9c.seamline ]
    mv "$app" "$stage/previous.app"
    backup=true
fi
mv "$new" "$app"
swapped=true
reason='The new Seamline app could not be opened.'
open -n "$app"
