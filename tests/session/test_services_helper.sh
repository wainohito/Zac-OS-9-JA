#!/bin/sh
# zacos9-services-helper: printing and the modem service on and off through
# systemctl (a stub here), and their state.
set -eu
helper=$1
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
cat > "$dir/systemctl" <<'EOF'
#!/bin/sh
# A stub: unit files in $STATE/units, enabled ones in $STATE/enabled.
cmd=$1; shift
case $cmd in
list-unit-files) grep -qx "$1" "$STATE/units" ;;
is-enabled) if grep -qx "$1" "$STATE/enabled"; then echo enabled; else echo disabled; exit 1; fi ;;
enable) [ "$1" = --now ] && shift; for u in "$@"; do echo "$u" >> "$STATE/enabled"; echo "start $u" >> "$STATE/log"; done ;;
disable) [ "$1" = --now ] && shift; for u in "$@"; do grep -vx "$u" "$STATE/enabled" > "$STATE/e2" || true; mv "$STATE/e2" "$STATE/enabled"; echo "stop $u" >> "$STATE/log"; done ;;
esac
EOF
chmod +x "$dir/systemctl"
export ZACOS9_SYSTEMCTL=$dir/systemctl STATE=$dir ZACOS9_STATE_DIR=$dir/state
printf 'cups.socket\ncups.path\ncups.service\ncups-browsed.service\nModemManager.service\n' > "$dir/units"
: > "$dir/enabled"
fails=0
check() { if [ "$1" = "$2" ]; then echo "ok    $3"; else echo "FAIL  $3: '$1', not '$2'"; fails=$((fails + 1)); fi; }

check "$(sh "$helper" status | tr '\n' ' ')" "printing off modem off " "both off: as a new installation"
sh "$helper" printing on
check "$(sort "$dir/enabled" | tr '\n' ' ')" "cups-browsed.service cups.path cups.service cups.socket " \
	"printing on: CUPS, what starts it, and cups-browsed enabled and started"
check "$(sh "$helper" status | head -1)" "printing on" "printing reads on"
check "$([ -e "$dir/state/services-chosen" ] && echo yes)" yes "a choice made: left for the postinst to see"
sh "$helper" modem on
check "$(sh "$helper" status | tail -1)" "modem on" "the modem service on"
sh "$helper" printing off
check "$(cat "$dir/enabled")" "ModemManager.service" "printing off: all four stopped and disabled, the modem left"
check "$(sh "$helper" status | head -1)" "printing off" "printing reads off"
printf 'ModemManager.service\n' > "$dir/units"
if sh "$helper" printing on 2>/dev/null; then r=0; else r=$?; fi
check "$r" 3 "printing not installed: says so (exit 3)"
if sh "$helper" modem maybe 2>/dev/null; then r=0; else r=$?; fi
check "$r" 2 "neither on nor off: a usage error"
exit $fails
