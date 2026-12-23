#!/usr/bin/env bash
# Makes the key that signs the releases. Run it once, on your own computer.
#
#   packaging/make-key.sh
#
# The public half goes into packaging/konsolos-archive-keyring.asc, which is committed.
# The secret half goes to GitHub as the secret KONSOLOS_APT_KEY and into a backup file in
# your home folder. Keep that file somewhere safe: with a new key, devices that already
# run Konsolos do not accept updates until the package is installed by hand once more.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
public="$root/packaging/konsolos-archive-keyring.asc"
secret="$HOME/konsolos-apt-key-secret.asc"

for file in "$public" "$secret"; do
  if [[ -e $file ]]; then echo "$file is already there; nothing was done." >&2; exit 1; fi
done
command -v gpg >/dev/null || { echo "gpg is needed (macOS: brew install gnupg)" >&2; exit 1; }
gh auth status >/dev/null 2>&1 || { echo "Log in to GitHub first: gh auth login" >&2; exit 1; }

# A keyring of its own, so your personal keys are not touched. The path has to be short:
# gpg-agent puts a socket in it.
GNUPGHOME="$(mktemp -d /tmp/kkey.XXXXXX)"
export GNUPGHOME
trap 'gpgconf --kill all >/dev/null 2>&1 || true; rm -rf "$GNUPGHOME"' EXIT

gpg --batch --quiet --passphrase '' --quick-generate-key 'Konsolos releases' ed25519 sign never
(umask 077; gpg --batch --armor --export-secret-keys > "$secret")
gh secret set KONSOLOS_APT_KEY --repo Zaryob/Konsolos < "$secret"
gpg --batch --armor --export > "$public"

echo
echo "Public key:  $public (commit this)"
echo "Backup:      $secret (keep it safe, do not commit it)"
