# Load and memory at rest (ZacOS 9 JA)

What an idle desktop costs, and what was cut. Measured on a VM (8 GB,
6 cores, Debian 13), logged in, nothing open, 60 seconds.

## How to measure

- CPU: each process's utime + stime from `/proc/PID/stat`, twice, 60 s
  apart. A program's finished children count in its cutime + cstime, not
  its own: look at both.
- Memory: free's and top's "used" is MemTotal − MemAvailable, and
  MemAvailable leaves out the kernel's free-page reserve (its low and high
  marks follow `vm.min_free_kbytes`). A process's share of "used" is its
  `Anonymous:` in `/proc/PID/smaps_rollup`; its file pages (`Pss` minus
  that) are cache and count as available.

## What was cut

| | before | after |
|---|---|---|
| Finder, with its children | 8.3% of a core | 0.16% |
| "used" after login | 651 MB | 441 MB (457 MB once an X11 program has run) |

- **Mac disk discovery** (`shell/files/localvolumes.cpp`): `zacos9-mac-disks
  scan`, a Python process, ran every 3 seconds — 7.5% of a core, and work
  for the system bus, udisks and polkit each time — and the Finder's
  volume callbacks ran after each. It now runs at start and when udisks
  signals a change (ObjectManager, and PropertiesChanged of Block or
  Filesystem), half a second after the last of a burst; the callbacks run
  only when the set of Mac disks changed. Without a system bus it polls as
  before.
- **GLib events in the Finder**: a 25 ms timer iterated GLib's default
  context, 40 wake-ups a second. Qt's dispatcher in the session is
  `QPAEventDispatcherGlib`, which runs that context already: the timer is
  made only with another dispatcher (`QT_NO_GLIB=1`).
- **The kernel's free-page reserve** (`system/memory/zacos9-memory-reserve`,
  a oneshot at sysinit): with transparent huge pages on, khugepaged raises
  `vm.min_free_kbytes` (66 MB at 8 GB, 11 MB otherwise), and "used" grew by
  some 125 MB with it. It goes back to the kernel's own formula,
  sqrt(KB × 16), never raised; `/etc/sysctl.d` still wins.
- **File Sharing's servers** (`system/services/zacos9-quiet-services`, the
  ISO hook, `zacos9-sharing-helper`): winbind, samba-ad-dc, and AppleTalk's
  papd, a2boot, timelord and macipgw, which File Sharing never uses, are
  off; atalkd runs only while Mac (AFP) sharing is on. About 20 MB.
- **Xwayland at login** (`session/zacos9-fcitx-autostart`,
  `session/zacos9-xim-connect`, `compositor/src/xwayland.c`): Xwayland is
  lazy, but Fcitx connected to X11 at once for its XIM, so it started with
  the session and stayed (12 MB anonymous, 55 MB with its files). Fcitx now
  starts without DISPLAY; each time Xwayland is ready the compositor runs
  `zacos9-xim-connect`, which waits up to 15 s for Fcitx on the session bus
  and calls `org.fcitx.Fcitx.Controller1.OpenX11Connection`. An X11
  program already open gets the input method when it appears
  (XRegisterIMInstantiateCallback, as Wine and xterm do); later ones at
  once. Once Fcitx has connected, Xwayland stays until logout, as before.
- **Menu bar gauges** (`docs/menubar-right-side.md`): redrawn only when
  what they show changed.
- **The Collar's Bluetooth check** (`shell/collar/systemcontrols.cpp`): every
  5 s it asked BlueZ for its adapters, and on a computer without Bluetooth
  each call made D-Bus try to start bluetooth.service (skipped: no
  /sys/class/bluetooth) and wait 25 s for it, some 400 times a day's
  session. The call no longer asks D-Bus to start BlueZ; BlueZ runs where
  there's an adapter anyway (bluetooth.target).
- **Shut-down** (`session/xdg-document-portal-zacos9.conf`): the document
  portal (FUSE on /run/user/UID/doc) once ignored SIGTERM as the session
  stopped, and shut-down waited systemd's 90 s for it. Its stop timeout is
  5 s.

- **Printing and mobile broadband modems** (`system/services`): CUPS
  (`cups.socket`, `cups.path`, `cups.service`) with cups-browsed, and
  ModemManager, are off in a new installation and turned on where they're
  used: Printer Picker's Printing: Active / Inactive (the Chooser's AppleTalk
  switch), and TCP/IP's Use mobile broadband modems. On: enabled and
  started; off: disabled and stopped (ModemManager's D-Bus activation
  alias goes with it). `zacos9-services-helper` does it as root through
  pkexec (administrators at the computer, no password) and leaves
  `/var/lib/zacos9/services-chosen`. The ISO hook turns both off and leaves
  it too; `zacos9-quiet-services` (the session package's postinst), on a
  system without it, turns off printing unless a printer is set up in
  CUPS, and the modem service unless NetworkManager has a gsm or cdma
  connection.
- **In the installer** (`iso-netinst/zacos9-ja-late.sh`, and
  `zacos9-netinst` for ZacOS's own): Debian's
  installer configures packages in a chroot with no systemd running. The
  postinst used to skip everything there, so the netinst ISO left all of
  these services on. `zacos9-quiet-services` and the helper now disable
  without stopping when systemd isn't running, and the installer's last
  step runs `zacos9-quiet-services --installing` once every package is in,
  since CUPS and others may be configured after ours and turn themselves on.

## Left as they are, for now

- freshclam's daemon (ClamAV, a few MB), only while the virus check is on.
- PipeWire (0.4% of a core for its three processes, every device
  suspended) and the screen saver reaped only at the next idle update (a
  zombie, no memory).
