#!/usr/bin/env bash
# Makes a folder with one or more .deb files into a signed apt repository without
# subfolders, so that the assets of a GitHub release can serve it.
#
#   packaging/make-repo.sh <folder> [signing key id]
#
# The secret key has to be in the gpg keyring. Without an id the only key there is used.
set -euo pipefail

cd "$1"
key="${2:-}"
rm -f Packages Packages.xz Release InRelease

# GitHub serves the files under exactly these names, without "./" in front.
apt-ftparchive packages . | sed 's|^Filename: \./|Filename: |' > Packages
xz -k Packages
apt-ftparchive -o APT::FTPArchive::Release::Origin=Konsolos \
  -o APT::FTPArchive::Release::Label=Konsolos \
  -o APT::FTPArchive::Release::Suite=stable release . > ../Release.konsolos
mv ../Release.konsolos Release
gpg --batch --yes ${key:+--local-user "$key"} --clearsign --output InRelease Release
rm Release
