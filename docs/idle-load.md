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
| "used" after login | 614 MB | about 490 MB |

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
- **File Sharing's servers** (`debian/zacos9-session.postinst`, the ISO
  hook, `zacos9-sharing-helper`): winbind, samba-ad-dc, and AppleTalk's
  papd, a2boot, timelord and macipgw, which File Sharing never uses, are
  off; atalkd runs only while Mac (AFP) sharing is on. About 20 MB.
- **Menu bar gauges** (`docs/menubar-right-side.md`): redrawn only when
  what they show changed.

## Left as they are, for now

- **Xwayland** (12 MB anonymous, 55 MB with its files) starts with the
  session because fcitx5's XIM frontend connects to it; without that it
  would start with the first X11 program. X11 programs that use only XIM
  would lose Japanese input.
- cups-browsed (network printers found by themselves), ModemManager
  (mobile broadband), freshclam's daemon (ClamAV, a few MB): useful to
  some.
- PipeWire (0.4% of a core for its three processes, every device
  suspended) and the screen saver reaped only at the next idle update (a
  zombie, no memory).
