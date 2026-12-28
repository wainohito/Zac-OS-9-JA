#!/usr/bin/env python3
"""The PipeWire filter for the 12-inch MacBook's speakers.

make-speaker-conf.py mb81|a1534 > FILE

Two channels in, four out: left and right go to both speakers of their side
unchanged in time (PipeWire's own upmix would delay the rear pair). mb81 adds
the equalizer of github.com/thomas-shirley/macbook8.1-speaker-driver.
It is a WirePlumber "smart filter": in the way of the speakers only, so
headphones, HDMI and Bluetooth are left alone, and the volume stays theirs.
"""
import sys

EQ = [("bq_highshelf", 20.0, 0.707, 10.0),  # what the bands take, back
      ("bq_highpass", 134.0, 0.707, None), ("bq_highpass", 137.0, 0.707, None),
      ("bq_peaking", 258.0, 0.79, 4.0), ("bq_peaking", 365.0, 5.05, -2.0),
      ("bq_peaking", 1800.0, 2.32, -3.5), ("bq_highshelf", 265.0, 1.65, -3.0),
      ("bq_peaking", 875.0, 0.62, -10.0), ("bq_peaking", 12800.0, 0.56, -14.0),
      ("bq_peaking", 3000.0, 0.96, -5.0), ("bq_peaking", 4870.0, 2.96, -4.0)]

model = sys.argv[1]
bands = {"mb81": EQ, "a1534": []}[model]
nodes, links = [], []
for side in "LR":
    chain = ["%s_in" % side]
    nodes.append('{ type = builtin name = %s_in label = copy }' % side)
    for i, (label, freq, q, gain) in enumerate(bands):
        name = "%s_eq%d" % (side, i)
        g = "" if gain is None else ' "Gain" = %s' % gain
        nodes.append('{ type = builtin name = %s label = %s control = { "Freq" = %s "Q" = %s%s } }'
                     % (name, label, freq, q, g))
        chain.append(name)
    links += ['{ output = "%s:Out" input = "%s:In" }' % p for p in zip(chain, chain[1:])]
    for end in ("front", "rear"):
        nodes.append('{ type = builtin name = %s_%s label = copy }' % (side, end))
        links.append('{ output = "%s:Out" input = "%s_%s:In" }' % (chain[-1], side, end))
pad = "\n          "
print('''# Made by make-speaker-conf.py %s
context.properties = { log.level = 2 }
context.spa-libs = {
  audio.convert.* = audioconvert/libspa-audioconvert
  support.* = support/libspa-support
}
context.modules = [
  { name = libpipewire-module-rt args = { } flags = [ ifexists nofail ] }
  { name = libpipewire-module-protocol-native }
  { name = libpipewire-module-client-node }
  { name = libpipewire-module-adapter }
  { name = libpipewire-module-filter-chain
    args = {
      node.description = "MacBook Speaker Sound"
      media.name = "MacBook Speaker Sound"
      filter.graph = {
        nodes = [%s
        ]
        links = [%s
        ]
        inputs = [ "L_in:In" "R_in:In" ]
        outputs = [ "L_front:Out" "R_front:Out" "L_rear:Out" "R_rear:Out" ]
      }
      capture.props = {
        node.name = "macbook_speaker_filter"
        media.class = Audio/Sink
        audio.position = [ FL FR ]
        priority.session = 1
        filter.smart = true
        filter.smart.name = "macbook-speaker"
        filter.smart.target = { device.profile.name = "macbook-speaker" }
      }
      playback.props = {
        node.name = "macbook_speaker_filter.output"
        node.passive = true
        audio.position = [ FL FR RL RR ]
        stream.dont-remix = true
      }
    }
  }
]''' % (model, pad + pad.join(nodes), pad + pad.join(links)))
