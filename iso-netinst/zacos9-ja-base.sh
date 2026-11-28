#!/bin/sh
# ZacOS 9 JA: a base-installer hook, put in place by the preseed's
# early_command. Once Debian's base system is on the disk, it copies the
# ZacOS 9 JA packages from this medium into it as a small apt repository, so
# "Select and install software" installs them (pkgsel/include) with the rest,
# with the installer's own progress bar. zacos9-ja-late.sh removes the
# repository again at the end.
[ -d /cdrom/zacos9 ] && [ -d /target/etc/apt ] || exit 0
mkdir -p /target/var/lib/zacos9-ja
cp /cdrom/zacos9/* /target/var/lib/zacos9-ja/
mkdir -p /target/etc/apt/sources.list.d
echo "deb [trusted=yes] file:/var/lib/zacos9-ja ./" >/target/etc/apt/sources.list.d/zacos9-ja-install.list
exit 0
