#!/usr/bin/env bash
# Usage: fetch_qt_source.sh <folder>. Downloads the Qt source archive and the patches that the Conan recipe locked in
# conan/qt.lock uses, and the recipe itself, and checks them against the recipe's checksums.
set -euo pipefail

out="$1"
ref="$(grep -oE '"qt/[0-9.]+#[0-9a-f]+' conan/qt.lock | sort -u | tr -d '"')"
[[ "$ref" =~ ^qt/([0-9.]+)#([0-9a-f]+)$ ]] || { echo "not exactly one Qt in conan/qt.lock: $ref" >&2; exit 1; }
version="${BASH_REMATCH[1]}"
recipe="https://center2.conan.io/v2/conans/qt/$version/_/_/revisions/${BASH_REMATCH[2]}/files"

mkdir -p "$out/recipe/export_source"
cp conan/qt.lock "$out/"
cd "$out"
for f in conanfile.py conanmanifest.txt conan_export.tgz conan_sources.tgz; do
  curl -sSfL --retry 3 -o "recipe/$f" "$recipe/$f"
done
tar -xzf recipe/conan_export.tgz -C recipe
tar -xzf recipe/conan_sources.tgz -C recipe/export_source
rm recipe/conan_export.tgz recipe/conan_sources.tgz

# The first line is a time, the others are "<file>: <md5>"
python3 - <<'EOF'
import hashlib, pathlib, sys
for line in pathlib.Path("recipe/conanmanifest.txt").read_text().splitlines()[1:]:
    name, expected = line.rsplit(": ", 1)
    if hashlib.md5(pathlib.Path("recipe", name).read_bytes()).hexdigest() != expected:
        sys.exit(f"{name} is not the one in the recipe's manifest")
    print(f"{name}: OK")
EOF

data=recipe/conandata.yml
sha="$(sed -nE 's/^ *sha256: "?([0-9a-f]{64})"?$/\1/p' $data)"
[[ "$(wc -l <<< "$sha")" -eq 1 && -n "$sha" ]] || { echo "not exactly one sha256 in $data" >&2; exit 1; }
grep -oE 'https://[^ "]+\.tar\.xz' $data > urls.txt
archive="$(basename "$(head -1 urls.txt)")"
while read -r url; do
  echo "$url"
  curl -sSfL --retry 3 -o "$archive" "$url" || continue
  if echo "$sha  $archive" | shasum -a 256 -c -; then rm urls.txt; exit 0; fi
done < urls.txt
echo "no server has the archive with the recipe's checksum" >&2
exit 1
