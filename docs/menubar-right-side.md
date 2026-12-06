# The menu bar's right side: gauges and order

Two gauges at the left of the menu bar's right side, each turned on in Zac
Menu Options ▸ Menu Bar (`menubar-cpu` and `menubar-network` in
desktop.conf, `true`; off by default). `shell/menubar/gauges.c`.

- **CPU**: an icon title 15 pixels high, a bar per core, filled from the
  bottom as busy as the core was over the last second (`/proc/stat`:
  everything but idle and iowait), on a grey track: blue up to 50%, yellow
  up to 80%, red above (`gauges_cpu_color`). The bars are 5 pixels wide
  for up to 4 cores, 3 for up to 8, then 2, a pixel apart, so the title
  grows with the cores (`mbar_title.icon_w`; 4 cores 23 pixels, 8 31, 16
  47); past 32 cores two or more share a bar (the busiest shows), and the
  title stays 95 pixels (`gauges_cpu_width`). Its menu: the average and
  each core (up to 16), then Open Pedigree….
- **Network**: `↓1.2M ↑34K`: bytes a second in and out over every
  interface but loopback (`/proc/net/dev`), always with a unit (B, K, M,
  G). The title is drawn in pieces at fixed places (`mb_menu.cells`,
  `mbar_title.cells`), as figures in a monospaced font: each arrow, then a
  field as wide as `888K`, filled from its right edge, the unit in a column
  as wide as the widest unit, each digit in one as wide as the widest digit
  (centred), the point in its own. The arrows and units never move, and
  the title's width stays the same. Its menu: the rates in KB/s or MB/s,
  then Open TCP/IP…, or Connections Now… when the WhiteGate firewall
  (packaged apart) is installed: `whitegate --show now`.

By default they are at the left of the right side, before the clock, so
their changing widths move nothing else. A 1-second timer reads `/proc`
only while one is on (`arm_gauges`, again when desktop.conf changes), and
only when what they show changed (`gauges_changed`: the bars' heights and
colours, the figures) are the gauges' titles made again and the bar
repainted (`menus_refresh_gauges`); with a menu open the reading waits, and
with bars on several screens the whole bar is built again.
`ZACOS9_PROC_STAT` and `ZACOS9_PROC_NET_DEV` point the readings elsewhere
for test `menubar-gauges`.

## Inspectan's check (ZacOS 9 JA)

While inspectan-agent runs a check (Inspectan, tamper detection, packaged
apart), the menu bar shows it beside WhiteGate's shield instead of the
agent's own window: `shell/menubar/inspmenu.c`. The agent owns
`org.inspectan.Agent1` on the session bus while it runs; when the name
appears the menu bar calls `Attach` (the agent then draws nothing of its
own), reads `GetStatus` and each `Changed` signal, a JSON object (`phase`,
`percent`, `elapsed_ms`, `problems`, `init`, `label`), and the title goes
when the name does.

- **Checking**: a navy shield, 11 by 13 pixels as WhiteGate's, with a
  white track filled from the bottom as far as the check has gone (as the
  CPU gauge's bars), and the percentage beside it in fixed columns as the
  network gauge's figures (`gauges_percent_cells`: a field as wide as
  `100%`), so the title keeps its width. A title can have an icon and cells
  together (`mbar_title`, `MBAR_ICON_CELL_GAP`). Its menu: how far, the
  agent's step, the time so far, Open Inspectan… and Stop Checking
  (`inspectan-agent open`, `inspectan-agent cancel`).
- **Done**: green with a white tick, red with a white mark when problems
  were found, grey when the check couldn't finish; the menu says so with
  the time taken. It stays until the agent exits (the time the user chose
  to see OK, or while it opens Inspectan's window for the problems).

The title is made again only when the percentage or the result changes.
Test `menubar-inspectan`.

## The right side's order

With the gauges on, the right side holds more, and what sits next to the
clock is the user's choice. The titles at the right of the bar but the
Application menu (always last) can be put in another order: hold down
Option and drag one (the menu opens on the press; when Option is down while
the button is held, it closes and the title follows the pointer, taking the
place of the next one over once past its middle). The clock and Sticky
Keys, which have no menu, move with a plain drag of 6 pixels; the clock
clicked still flips between time and date. The menu bar learns about
Option from the keyboard focus its menu overlay gets, so a title with a
menu is moved only once its menu has opened.

The order is kept in desktop.conf as `menubar-order`, the titles' ids
(`mb_menu.id`: `cpu`, `network`, `clock`, `sticky`, `keyboard`, `input`, and in
ZacOS 9 JA `whitegate`, its shield, and `inspectan`), comma separated (`shell/menubar/order.c`). `menus_rebuild` puts the titles
in that order; one not named stays just after the one it followed when
built. Saving keeps the places of titles not on the bar just then (a gauge
turned off), after the title they followed. Test `menubar-order`.
