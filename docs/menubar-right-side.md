# The menu bar's right side: gauges and order (ZacOS 9 JA)

Two gauges at the left of the menu bar's right side, each turned on in Zac
Menu Options ▸ Menu Bar (`menubar-cpu` and `menubar-network` in
desktop.conf, `true`; off by default). `shell/menubar/gauges.c`.

- **CPU**: an icon title, a bar per core across its 20 × 15 pixels, filled
  from the bottom as busy as the core was over the last second
  (`/proc/stat`: everything but idle and iowait), in the accent's dark
  shade on a grey track. 2-pixel bars with gaps while they fit, then
  1-pixel ones; more cores than columns share one (the busiest shows).
  Its menu: the average and each core (up to 16), then Open Pedigree….
- **Network**: `↓1.2M ↑34K`: bytes a second in and out over every
  interface but loopback (`/proc/net/dev`), always with a unit (B, K, M,
  G). The title is drawn in pieces at fixed places (`mb_menu.cells`,
  `mbar_title.cells`), as figures in a monospaced font: each arrow, then a
  field as wide as `888K`, filled from its right edge, the unit in a column
  as wide as the widest unit, each digit in one as wide as the widest digit
  (centred), the point in its own. The arrows and units never move, and
  the title's width stays the same. Its menu: the rates in KB/s or MB/s,
  then WhiteGate's Connections Now… when WhiteGate is there.

By default they are at the left of the right side, before the clock. A 1-second timer reads `/proc` only while one is on
(`arm_gauges`, again when desktop.conf changes), and only the gauges'
titles are made again and the bar repainted (`menus_refresh_gauges`); with
a menu open the reading waits, and with bars on several screens the whole
bar is built again. `ZACOS9_PROC_STAT` and `ZACOS9_PROC_NET_DEV` point the
readings elsewhere for test `menubar-gauges`.

## The right side's order

The titles at the right of the bar but the Application menu (always last)
can be put in another order: hold down Option and drag one (the menu
opens on the press; when Option is down while the button is held, it
closes and the title follows the pointer, taking the place of the next one
over once past its middle). The clock and Sticky Keys, which have no menu,
move with a plain drag of 6 pixels; the clock clicked still flips between
time and date. The menu bar learns about Option from the keyboard focus its
menu overlay gets, so a title with a menu is moved only once its menu has
opened.

The order is kept in desktop.conf as `menubar-order`, the titles' ids
(`mb_menu.id`: `cpu`, `network`, `clock`, `sticky`, `keyboard`, `input`,
`whitegate`), comma separated (`shell/menubar/order.c`). `menus_rebuild`
puts the titles in that order; one not named stays just after the one it
followed when built. Saving keeps the places of titles not on the bar just
then (a gauge turned off), after the title they followed. Test
`menubar-order`.
