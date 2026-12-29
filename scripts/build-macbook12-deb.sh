#!/bin/sh
# Build zacos9-macbook12, the drivers and settings of the 12-inch MacBooks
# (hardware/macbook12), into build/packages:
#
#   scripts/build-macbook12-deb.sh [KERNEL_RELEASE]
#
# The audio drivers are built for KERNEL_RELEASE (default: the newest one with
# headers here) and are in the package, since a live system can't build them;
# on an installed one kernel-hook makes them again for each new kernel.
# Needs linux-headers, gcc, make, curl and python3; no root. Work files in
# MB12_WORK (default build/macbook12).
set -eu
umask 022
cd "$(dirname "$(realpath "$0")")/.."
h=hardware/macbook12
k=${1:-$(for d in /lib/modules/*/build; do d=${d%/build}; echo "${d##*/}"; done | sort -V | tail -n 1)}
version=$(dpkg-parsechangelog -l debian/changelog -S Version)+mb$(cat $h/revision)
work=${MB12_WORK:-$PWD/build/macbook12}
p=$work/root
rm -rf "$p"
mkdir -p "$p/DEBIAN" build/packages
MB81_WORK=$work $h/build.sh "$k" >"$work/modules.log" 2>&1 || { tail -n 20 "$work/modules.log"; exit 1; }

lib=usr/lib/zacos9-macbook12 share=usr/share/zacos9-macbook12 acp=usr/share/alsa-card-profile/mixer
put() { install -D -m "$1" "$2" "$p/$3"; }
for m in snd-hda-intel snd-hda-codec-generic snd-hda-codec-cirrus snd-hda-codec-cirrus-a1534; do
	put 644 "$work/build-$k/$m.ko" "usr/lib/modules/$k/updates/macbook12/$m.ko"
	strip --strip-debug "$p/usr/lib/modules/$k/updates/macbook12/$m.ko"
done
put 755 $h/setup $lib/setup
put 755 $h/build.sh $lib/build.sh
for f in $h/patches/*; do put 644 "$f" "$lib/patches/${f##*/}"; done
for f in $h/audio/*; do put 644 "$f" "$lib/audio/${f##*/}"; done
put 644 $h/macbook81-audio.conf $share/mb81/macbook81-audio.conf
put 644 $h/mb81-lpss.conf $share/mb81/mb81-lpss.conf
for m in mb81 a1534; do
	python3 -I $h/pipewire/make-speaker-conf.py $m >"$work/speaker-$m.conf"
	put 644 "$work/speaker-$m.conf" $share/speaker-$m.conf
done
put 644 $h/pipewire/macbook81.conf $acp/profile-sets/macbook81.conf
put 644 $h/pipewire/macbook-a1534.conf $acp/profile-sets/macbook-a1534.conf
put 644 $h/pipewire/macbook12-speaker.conf $acp/paths/macbook12-speaker.conf
put 644 $h/pipewire/macbook12-headphones.conf $acp/paths/macbook12-headphones.conf
put 644 $h/pipewire/macbook12-a1534-mic.conf $acp/paths/macbook12-a1534-mic.conf
put 644 $h/pipewire/51-zacos9-macbook12.conf usr/share/wireplumber/wireplumber.conf.d/51-zacos9-macbook12.conf
put 644 $h/pipewire/zacos9-macbook12-speaker.service usr/lib/systemd/user/zacos9-macbook12-speaker.service
put 644 $h/89-zacos9-macbook12-audio.rules usr/lib/udev/rules.d/89-zacos9-macbook12-audio.rules
put 644 $h/89-zacos9-macbook12-nvme.rules usr/lib/udev/rules.d/89-zacos9-macbook12-nvme.rules
put 644 $h/zacos9-macbook12.service usr/lib/systemd/system/zacos9-macbook12.service
put 755 $h/mb81-spi-sleep usr/lib/systemd/system-sleep/mb81-spi-sleep
put 755 $h/initramfs-hook usr/share/initramfs-tools/hooks/zacos9-macbook12
put 755 $h/kernel-hook etc/kernel/postinst.d/zacos9-macbook12
put 755 $h/kernel-hook etc/kernel/header_postinst.d/zacos9-macbook12
put 755 $h/macbook12-check usr/bin/macbook12-check
# The live USB's window (shell/liveusb), built with the desktop's own parts.
b=${MB12_BUILD:-$PWD/build/meson-macbook12}
[ -e "$b/build.ninja" ] || meson setup "$b" --prefix=/usr --buildtype=release >"$work/meson.log" 2>&1 ||
	{ tail -n 20 "$work/meson.log"; exit 1; }
ninja -C "$b" shell/liveusb/zacos9-live-usb >"$work/liveusb.log" 2>&1 || { tail -n 20 "$work/liveusb.log"; exit 1; }
put 755 "$b/shell/liveusb/zacos9-live-usb" usr/bin/zacos9-live-usb
strip "$p/usr/bin/zacos9-live-usb"
put 644 $h/zacos9-live-usb.desktop usr/share/applications/zacos9-live-usb.desktop
put 644 $h/zacos9-macbook12-check.desktop usr/share/applications/zacos9-macbook12-check.desktop
put 644 $h/README.md usr/share/doc/zacos9-macbook12/README.md
put 644 $h/grub.cfg etc/default/grub.d/zacos9-macbook12.cfg
bt=$(sed -n 's/^PACKAGE_VERSION="\(.*\)"/\1/p' $h/bluetooth/dkms.conf)
for f in apple-bt-serdev.c Makefile dkms.conf; do put 644 $h/bluetooth/$f "usr/src/apple-bt-serdev-$bt/$f"; done
put 644 $h/bluetooth/apple-bt-serdev.conf usr/lib/modprobe.d/apple-bt-serdev.conf
(cd "$p" && find etc -type f | sed 's|^|/|') >"$p/DEBIAN/conffiles"

for s in postinst prerm postrm; do
	sed -e "s|@KERNEL@|$k|g" -e "s|@BT@|$bt|g" "$h/debian/$s" >"$p/DEBIAN/$s"
	chmod 755 "$p/DEBIAN/$s"
done
echo "activate-noawait update-initramfs" >"$p/DEBIAN/triggers"
cat >"$p/DEBIAN/control" <<CONTROL
Package: zacos9-macbook12
Version: $version
Architecture: amd64
Maintainer: $(sed -n 's/^Maintainer: //p' debian/control)
Installed-Size: $(du -sk --exclude=DEBIAN "$p" | cut -f1)
Depends: zacos9, zacos9-session, pulseaudio-utils, pipewire-bin, pipewire-audio, wireplumber, bluez, polkitd, firmware-brcm80211, alsa-utils, pciutils, usbutils, linux-headers-amd64, dkms, gcc, make, curl, python3, xz-utils, ca-certificates, initramfs-tools
Conflicts: nextspace-j-macbook12, nextspace-j-apple-bt-dkms
Section: x11
Priority: optional
Homepage: https://github.com/wainohito/Zac-OS-9-JA
Description: ZacOS 9 JA on the 12-inch MacBooks (2015 to 2017)
 Drivers and settings for the built-in speakers, headphone switching,
 Bluetooth and sleep of the MacBook8,1, MacBook9,1 and MacBook10,1. The model
 is found at every start. macbook12-check tells which parts work.
CONTROL
deb=build/packages/zacos9-macbook12_${version}_amd64.deb
dpkg-deb --root-owner-group -Zxz --build "$p" "$deb" >/dev/null
ls -l "$deb"
echo "drivers for $k"
