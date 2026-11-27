#!/usr/bin/env bash
set -euo pipefail

version="${1:?usage: save-version.sh VERSION [RELEASE]}"
release="${2:-1}"
arch=x86_64
fcver="$(rpm -E %fedora)"
rpmfile="$HOME/rpmbuild/RPMS/$arch/leopard-dock-ng-$version-$release.fc$fcver.$arch.rpm"
srcfile="$HOME/rpmbuild/SOURCES/leopard-dock-ng-$version.tar.gz"
dest="$HOME/leopard-dock-versions/$version-$release"

if [[ ! -f "$rpmfile" || ! -f "$srcfile" ]]; then
    echo "Missing RPM or source tarball for $version-$release" >&2
    exit 1
fi
if [[ -e "$dest" ]]; then
    echo "Version snapshot already exists: $dest" >&2
    exit 1
fi

mkdir -p "$dest"
cp "$rpmfile" "$srcfile" "$dest/"
tar -xzf "$srcfile" -C "$dest"
mv "$dest/leopard-dock-$version" "$dest/source"

echo "Saved $dest"
