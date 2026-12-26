#!/bin/sh
# Build the ZacOS 9 JA install ISO into build/iso: Debian 13's official
# netinst image with, added to it:
#
#   /live     a small live system that starts ZacOS 9 JA and opens its own
#             installer (zacos9-installer, zacos9-install, zacos9-netinst).
#             What the ISO starts by itself.
#   /zacos9   the ZacOS 9 JA packages
#   /preseed  answers that make Debian's installer, which is still in the
#             boot menu (Esc at the logo), set up the same system
#
# Either way Debian itself comes from the network during installation, so the
# ISO stays under 2 GB (checked at the end: GitHub takes no larger file).
#
#   scripts/build-netinst-ja.sh
#
# Asks for sudo to build the live system (live-build, in
# ZACOS9_ISO_WORK, default /var/tmp/zacos9-ja-live: about 6 GB, and it must be
# a Linux file system); with SUDO_ASKPASS set, sudo asks through that.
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
sudo_() { if [ "$(id -u)" = 0 ]; then "$@"; else sudo ${SUDO_ASKPASS:+-A} "$@"; fi; }

# debootstrap is there, outside a user's own PATH.
PATH=$PATH:/usr/sbin:/sbin
for tool in xorriso wget gpgv dpkg-scanpackages lb debootstrap mksquashfs; do
	command -v "$tool" >/dev/null || { echo "build-netinst-ja.sh: needs $tool (sudo apt install xorriso wget gpgv debian-keyring live-build debootstrap squashfs-tools)" >&2; exit 2; }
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

# The live system: live-build makes its root (the chroot stage only), and
# this puts that on the image itself.
live=${ZACOS9_ISO_WORK:-/var/tmp/zacos9-ja-live}
sudo_ mkdir -p "$live"
(
	cd "$live"
	sudo_ lb clean >/dev/null 2>&1 || true
	sudo_ rm -rf config
	sudo_ lb config \
		--distribution trixie \
		--archive-areas "main contrib non-free non-free-firmware" \
		--apt-recommends false \
		--firmware-chroot false \
		--debian-installer none \
		--memtest none
	sudo_ mkdir -p config/packages.chroot config/includes.chroot/etc/zacos9-netinst \
		config/hooks/normal config/package-lists
	# The start-up screen and the live user's login, as the full live ISO's.
	sudo_ cp -r "$root/iso/config/includes.chroot/." config/includes.chroot/
	sudo_ cp "$root/iso/config/hooks/normal/9000-zacos9.hook.chroot" \
		"$root/iso-netinst/live/8500-zacos9-netinst.hook.chroot" config/hooks/normal/
	cat "$root/iso-netinst/live/packages.live" "$root/iso-netinst/live/firmware" |
		sudo_ tee config/package-lists/zacos9.list.chroot >/dev/null
	for f in mirrors packages firmware; do
		sudo_ cp "$root/iso-netinst/live/$f" config/includes.chroot/etc/zacos9-netinst/
	done
	for d in $debs; do
		case $d in zacos9*) sudo_ cp "$root/build/packages/$d" config/packages.chroot/ ;; esac
	done
	sudo_ find config/includes.chroot config/package-lists config/packages.chroot -type f -exec chmod 644 {} +
	sudo_ chmod 755 config/includes.chroot/usr/lib/live/config/2000-zacos9-greetd config/hooks/normal/*.hook.chroot
	sudo_ lb bootstrap
	sudo_ lb chroot
)

# The files to change, from the image.
# Not in /tmp, which is memory: the live system is about 1 GB.
work=$(mktemp -d "$root/build/netinst-work.XXXXXX")
trap 'rm -rf "$work"' EXIT
xorriso -osirrox on -indev "$cache/$name" \
	-extract /boot/grub/grub.cfg "$work/debian.cfg" \
	-extract /md5sum.txt "$work/md5sum.txt" >/dev/null 2>&1
chmod u+w "$work"/*

# The live system's files. /boot is on the image beside it, not in it.
mkdir "$work/live"
sudo_ cp -L "$live/chroot/vmlinuz" "$work/live/vmlinuz"
sudo_ cp -L "$live/chroot/initrd.img" "$work/live/initrd.img"
sudo_ mksquashfs "$live/chroot" "$work/live/filesystem.squashfs" -noappend -no-progress -quiet \
	-comp xz -Xbcj x86 -b 1M -wildcards -e 'boot/*' 'proc/*' 'sys/*' 'dev/*' 'run/*' 'tmp/*'
sudo_ chown -R "$(id -u):$(id -g)" "$work/live"
chmod 644 "$work"/live/*

# Boot menus. The ISO starts the live system after showing the logo for 3
# seconds, as the full live ISO does; Esc then shows the menu, with Debian's
# installer (ZacOS 9 JA's answers in it) and Debian's own menu, unchanged.
# GRUB is for UEFI, isolinux for BIOS.
di_args="locale=ja_JP.UTF-8 preseed/file=/cdrom/preseed/zacos9-ja.cfg"
live_args="$(cat iso/kernel-params) locales=ja_JP.UTF-8 keyboard-layouts=jp timezone=Asia/Tokyo"
fill() { sed -e "s|@VERSION@|$version|g" -e "s|@LIVE@|$live_args|g" -e "s|@DI@|$di_args|g" "$1"; }
{ sed 's|unicode\.pf2|font.pf2|' iso/config/bootloaders/grub-pc/config.cfg; fill iso-netinst/live/grub.cfg; } >"$work/grub.cfg"
grep -q 'font\.pf2' "$work/grub.cfg"
fill iso-netinst/live/isolinux.cfg >"$work/isolinux.cfg"
cp iso/config/bootloaders/grub-pc/theme.cfg "$work/theme.cfg"
cp iso/config/bootloaders/grub-pc/zacos9-boot.png "$work/zacos9-boot.png"
cp iso/config/bootloaders/isolinux/splash.png "$work/zacos9.png"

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
files = {"./boot/grub/grub.cfg": "grub.cfg", "./boot/grub/debian.cfg": "debian.cfg",
         "./boot/grub/theme.cfg": "theme.cfg", "./boot/grub/zacos9-boot.png": "zacos9-boot.png",
         "./isolinux/isolinux.cfg": "isolinux.cfg", "./isolinux/zacos9.png": "zacos9.png",
         "./live/vmlinuz": "live/vmlinuz", "./live/initrd.img": "live/initrd.img",
         "./live/filesystem.squashfs": "live/filesystem.squashfs",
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
	-map "$work/debian.cfg" /boot/grub/debian.cfg \
	-map "$work/theme.cfg" /boot/grub/theme.cfg \
	-map "$work/zacos9-boot.png" /boot/grub/zacos9-boot.png \
	-map "$work/isolinux.cfg" /isolinux/isolinux.cfg \
	-map "$work/zacos9.png" /isolinux/zacos9.png \
	-map "$work/live" /live \
	-map "$work/md5sum.txt" /md5sum.txt \
	-map "$work/zacos9" /zacos9 \
	-map "$work/preseed" /preseed \
	-boot_image any replay >/dev/null 2>"$work/xorriso.log" || { cat "$work/xorriso.log" >&2; exit 1; }
[ "$(stat -c %s "$out")" -le 2000000000 ] ||
	{ echo "build-netinst-ja.sh: $out is over 2 GB, the most it may be" >&2; ls -l "$out" >&2; exit 1; }
(cd build/iso && sha256sum "$(basename "$out")" > "$(basename "$out").sha256")
echo "ZacOS 9 JA $version on Debian $debian netinst:"
ls -l "$out"
