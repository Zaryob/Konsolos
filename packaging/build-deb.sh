#!/usr/bin/env bash
# Builds konsolos_<version>_<arch>.deb from this source tree, on Debian 13 or Raspberry Pi OS.
#
#   packaging/build-deb.sh [output folder]     # default: build/deb
#
# The version is the one in CMakeLists.txt; KONSOLOS_VERSION replaces it, for test builds.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
out="$(mkdir -p "${1:-$root/build/deb}" && cd "${1:-$root/build/deb}" && pwd)"
version="${KONSOLOS_VERSION:-$(sed -n 's/^project(konsolos VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")}"
arch="$(dpkg --print-architecture)"
build="$root/build/package"
stage="$out/stage"

if [[ ! -s $root/packaging/konsolos-archive-keyring.asc ]]; then
  echo "packaging/konsolos-archive-keyring.asc is missing; make it with packaging/make-key.sh" >&2
  exit 1
fi

cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
  -DBUILD_TESTING=OFF -DKONSOLOS_APT_SOURCE=ON
cmake --build "$build"

rm -rf "$stage"
umask 022
DESTDIR="$stage" cmake --install "$build" --strip

# Enabled by the package itself, so nothing has to be done after the installation.
mkdir -p "$stage/usr/lib/systemd/system/timers.target.wants" "$stage/usr/share/doc/konsolos"
ln -s ../konsolos-update-check.timer "$stage/usr/lib/systemd/system/timers.target.wants/"
cat > "$stage/usr/share/doc/konsolos/copyright" <<TEXT
Konsolos, https://github.com/Zaryob/Konsolos

$(cat "$root/LICENSE")

Space Grotesk, the display font built into the programs:

$(cat "$root/common/fonts/SpaceGrotesk-OFL.txt")

librcheevos, built into konsolos-retro:

$(cat /usr/share/doc/librcheevos-dev/copyright)
TEXT

# --- control files
list() { grep -hE '^[a-z0-9]' "$1" | paste -sd, - | sed 's/,/, /g'; }
control="$stage/DEBIAN"
mkdir -p "$control"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir "$work/debian"
printf 'Source: konsolos\n\nPackage: konsolos\nArchitecture: any\n' > "$work/debian/control"
mapfile -t programs < <(find "$stage/usr/bin" -type f -exec sh -c 'head -c4 "$1" | grep -q ELF' _ {} \; -print)
libraries="$(cd "$work" && dpkg-shlibdeps -O "${programs[@]}" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')"
if [[ -z $libraries ]]; then echo "dpkg-shlibdeps found no libraries" >&2; exit 1; fi

cat > "$control/control" <<TEXT
Package: konsolos
Version: $version
Architecture: $arch
Section: x11
Priority: optional
Maintainer: Suleyman Poyraz <zaryob.dev@gmail.com>
Installed-Size: $(du -sk --exclude=DEBIAN "$stage" | cut -f1)
Depends: $libraries, $(list "$root/packaging/depends.txt")
Recommends: $(list "$root/packaging/recommends.txt")
Homepage: https://github.com/Zaryob/Konsolos
Description: login screen, shell and apps for the PocketTerm35
 A Wayland shell for the Waveshare PocketTerm35, a Raspberry Pi 5 handheld with a
 640x480 touch screen, a keyboard and game buttons: terminal, SSH, files, system,
 network, music, GPIO, a package store and a libretro console.
 .
 After the first installation run "sudo konsolos-setup".
TEXT
(cd "$stage" && find etc -type f | sed 's|^|/|' | sort) > "$control/conffiles"
for script in postinst prerm postrm; do install -m755 "$root/packaging/debian/$script" "$control/$script"; done
(cd "$stage" && find . -path ./DEBIAN -prune -o -type f -printf '%P\0' | sort -z | xargs -0 md5sum) > "$control/md5sums"

dpkg-deb --root-owner-group -Zxz --build "$stage" "$out/konsolos_${version}_${arch}.deb"
rm -rf "$stage"
