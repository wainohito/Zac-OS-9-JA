#!/bin/sh
# zacos9-quiet-services: the unused services off, in a running system and in
# the installer (no systemd: disabled, not stopped), through a systemctl stub.
set -eu
quiet=$1 helper=$2
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
cat > "$dir/systemctl" <<'STUB'
#!/bin/sh
cmd=$1; shift
echo "$cmd $*" >> "$STATE/log"
case $cmd in
list-unit-files) grep -qx "$1" "$STATE/units" ;;
is-enabled) if grep -qx "$1" "$STATE/enabled"; then echo enabled; else echo disabled; exit 1; fi ;;
enable) for u in "$@"; do case $u in --*) ;; *) echo "$u" >> "$STATE/enabled" ;; esac; done ;;
disable) for u in "$@"; do case $u in --*) ;; *) grep -vx "$u" "$STATE/enabled" > "$STATE/e2" || true; mv "$STATE/e2" "$STATE/enabled" ;; esac; done ;;
esac
STUB
chmod +x "$dir/systemctl"
export ZACOS9_SYSTEMCTL=$dir/systemctl STATE=$dir ZACOS9_STATE_DIR=$dir/state \
	ZACOS9_ETC=$dir/etc ZACOS9_SERVICES_HELPER=$helper
fails=0
check() { if [ "$1" = "$2" ]; then echo "ok    $3"; else echo "FAIL  $3: '$1', not '$2'"; fails=$((fails + 1)); fi; }
fresh() {
	rm -rf "$dir/state" "$dir/etc" "$dir/log"
	mkdir -p "$dir/etc"
	printf '%s\n' cups.socket cups.path cups.service cups-browsed.service ModemManager.service \
		winbind.service smbd.service nmbd.service netatalk.service atalkd.service papd.service > "$dir/units"
	cp "$dir/units" "$dir/enabled"
}

# The installer: no systemd running.
fresh
ZACOS9_SYSTEMD_RUNNING= sh "$quiet" --installing
check "$(cat "$dir/enabled")" "" "in the installer: every one of them disabled"
check "$(grep -c -- --now "$dir/log" || true)" 0 "in the installer: nothing stopped (no systemd to stop it)"
check "$([ -e "$dir/state/services-chosen" ] && echo yes)" yes "and marked as chosen"

# A package configured after ours turned CUPS on again: the end of the
# installation turns it off even so.
echo cups.service >> "$dir/enabled"
ZACOS9_SYSTEMD_RUNNING= sh "$quiet" --installing
check "$(cat "$dir/enabled")" "" "--installing: off again, though already marked"

# An upgrade, on a running system, someone having turned printing on.
fresh
mkdir -p "$dir/state" && touch "$dir/state/services-chosen"
mkdir -p "$dir/etc/zacos9" && echo afp=yes > "$dir/etc/zacos9/sharing.conf"
ZACOS9_SYSTEMD_RUNNING=yes sh "$quiet"
check "$(grep -c "disable --now --quiet winbind.service" "$dir/log")" 1 "running: winbind stopped and disabled"
check "$(grep -x cups.service "$dir/enabled")" cups.service "printing, already chosen, left on"
check "$(grep -x atalkd.service "$dir/enabled")" atalkd.service "AppleTalk left on while AFP sharing is"
check "$(grep -x smbd.service "$dir/enabled")" smbd.service "File Sharing's servers left once it's set up"

# A printer set up: printing stays on.
fresh
mkdir -p "$dir/etc/cups" && echo "<Printer Office>" > "$dir/etc/cups/printers.conf"
ZACOS9_SYSTEMD_RUNNING=yes sh "$quiet"
check "$(grep -x cups.socket "$dir/enabled")" cups.socket "a printer set up: printing stays on"
check "$(grep -x ModemManager.service "$dir/enabled" || true)" "" "the modem service off"
exit $fails
