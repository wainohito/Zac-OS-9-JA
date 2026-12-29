#!/bin/sh
# Build the ZacOS 9 JA live USB image for the 12-inch MacBooks (A1534, 2015
# to 2017) into build/iso: the whole system, to try without touching the
# disk (macbook12-check) and to install from (zacos9-install copies it, so no
# network is needed).
#
#   scripts/build-live-macbook12.sh [STAGE...]
#
# STAGE: root (Debian and the packages), squash, iso; default: all of them.
# Needs in build/packages the zacos9 packages of this version, WhiteGate's
# and Olaireky's (as scripts/build-netinst-ja.sh), and zacos9-macbook12
# (scripts/build-macbook12-deb.sh, for the kernel Debian has now). Debian's own
# kernel is used, so security updates reach installed systems; only firmware
# and drivers of other computers are left out. Asks for sudo (SUDO_ASKPASS
# works). MB12_LIVE_WORK (default /var/tmp/zacos9-mb12-live): about 9 GB, a
# Linux file system. The image stays under 2 GB, GitHub's limit for a file.
#   XZ=no   a quicker, bigger image for tests (zstd)
set -eu
umask 022
cd "$(dirname "$(realpath "$0")")/.."
root=$PWD
stages=${*:-root squash iso}
work=${MB12_LIVE_WORK:-/var/tmp/zacos9-mb12-live}
src=$root/iso-macbook12
PATH=$PATH:/usr/sbin:/sbin
sudo_() { sudo ${SUDO_ASKPASS:+-A} "$@"; }
say() { printf '\n==== %s  %s\n' "$(date +%H:%M:%S)" "$*"; }
version=$(dpkg-parsechangelog -l debian/changelog -S Version)
newest() { ls build/packages/$1 2>/dev/null | sort -V | tail -n 1; }

do_root() {
	say "Debian and ZacOS 9 JA $version"
	debs=
	for d in "zacos9_${version}_amd64.deb" "zacos9-session_${version}_amd64.deb" \
		"zacos9-greeter_${version}_amd64.deb" "whitegate_*_amd64.deb" \
		"olaireky_*_amd64.deb" "zacos9-macbook12_${version}+mb*_amd64.deb"; do
		f=$(newest "$d")
		[ -n "$f" ] || { echo "build-live-macbook12.sh: no $d in build/packages" >&2; exit 2; }
		debs="$debs $root/$f"
	done
	sudo_ mkdir -p "$work"
	(
		cd "$work"
		sudo_ lb clean >/dev/null 2>&1 || true
		sudo_ rm -rf config
		sudo_ lb config --distribution trixie \
			--archive-areas "main contrib non-free non-free-firmware" \
			--mirror-bootstrap http://ftp.jp.debian.org/debian/ \
			--mirror-chroot http://ftp.jp.debian.org/debian/ \
			--mirror-binary http://deb.debian.org/debian/ \
			--apt-recommends true --firmware-chroot false --cache-packages false \
			--debian-installer none --memtest none
		sudo_ mkdir -p config/packages.chroot config/includes.chroot config/hooks/normal config/package-lists
		sudo_ cp -r "$root/iso/config/includes.chroot/." config/includes.chroot/
		sudo_ cp -r "$src/includes.chroot/." config/includes.chroot/
		sudo_ cp "$root/iso/config/hooks/normal/9000-zacos9.hook.chroot" config/hooks/normal/
		sudo_ cp "$src/8500-zacos9-macbook12.hook.chroot" config/hooks/normal/
		sudo_ cp "$src/packages" config/package-lists/zacos9.list.chroot
		# shellcheck disable=SC2086 # a list of files
		sudo_ cp $debs config/packages.chroot/
		sudo_ find config/includes.chroot config/package-lists config/packages.chroot -type f -exec chmod 644 {} +
		sudo_ chmod 755 config/includes.chroot/usr/lib/live/config/* config/hooks/normal/*.hook.chroot
		sudo_ lb bootstrap
		sudo_ lb chroot
	)
	# A live system can't build drivers: they must be there for its kernel.
	for k in "$work"/chroot/lib/modules/*; do
		ls "$k/updates/macbook12/snd-hda-intel.ko" "$k"/updates/dkms/apple-bt-serdev.ko* >/dev/null ||
			{ echo "no MacBook drivers for ${k##*/}: build zacos9-macbook12 for it" >&2; exit 1; }
	done
	sudo_ du -sxh "$work/chroot"
}

do_squash() {
	say squashfs
	sudo_ mkdir -p "$work/iso/live"
	if [ "${XZ:-}" = no ]; then comp="-comp zstd -Xcompression-level 6"; else comp="-comp xz -Xbcj x86"; fi
	# shellcheck disable=SC2086 # options
	sudo_ mksquashfs "$work/chroot" "$work/iso/live/filesystem.squashfs" -noappend -no-progress -quiet \
		$comp -b 1M -wildcards -e 'proc/*' 'sys/*' 'dev/*' 'run/*' 'tmp/*' 'var/cache/apt/*.bin'
	ls -l "$work/iso/live/filesystem.squashfs"
}

do_iso() {
	say ISO
	i=$work/iso t=$work/efi
	mkdir -p build/iso
	sudo_ mkdir -p "$i/boot/grub" "$t"
	sudo_ cp -L "$work/chroot/vmlinuz" "$i/live/vmlinuz"
	sudo_ cp -L "$work/chroot/initrd.img" "$i/live/initrd.img"
	sudo_ chown -R "$(id -u):$(id -g)" "$i/boot" "$t"
	sudo_ chmod 644 "$i"/live/*
	args="$(cat iso/kernel-params) locales=ja_JP.UTF-8 timezone=Asia/Tokyo nvme_core.default_ps_max_latency_us=0"
	sed -e "s|@LIVE@|$args|g" -e "s|@VERSION@|$version|g" "$src/grub.cfg" >"$i/boot/grub/grub.cfg"
	cp iso/config/bootloaders/grub-pc/zacos9-boot.png "$i/boot/grub/"
	# The menu's characters only, from the system's own Japanese font.
	r=$(python3 -I -c 'import sys
print(",".join("0x%x-0x%x" % (c, c) for c in sorted({ord(c) for c in open(sys.argv[1], encoding="utf-8").read() if ord(c) > 0x7e})))' "$src/grub.cfg")
	grub-mkfont -n Menu -s 18 -r "0x20-0x7e,$r" -o "$i/boot/grub/font.pf2" \
		"$work/chroot/usr/share/fonts/truetype/vlgothic/VL-Gothic-Regular.ttf"
	# GRUB in one file, which looks for this image and reads its grub.cfg.
	printf '%s\n' 'search --no-floppy --file --set=root /live/filesystem.squashfs' \
		'set prefix=($root)/boot/grub' 'configfile $prefix/grub.cfg' >"$t/embed.cfg"
	grub-mkstandalone -O x86_64-efi -o "$t/BOOTX64.EFI" --locales= --fonts= --themes= \
		--modules="part_gpt part_msdos iso9660 fat search search_fs_file normal configfile linux gfxterm gfxterm_background png font all_video efi_gop echo test halt reboot" \
		"boot/grub/grub.cfg=$t/embed.cfg"
	rm -f "$t/efi.img" "$t/report.img"
	mkfs.vfat -C -n ZAC-BOOT "$t/efi.img" 16384 >/dev/null
	mmd -i "$t/efi.img" ::/EFI ::/EFI/BOOT
	mcopy -i "$t/efi.img" "$t/BOOTX64.EFI" ::/EFI/BOOT/BOOTX64.EFI
	# Where macbook12-check puts its reports: the rest is read-only.
	mkfs.vfat -C -n ZAC-REPORT "$t/report.img" 16384 >/dev/null
	printf '\357\273\277MacBook 12インチの動作確認の記録が、ここに保存されます。\r\n' >"$t/README.txt"
	mcopy -i "$t/report.img" "$t/README.txt" ::/README.txt
	out=build/iso/zacos9-ja-$version-macbook12-live.iso
	rm -f "$out"
	xorriso -as mkisofs -quiet -V ZACOS9_MB12 -iso-level 3 -J -joliet-long -r -partition_offset 16 \
		-append_partition 2 0xef "$t/efi.img" -append_partition 3 0x0c "$t/report.img" -appended_part_as_gpt \
		-e --interval:appended_partition_2:all:: -no-emul-boot -o "$out" "$i"
	ls -l "$out"
	[ "$(stat -c %s "$out")" -le 2000000000 ] || { echo "over 2 GB, the most it may be" >&2; [ "${XZ:-}" = no ] || exit 1; }
	(cd build/iso && sha256sum "${out##*/}" >"${out##*/}.sha256")
}

for s in $stages; do do_"$s"; done
say done
