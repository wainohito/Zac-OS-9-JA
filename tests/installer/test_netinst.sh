#!/bin/sh
# Installing from the network (ZacOS 9 JA): zacos9-netinst --check tries the
# mirrors in order and fails when none answers, nothing is installed where no
# disk is mounted, and zacos9-install checks its keyboard argument. Stand-in
# wget; no root, network or device needed.
#
#     test_netinst.sh ZACOS9-NETINST ZACOS9-INSTALL
set -eu
netinst=$1 install=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/bin" "$work/conf" "$work/empty"
cat >"$work/conf/mirrors" <<'EOF'
# a comment
http://first.example/debian   # another

http://second.example/debian
EOF
cat >"$work/bin/wget" <<'EOF'
#!/bin/sh
for a in "$@"; do case $a in http*) url=$a ;; esac; done
echo "$url" >>"$ASKED"
case $url in "$ANSWERS"/*) exit 0 ;; esac
exit 4
EOF
chmod +x "$work/bin/wget"
export PATH="$work/bin:$PATH" ZACOS9_NETINST_DIR="$work/conf" ASKED="$work/asked"

got=$(ANSWERS=http://second.example/debian sh "$netinst" --check)
[ "$got" = http://second.example/debian ] || { echo "chose \"$got\"" >&2; exit 1; }
[ "$(head -n 1 "$work/asked")" = http://first.example/debian/dists/trixie/InRelease ] ||
	{ echo "the first mirror wasn't tried first" >&2; exit 1; }

if ANSWERS=nobody sh "$netinst" --check; then
	echo "no mirror answers, but the check passed" >&2
	exit 1
fi

if out=$(sh "$netinst" --install "$work/empty" http://second.example/debian ja_JP.UTF-8 jp); then
	echo "installed where nothing is mounted" >&2
	exit 1
fi
case $out in "error Nothing is mounted"*) ;; *) echo "wrong error: $out" >&2; exit 1 ;; esac
[ -z "$(ls -A "$work/empty")" ] || { echo "wrote where nothing is mounted" >&2; exit 1; }

if out=$(sh "$install" --keyboard 'jp"; x' /dev/null 2>&1); then
	echo "accepted a bad keyboard" >&2
	exit 1
fi
case $out in *"No such keyboard"*) ;; *) echo "wrong error for a bad keyboard: $out" >&2; exit 1 ;; esac

echo "ok: installing from the network checks first"
