# zacos9-macbook12

12 インチの MacBook（A1534、2015〜2017）で ZacOS 9 JA を使うためのパッケージです。
`scripts/build-macbook12-deb.sh` が作り、専用の Live ISO（`scripts/build-live-macbook12.sh`）に入ります。
[NEXTSPACE-J](https://github.com/wainohito/nextspace-j) の `Hardware/MacBook12` を PipeWire 向けに作り直したものです。

- 機種は起動のたびに `setup` が見分け、設定を `/run` に置きます。1 本の USB で 3 機種とも起動できます。
- **スピーカー**：2015 は `patches/`、2016・2017 は `audio/` のドライバ。カーネルを更新すると `kernel-hook` が作り直します（ネットワークが必要。記録は `/var/log/zacos9-macbook12.log`）。
- **スピーカーとイヤホンの切り替え**：2 つを別のプロファイルにし（`pipewire/macbook81.conf`、`pipewire/macbook-a1534.conf`）、WirePlumber が端子を見て切り替えます。2015 は、スピーカー（PCM 2）とイヤホン（PCM 0）を同時に開くとスピーカーの音が消えるためです。2016・2017 は PCM が 1 つで、開いたまま抜き差しすると両方とも無音になるため、切り替えのたびに開き直します。イヤホンが挿さっている間はスピーカーを選べません（`macbook12-speaker.conf`）。
- **切り替えた直後の音量**：出力は抜き差しのたびに作り直され、PipeWire の初期値は 100% です。設定した音量になる前に大きな音が出ないよう、音量 0 から始めます（`51-zacos9-macbook12.conf`）。
- **音質補正**：`pipewire/make-speaker-conf.py` が作る PipeWire のフィルタ。スピーカーに出すときだけ通ります。
- **Bluetooth**：`bluetooth/`（apple-bt-serdev、DKMS）。
- **動作確認**：`macbook12-check`。Live USB では `ZAC-REPORT` という区画に記録を保存します。シリアル番号、Wi-Fi の名前、MAC アドレスは入りません。
- **Live USB の画面**：`zacos9-live-usb`（ソースは `shell/liveusb`）。Live USB のデスクトップが出たあとに 1 回だけ自動で開き、`macbook12-check` の結果を一覧で見せます。左右のスピーカーを小さな音で確かめるボタン、音量、音の出る先、「インストール…」もここにあります。閉じたあとは、デスクトップの「ZacOS 9 JA Live USB」から開けます。インストールした後は自動では開きません。
- カメラ（Broadcom 1570）は Linux のドライバがなく、使えません。

出典：[thomas-shirley/macbook8.1-speaker-driver](https://github.com/thomas-shirley/macbook8.1-speaker-driver)（2015）、
[leifliddy/macbook12-audio-driver](https://github.com/leifliddy/macbook12-audio-driver)（2016・2017、GPL-2.0-or-later）。
