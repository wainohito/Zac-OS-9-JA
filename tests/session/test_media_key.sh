#!/bin/sh
# zacos9-media-key: steps, limits and which device, with busctl and pactl faked.
set -eu
key=$1
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
b=$t/sys/class/backlight l=$t/sys/class/leds
mkdir -p "$b/acpi_video0" "$b/intel_backlight" "$l/spi::kbd_backlight" "$l/input0::capslock"
light() { echo "$2" >"$1/max_brightness"; echo "$3" >"$1/brightness"; }
light "$b/acpi_video0" 100 50; echo firmware >"$b/acpi_video0/type"
light "$b/intel_backlight" 1600 800; echo raw >"$b/intel_backlight/type"
light "$l/spi::kbd_backlight" 255 0
printf '#!/bin/sh\necho "$@" >>%s/log\n' "$t" >"$t/busctl"
printf '#!/bin/sh\ncase $1 in get-sink-volume) echo "Volume: front-left: 1 /  $(cat %s/vol)%% / 0 dB,   front-right: 1 / 9%% / 0 dB";; *) echo "$@" >>%s/log;; esac\n' "$t" "$t" >"$t/pactl"
chmod 755 "$t/busctl" "$t/pactl"
run() { : >"$t/log"; ZACOS9_SYSFS=$t/sys ZACOS9_BUSCTL=$t/busctl ZACOS9_PACTL=$t/pactl sh "$key" "$1"; }
is() { grep -q -- "$1\$" "$t/log" || fail "$2: $(cat "$t/log")"; }
run brightness-up; is "ssu backlight intel_backlight 900" "a step up on the driver's own control"
echo 40 >"$b/intel_backlight/brightness"; run brightness-down; is "intel_backlight 1" "never fully dark"
rm -r "$b/intel_backlight"; echo 98 >"$b/acpi_video0/brightness"
run brightness-up; is "ssu backlight acpi_video0 100" "the firmware's control when there is no other, up to its most"
run keyboard-down; is "ssu leds spi::kbd_backlight 0" "the keys may go dark"
run keyboard-up; is "kbd_backlight 16" "a step for the keys"
echo 40 >"$t/vol"; run volume-up; is "set-sink-volume @DEFAULT_SINK@ 46%" "louder"; is "set-sink-mute @DEFAULT_SINK@ 0" "louder ends mute"
echo 3 >"$t/vol"; run volume-down; is "set-sink-volume @DEFAULT_SINK@ 0%" "down to silent"
echo 98 >"$t/vol"; run volume-up; is "@DEFAULT_SINK@ 100%" "no louder than 100%"
echo 130 >"$t/vol"; run volume-up; is "@DEFAULT_SINK@ 130%" "a louder choice of the Sound panel's stays"
run mute; is "set-sink-mute @DEFAULT_SINK@ toggle" "mute"
rm -rf "$b" "$l"; run brightness-up; run keyboard-up; [ ! -s "$t/log" ] || fail "nothing to set: $(cat "$t/log")"
! run nonsense 2>/dev/null || fail "an unknown action"
echo ok
