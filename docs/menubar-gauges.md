# Activity gauges in the menu bar (ZacOS 9 JA)

Two gauges at the left of the menu bar's right side, each turned on in Zac
Menu Options ▸ Menu Bar (`menubar-cpu` and `menubar-network` in
desktop.conf, `true`; off by default). `shell/menubar/gauges.c`.

- **CPU**: an icon title, a bar per core across its 20 × 15 pixels, filled
  from the bottom as busy as the core was over the last second
  (`/proc/stat`: everything but idle and iowait), in the accent's dark
  shade on a grey track. 2-pixel bars with gaps while they fit, then
  1-pixel ones; more cores than columns share one (the busiest shows).
  Its menu: the average and each core (up to 16), then Open Pedigree….
- **Network**: a text title, `↓1.2M ↑34K`: bytes a second in and out over
  every interface but loopback (`/proc/net/dev`). Its menu: the rates in
  KB/s or MB/s, then WhiteGate's Connections Now… when WhiteGate is there.

They are at the left of the right side, before the clock, so a width that
changes every second moves nothing else (`mb_bar.n_gauges`; the clock is
`right[n_gauges]`). A 1-second timer reads `/proc` only while one is on
(`arm_gauges`, again when desktop.conf changes), and only the gauges'
titles are made again and the bar repainted (`menus_refresh_gauges`); with
a menu open the reading waits, and with bars on several screens the whole
bar is built again. `ZACOS9_PROC_STAT` and `ZACOS9_PROC_NET_DEV` point the
readings elsewhere for test `menubar-gauges`.
