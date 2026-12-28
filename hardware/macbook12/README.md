# zacos9-macbook12

12 インチの MacBook（A1534、2015〜2017）で ZacOS 9 JA を使うためのパッケージです。
`scripts/build-macbook12-deb.sh` が作り、専用の Live ISO（`scripts/build-live-macbook12.sh`）に入ります。
[NEXTSPACE-J](https://github.com/wainohito/nextspace-j) の `Hardware/MacBook12` を PipeWire 向けに作り直したものです。

- 機種は起動のたびに `setup` が見分け、設定を `/run` に置きます。1 本の USB で 3 機種とも起動できます。
- **スピーカー**：2015 は `patches/`、2016・2017 は `audio/` のドライバ。カーネルを更新すると `kernel-hook` が作り直します（ネットワークが必要。記録は `/var/log/zacos9-macbook12.log`）。
- **2015 の音の切り替え**：スピーカー（PCM 2）とイヤホン（PCM 0）を同時に開くと、スピーカーの音が消えます。`pipewire/macbook81.conf` で 2 つを別のプロファイルにし、一方しか開けないようにしています。切り替えは WirePlumber が端子を見て行います。
- **音質補正**：`pipewire/make-speaker-conf.py` が作る PipeWire のフィルタ。スピーカーに出すときだけ通ります。
- **Bluetooth**：`bluetooth/`（apple-bt-serdev、DKMS）。
- **動作確認**：`macbook12-check`。Live USB では `ZAC-REPORT` という区画に記録を保存します。シリアル番号、Wi-Fi の名前、MAC アドレスは入りません。
- カメラ（Broadcom 1570）は Linux のドライバがなく、使えません。

出典：[thomas-shirley/macbook8.1-speaker-driver](https://github.com/thomas-shirley/macbook8.1-speaker-driver)（2015）、
[leifliddy/macbook12-audio-driver](https://github.com/leifliddy/macbook12-audio-driver)（2016・2017、GPL-2.0-or-later）。
