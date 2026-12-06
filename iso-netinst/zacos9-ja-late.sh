#!/bin/sh
# ZacOS 9 JA: run by Debian's installer at the end (preseed/late_command).
# ZacOS 9 JA itself was installed by "Select and install software", from
# the repository zacos9-ja-base.sh copied from this medium; that repository
# goes now, so updates come from Software Update. If ZacOS 9 JA isn't there
# (the hook didn't run), it is installed here instead. Then the Broadcom
# Wi-Fi driver, when the computer has a Broadcom chip only that driver
# supports (MacBooks and iMacs with Intel processors, some PCs).
#
# Packages go through debconf-apt-progress, as Debian's own package step
# does, so the installer shows a progress bar and what apt is doing. stdout
# is left alone: in-target and debconf talk to the installer through it.
# Our notes go to the log below; apt's output to /var/log/installer/syslog.
log=/target/var/log/zacos9-ja-install.log
note() { echo "ZacOS 9 JA: $* ($(date))" >>"$log"; }

# apt-get install with the installer's progress bar; plain apt-get if
# debconf-apt-progress can't reach the installer.
install_in_target() {
	in-target sh -c "debconf-apt-progress --logstderr -- apt-get -y -q install $*" ||
		in-target sh -c "DEBIAN_FRONTEND=noninteractive apt-get -y -q install $*"
}

note "finishing"
# chroot, not in-target: in-target sends a program's output to the
# installer's log, so the check never saw "ok installed".
if ! chroot /target dpkg-query -W -f='${Status}' zacos9 2>/dev/null | grep -q "ok installed"; then
	note "ZacOS 9 JA was not installed by the software step; installing it now"
	mkdir -p /target/var/tmp/zacos9-ja
	cp /cdrom/zacos9/*.deb /target/var/tmp/zacos9-ja/
	debs=$(cd /target && ls var/tmp/zacos9-ja/*.deb | sed 's|^|/|' | tr '\n' ' ')
	if ! install_in_target "$debs"; then
		note "the ZacOS 9 JA packages could not be installed"
		exit 1
	fi
	rm -rf /target/var/tmp/zacos9-ja
fi
# The services nobody has chosen yet off (printing, the modem, File
# Sharing's servers): once everything is configured, as some packages
# are configured after ours and turn theirs on.
in-target /usr/libexec/zacos9/zacos9-quiet-services --installing ||
	note "the unused services could not be turned off"
rm -f /target/etc/apt/sources.list.d/zacos9-ja-install.list
# The first login asks whether to use tamper detection (Inspectan, and
# ClamAV for it), once: zacos9-tamper-offer.desktop looks for this file.
mkdir -p /target/var/lib/zacos9 && touch /target/var/lib/zacos9/offer-tamper ||
	note "the tamper detection question could not be set up"
rm -rf /target/var/lib/zacos9-ja
in-target apt-get -q update >/dev/null 2>&1 || true

# The PCI IDs broadcom-sta's wl driver supports (Debian's wl list): BCM4311,
# 4312, 4313, 4321, 4322, 43224, 43225, 43227, 43228, 4331, 4360, 4352.
# Newer Macs' Broadcom chips use brcmfmac (in the kernel) and are left alone.
wl=
for dev in /sys/bus/pci/devices/*; do
	[ "$(cat "$dev/vendor" 2>/dev/null)" = 0x14e4 ] || continue
	case "$(cat "$dev/device" 2>/dev/null)" in
	0x4311|0x4312|0x4313|0x4315|0x4328|0x4329|0x432a|0x432b|0x432c|0x432d|0x4331|0x4353|0x4357|0x4358|0x4359|0x4365|0x43a0|0x43b1)
		wl=yes ;;
	esac
done
if [ -n "$wl" ]; then
	note "Broadcom Wi-Fi found; installing broadcom-sta-dkms"
	install_in_target "linux-headers-amd64 broadcom-sta-dkms" ||
		note "broadcom-sta-dkms could not be installed"
fi
note "done"
