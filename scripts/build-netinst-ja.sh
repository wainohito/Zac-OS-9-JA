#!/bin/sh
# Build the ZacOS 9 JA install ISO into build/iso: Debian 13's official
# netinst image with the ZacOS 9 JA packages and the answers that make the
# installer set up a Japanese ZacOS 9 JA system (iso-netinst/). Debian
# itself comes from the network during installation, so the ISO stays
# under 1 GB; there is no live session to try first.
#
#   scripts/build-netinst-ja.sh
#
# Needs xorriso, wget and gpgv (Debian's keyring), and the ZacOS 9 JA
# packages of this version in build/packages (scripts/build-debs.sh), with
# the WhiteGate firewall's package beside them (whitegate_*_amd64.deb, from
# its own repository, wainohito/whitegate; the newest one is used), and
# Olaireky's, the traffic viewer (olaireky_*_amd64.deb, from
# wainohito/olaireky; the newest one too). The
# Debian image is downloaded once into build/netinst and checked against
# Debian's signed SHA256SUMS. ZACOS9_NETINST_URL picks another Debian release
# folder (default: the current one).
set -eu
self=$(realpath "$0")
cd "$(dirname "$self")/.."
root=$(pwd)

for tool in xorriso wget gpgv dpkg-scanpackages; do
	command -v "$tool" >/dev/null || { echo "build-netinst-ja.sh: needs $tool (sudo apt install xorriso wget gpgv debian-keyring)" >&2; exit 2; }
done
keyring=/usr/share/keyrings/debian-role-keys.gpg
[ -f "$keyring" ] || { echo "build-netinst-ja.sh: needs Debian's keyring (sudo apt install debian-keyring)" >&2; exit 2; }

version=$(dpkg-parsechangelog -l debian/changelog -S Version)
debs="zacos9_${version}_amd64.deb zacos9-session_${version}_amd64.deb zacos9-greeter_${version}_amd64.deb"
for d in $debs; do
	[ -f "build/packages/$d" ] || { echo "build-netinst-ja.sh: build/packages/$d is missing; run scripts/build-debs.sh" >&2; exit 2; }
done
whitegate=$(cd build/packages && ls whitegate_*_amd64.deb 2>/dev/null | sort -V | tail -n 1)
[ -n "$whitegate" ] || { echo "build-netinst-ja.sh: build/packages/whitegate_*_amd64.deb is missing (WhiteGate is built in its own repository)" >&2; exit 2; }
olaireky=$(cd build/packages && ls olaireky_*_amd64.deb 2>/dev/null | sort -V | tail -n 1)
[ -n "$olaireky" ] || { echo "build-netinst-ja.sh: build/packages/olaireky_*_amd64.deb is missing (Olaireky is built in its own repository)" >&2; exit 2; }
debs="$debs $whitegate $olaireky"

# Debian's netinst image, checked.
url=${ZACOS9_NETINST_URL:-https://cdimage.debian.org/debian-cd/current/amd64/iso-cd}
cache=build/netinst
mkdir -p "$cache"
wget -q -O "$cache/SHA256SUMS" "$url/SHA256SUMS"
wget -q -O "$cache/SHA256SUMS.sign" "$url/SHA256SUMS.sign"
gpgv --keyring "$keyring" "$cache/SHA256SUMS.sign" "$cache/SHA256SUMS"
name=$(grep -o 'debian-[0-9.]*-amd64-netinst\.iso' "$cache/SHA256SUMS" | head -1)
[ -n "$name" ] || { echo "build-netinst-ja.sh: no netinst image in $url" >&2; exit 2; }
if ! (cd "$cache" && grep " $name\$" SHA256SUMS | sha256sum -c --status); then
	rm -f "$cache"/debian-*-amd64-netinst.iso
	wget -q -O "$cache/$name" "$url/$name"
	(cd "$cache" && grep " $name\$" SHA256SUMS | sha256sum -c)
fi
debian=$(echo "$name" | sed 's/^debian-\([0-9.]*\)-.*/\1/')

# The files to change, from the image.
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
xorriso -osirrox on -indev "$cache/$name" \
	-extract /boot/grub/grub.cfg "$work/grub.cfg" \
	-extract /isolinux/menu.cfg "$work/menu.cfg" \
	-extract /isolinux/gtk.cfg "$work/gtk.cfg" \
	-extract /md5sum.txt "$work/md5sum.txt" >/dev/null 2>&1
chmod u+w "$work"/*

# Boot menus: ZacOS 9 JA first, and the default; Debian's own entries stay
# below it. GRUB (UEFI) and isolinux (BIOS) each get a graphical and a text
# entry.
args="locale=ja_JP.UTF-8 preseed/file=/cdrom/preseed/zacos9-ja.cfg"
python3 -I - "$work" "$args" "$version" <<'PY'
import sys
work, args, version = sys.argv[1:4]
title = "Install ZacOS 9 JA %s" % version
g = open(work + "/grub.cfg", encoding="utf-8").read()
entries = (
    "menuentry --hotkey=z '%s' {\n"
    "    set background_color=black\n"
    "    linux    /install.amd/vmlinuz vga=788 %s --- quiet\n"
    "    initrd   /install.amd/gtk/initrd.gz\n"
    "}\n"
    "menuentry '%s (text mode)' {\n"
    "    set background_color=black\n"
    "    linux    /install.amd/vmlinuz vga=788 %s --- quiet\n"
    "    initrd   /install.amd/initrd.gz\n"
    "}\n") % (title, args, title, args)
anchor = "menuentry --hotkey=g 'Graphical install'"
assert g.count(anchor) == 1, "Debian's grub.cfg changed"
open(work + "/grub.cfg", "w", encoding="utf-8").write(g.replace(anchor, entries + anchor))
open(work + "/zacos9.cfg", "w", encoding="utf-8").write(
    "default zacos9gui\n"
    "label zacos9gui\n\tmenu label ^Z %s\n\tmenu default\n\tkernel /install.amd/vmlinuz\n"
    "\tappend vga=788 initrd=/install.amd/gtk/initrd.gz %s --- quiet\n"
    "label zacos9txt\n\tmenu label %s (text mode)\n\tkernel /install.amd/vmlinuz\n"
    "\tappend vga=788 initrd=/install.amd/initrd.gz %s --- quiet\n" % (title, args, title, args))
k = open(work + "/gtk.cfg", encoding="utf-8").read()
assert "menu default" in k and "default installgui" in k, "Debian's gtk.cfg changed"
k = k.replace("default installgui\n", "").replace("\tmenu default\n", "")
open(work + "/gtk.cfg", "w", encoding="utf-8").write(k)
m = open(work + "/menu.cfg", encoding="utf-8").read()
assert m.count("include gtk.cfg") == 1, "Debian's menu.cfg changed"
open(work + "/menu.cfg", "w", encoding="utf-8").write(m.replace("include gtk.cfg", "include zacos9.cfg\ninclude gtk.cfg"))
PY

# What the installer reads, and the packages.
mkdir -p "$work/zacos9" "$work/preseed"
for d in $debs; do cp "build/packages/$d" "$work/zacos9/"; done
# A flat apt repository of them: the installer's software step installs from
# it (iso-netinst/zacos9-ja-base.sh).
(cd "$work/zacos9" && dpkg-scanpackages --multiversion . /dev/null 2>/dev/null >Packages &&
	gzip -9 -k Packages)
cp iso-netinst/zacos9-ja.preseed "$work/preseed/zacos9-ja.cfg"
cp iso-netinst/zacos9-ja-base.sh "$work/preseed/zacos9-ja-base.sh"
cp iso-netinst/zacos9-ja-late.sh "$work/preseed/zacos9-ja-late.sh"

# md5sum.txt (the installer's "check the medium") covers the new files too.
python3 -I - "$work" $debs <<'PY'
import sys, hashlib, os
work, debs = sys.argv[1], sys.argv[2:]
files = {"./boot/grub/grub.cfg": "grub.cfg", "./isolinux/menu.cfg": "menu.cfg",
         "./isolinux/gtk.cfg": "gtk.cfg", "./isolinux/zacos9.cfg": "zacos9.cfg",
         "./preseed/zacos9-ja.cfg": "preseed/zacos9-ja.cfg",
         "./preseed/zacos9-ja-late.sh": "preseed/zacos9-ja-late.sh",
         "./preseed/zacos9-ja-base.sh": "preseed/zacos9-ja-base.sh",
         "./zacos9/Packages": "zacos9/Packages", "./zacos9/Packages.gz": "zacos9/Packages.gz"}
files.update({"./zacos9/" + d: "zacos9/" + d for d in debs})
lines = [l for l in open(work + "/md5sum.txt", encoding="utf-8").read().splitlines()
         if l.split("  ", 1)[-1] not in files]
for iso_path, local in sorted(files.items()):
    lines.append("%s  %s" % (hashlib.md5(open(os.path.join(work, local), "rb").read()).hexdigest(), iso_path))
open(work + "/md5sum.txt", "w", encoding="utf-8").write("\n".join(lines) + "\n")
PY

mkdir -p build/iso
out="build/iso/zacos9-ja-$version-netinst-amd64.iso"
rm -f "$out"
xorriso -indev "$cache/$name" -outdev "$out" \
	-volid "ZacOS 9 JA $(echo "$version" | tr -d +)" \
	-map "$work/grub.cfg" /boot/grub/grub.cfg \
	-map "$work/menu.cfg" /isolinux/menu.cfg \
	-map "$work/gtk.cfg" /isolinux/gtk.cfg \
	-map "$work/zacos9.cfg" /isolinux/zacos9.cfg \
	-map "$work/md5sum.txt" /md5sum.txt \
	-map "$work/zacos9" /zacos9 \
	-map "$work/preseed" /preseed \
	-boot_image any replay >/dev/null 2>"$work/xorriso.log" || { cat "$work/xorriso.log" >&2; exit 1; }
(cd build/iso && sha256sum "$(basename "$out")" > "$(basename "$out").sha256")
echo "ZacOS 9 JA $version on Debian $debian netinst:"
ls -l "$out"
