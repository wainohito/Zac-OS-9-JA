<p align="center">
  <img src="assets/boot/zacos-logo.png" alt="ZacOS 9 のロゴ：虹色の円の中の犬" width="160">
</p>

<h1 align="center">ZacOS 9 JA</h1>

<p align="center">
  <b>クラシックな Platinum デスクトップを、いまの PC で。日本語で。</b><br>
  Mac OS 8・9 風の Debian Linux 用デスクトップ「ZacOS 9」を、<br>
  日本語で快適に使えるようにした独立フォーク「ZacOS 9 JA」です。
</p>

<p align="center">
  <a href="#ライセンス"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-555?style=for-the-badge"></a>
  <a href="#入手方法"><img alt="Debian 13" src="https://img.shields.io/badge/Debian-13-a80030?style=for-the-badge"></a>
</p>

<p align="center">
  <img src="docs/screenshots/ja/desktop.png" alt="ZacOS 9 のデスクトップ（1.5 倍の HiDPI）：Zacintosh HD のウインドウ、Scribble の書類、計算機、アピアランス・コントロールパネル">
</p>

English: [README.en.md](README.en.md)（原文）

## ZacOS 9 JA について

**ZacOS 9 JA** は、[ZacOS 9](https://github.com/chromasystemprofessional/Zac-OS-9)
のリリース 1.18.79（2026 年 12 月）をもとに、日本語で使う人向けに改変した
**独立したフォーク**です。ZacOS 9 プロジェクトとは関係がなく、公式版ではありません。
ここでの変更に関する問題は、上流ではなくこのリポジトリに報告してください。

### 独立フォークにした理由

ZacOS 9 JA は**日本語での表示を最優先**にしています。そのために、Mac OS 9 の
ビットマップ文字の再現という上流の大切な設計を変え、すべての文字を輪郭フォントで
描くようにしました。これは上流の目指すものとは異なる選択なので、変更を上流に
提案することはせず、独立したフォークとして公開しています。上流の改善は、
日本語化とぶつからない範囲でできるだけ取り込んでいきます。

名前は、上流と区別できるよう末尾に「JA」を付けて **ZacOS 9 JA** としています。

主な変更点：

- **全面的な日本語化**：メッセージカタログ全体、コントロールパネル内のラベル、
  すべてのアプリケーション名を、Mac OS 9 日本語版の用語（ファイル／編集／表示／特別、
  ゴミ箱、情報を見る、エイリアスなど）で翻訳しました。
- **今風の文字描画（HiDPI 対応）**：1990 年代風のビットマップ文字をやめ、すべての
  文字を輪郭フォント（既定は Noto Sans CJK JP）でなめらかに描きます。1.25〜1.75 倍に
  加えて 2 倍・3 倍の表示でも、文字は画面の実解像度で描き直されます。
  `~/.config/zacos9/desktop.conf` に `ui-text=bitmap` と書くと元のビットマップ文字に
  戻せます。
- **メニューバーの入力モード表示**：Mac OS 9 日本語版のキーボードメニューのように、
  Mozc の入力モード（あ・ア・Ａ・ｱ・A）を Mozc のアイコンと同じオレンジの四角で表示し、
  モード・入力メソッドの切り替えや Mozc のツールをメニューから選べます。
- **ターミナルのフォント設定**：アピアランス ▸ フォントでターミナルの書体と
  サイズを選べます（既定は VL ゴシック）。ターミナルの「ファイル」メニューの
  「フォント設定…」からも開けます。
- **ファイアウォール WhiteGate とウイルス対策**：通信を許可した相手だけに絞る
  WhiteGate を標準で入れ、コントロールパネル「セキュリティ」から ClamAV による
  ダウンロードの自動検査・スキャン・隔離を使えます。改ざん検知 Inspectan は、
  パッケージ管理の外で変わったプログラムやシステムのファイルを定期的に調べます
  （ISO から入れたときは、最初のログインで使うかを聞きます）。
- **通信量の表示 Olaireky**：どのアプリが、どこと、どれだけ通信したかを、一覧と
  小さなグラフで見られます（アプリケーションフォルダ）。記録は WhiteGate が取り、
  このコンピュータの中だけに保存します。見慣れない通信を見つけて、WhiteGate で
  止めるときの手がかりになります。
- **欧文フォント EB Garamond と Cloecoal**：どちらも最初から入っています。
- **フォント管理**：プログラムに見せるフォントを、通常・等幅に分けて太さごとに
  選べます。CJK の地域版や使わない太さを一覧から外せます。
- **スクリブルで Markdown**：テキストエディタのスクリブルで、.md を書いて
  プレビューで確かめられます（⌘R で切り替え、書式メニュー、チェックリスト）。
- **メニューバーのゲージ**：CPU とネットワークの使用状況をメニューバーに表示でき、
  右側の項目は Option ＋ドラッグで並べ替えられます。
- **軽く**：使っていないサービス（印刷、携帯回線のモデム、ファイル共有の部品）は
  動かさず、ログイン直後のメモリ使用量は約 440 MB です。

変更の内容はこのリポジトリの履歴と `debian/changelog`（バージョン `+ja`）にあります。

### 作者さんへの感謝

ZacOS 9 を作り、自由なソフトウェアとして公開してくださった作者
（[chromasystemprofessional](https://github.com/chromasystemprofessional)）に、
心から感謝します。ウインドウマネージャからメニューバー、Sniffer、30 を超える
コントロールパネルまで、Mac OS 9 の落ち着いた使い心地を細部まで丁寧に、しかも
一から作り上げた、本当に素晴らしいプロダクトです。翻訳の仕組みやテストまで
きちんと整えられていたおかげで、このフォークの日本語化も安心して進められました。
ZacOS 9 JA は、その仕事への敬意を込めて、日本語で使う人にも届けるためのものです。

## なぜ ZacOS 9？

コンピュータが落ち着いた道具だった頃を覚えていますか？ メニューバーはひとつ、
ウインドウは置いた場所にとどまり、デスクトップは自分好みに整えられました。
ZacOS 9 はその感覚を、いまの Web ブラウザやオフィスソフト、ゲームが動くシステムの上に
取り戻します。

ほかのデスクトップに皮をかぶせたものではありません。ウインドウマネージャ、
Sniffer（ファイルブラウザ）、メニューバー、すべてのコントロールパネルが ZacOS 9 の
ために書かれているので、スクロール矢印に至るまで、見た目も動きもそろっています。

## Mac OS 9 のテーマ

Mac OS 9 のアピアランス・テーマや Kaleidoscope のスキームを、システムフォルダに
ドロップしてください。ZacOS が **システムフォルダ ▸ アピアランス ▸ Theme Files** に
しまい、テーマ自身のリソースフォークを読んで、ウインドウの部品やアクセントカラー、
アイコンとカーソル、デスクトップのパターンとピクチャ、警告音までデスクトップを
組み立て直します。インストーラのメニューはなく、ドロップするだけです。

テーマファイルは `.sit`、`.hqx`、`.ksc`、または拡張子なしのどれでも読み込めます。
テーマは、あなた自身の Mac OS 9 のシステムフォルダ（または Old Dog の起動ディスクに
あるもの）から、あなたのコンピュータの上で作られます。ZacOS は Apple の素材を一切
含みません。何を読み込むかは [Themes and sound sets](docs/themes.md) を参照してください。

## 1.18 の新機能（上流）

- **Front Desk**：共用コンピュータ向けのシェル。本物の Unix アカウント、選んだ
  プログラムだけのパネル、アカウントごとのメニューと Finder の制限、ログイン時の
  Front Desk の歓迎画面、The Collar。画面ごとにパネルと前面のプログラムを持てます。
  ソフトウェア ▸ エクストラからインストールします。
- **Bloodhound 1.4**：Sherlock 2 のチャンネルバーを、人物と ZacOS ヘルプの
  チャンネル付きで。**Classic** は対応する Mac OS 9 アプリケーションを Sniffer から
  開き、そのウインドウを通常の ZacOS のウインドウとして表示できます。
- **Silver Coat Dark**：ウインドウ、メニューバー、パネル、リスト、テキスト欄、
  コントロール、デスクトップまでの本格的なダークモード。有効なときに起動した Qt の
  プログラムも従います。
- **Netzac**：Navigator 4.0 風の Web ブラウザ。ソフトウェアのエクストラから入手でき、
  デスクトップに **Browse the Web** のエイリアスを追加します。
- **デスクトップを他のディストリビューション向けにパッケージ化**：`zacos9-session`
  はデスクトップだけ、`zacos9-greeter` は greetd のログインウインドウ、`zacos9` は
  システム全体の統合です。

すべての変更は上流の[リリースノート](https://github.com/chromasystemprofessional/Zac-OS-9/releases)
にあります。

## できること

<table>
  <tr>
    <td width="50%"><img src="docs/screenshots/ja/zac-menu.png" alt="Zac メニューを開いたところ：コントロールパネル、最近使った項目、デスクアクセサリ、ヘルプの吹き出し"></td>
    <td width="50%"><img src="docs/screenshots/ja/control-panels.png" alt="システムフォルダとコントロールパネル・フォルダ：アピアランス、Bluetooth、日付と時刻、モニタ、マウス、サウンド、ユーザなど 32 のコントロールパネル"></td>
  </tr>
  <tr>
    <td><b>Zac メニュー</b>：デスクアクセサリ（計算機、メモ帳、Stash、Dog Ears、
      キータグ、サウンドレコーダ）、最近使ったプログラムと書類、強制終了。</td>
    <td><b>本物のコントロールパネル</b>：アピアランス、サウンド、モニタ、マウス、日付と時刻、
      省エネルギー、ユーザ、ファイル共有、起動ディスクなど、それぞれ専用のウインドウで。</td>
  </tr>
</table>

- **Sniffer**：大きさと位置を覚えている空間的なウインドウ、システムフォルダと
  アプリケーションのある Zacintosh HD、ラベル、情報を見る、検索、スプリングフォルダ。
  `.zip`、`.7z`、StuffIt の `.sit`、自己解凍形式の `.sea`、BinHex の `.hqx` は
  ダブルクリックで開けます。
- **クラシック Mac のソフトウェア**：**Old Dog** が SheepShaver エミュレータで
  クラシック Mac OS を起動します。ROM と Mac OS のインストールディスクはご自身で
  用意してください。エミュレータは上流の ISO と `zacos9-emulators` パッケージに
  入っています。Debian にインストールした場合は ZacOS のリポジトリから入れるか、
  ソースからビルドします（[emulation/README.md](emulation/README.md)）。
- **ゲーム**：ゲーム機のカートリッジやディスクは専用のアイコンで表示され、エクストラの
  Game Player が NES、スーパーファミコン、セガ、ゲームボーイ、ゲームボーイアドバンス、
  PlayStation、NINTENDO64 のゲームを Platinum の枠のウインドウで動かします。
- **古い Mac とつながる**：AppleShare（AFP）と Windows（SMB）のサーバを
  ネットワークブラウザで探してマウントできます（AppleTalk しか話さない Mac も）。
  自分のフォルダをファイル共有で公開することもできます。ネットワークディスクは
  起動時にマウントするよう保存でき、システムフォルダ ▸ 起動項目に表示されます。
  Mac の HFS／HFS+ のディスクやディスクイメージは読み出し専用で開けます。
- **Windows のプログラム**は Windows インストーラから Wine でインストールできます。
- **プリント**は CUPS 経由で：Platinum 風のプリンタ選択とプリントキュー、USB や
  ネットワークのプリンタ、失敗したときの正直な理由表示、そして各プログラム自身の
  プリントダイアログ（Flatpak のサンドボックス内のプログラムも含む）。
- **The Collar**：Mac OS 9 のコントロールバー。音量、解像度、電源、メディア、明るさ、
  Bluetooth、プリンタ、キーチェーン、スマートフォンのモジュールがあります。
- **自分好みに**：アクセントカラー、デスクトップのパターン（クラシック Mac の `ppat`
  リソースを含む）、壁紙、自分の Mac OS 9 テーマとサウンドセット。
- **家族みんなで**：個別のアカウント、制限付きアカウントとゲストアカウント、
  Sniffer を簡単にするパピーモード、キーチェーン、スクリーンセーバ、パスワード付きの
  画面ロック、ZacOS 9 同士の画面共有。

## 言語

上流の ZacOS 9 は英語、イタリア語、ロシア語、スペイン語、ブラジル・ポルトガル語、
フランス語（カナダ・フランス）、アラビア語に対応し、ヘルプも翻訳されています。
ZacOS 9 JA では日本語の翻訳を完成させ、ヘルプとチュートリアルも日本語にしています
（日本語版特有の機能は「日本語の入力と表示」のページにまとめています）。
ZacOS 9 付属のアプリのメニューも日本語で表示されます。
翻訳の仕組みは [`docs/i18n.md`](docs/i18n.md) にあります。

日本語の入力は Fcitx 5 と Mozc で行います。メニューバーに入力モードが表示されます。

<table>
  <tr>
    <td width="55%"><img src="docs/screenshots/ja/software.png" alt="ソフトウェアのウインドウ：検索欄、Flathub を含める、おすすめからエクストラまでのカテゴリ、Firefox、GIMP、LibreOffice、VLC"></td>
    <td width="45%"><img src="docs/screenshots/ja/about.png" alt="このコンピュータについて：ZacOS 9 JA のバージョン、プロセッサ、グラフィックス、メモリ"></td>
  </tr>
  <tr>
    <td><b>数千のプログラム</b>を Debian のアーカイブと Flathub から。ZacOS Extras
      （Steam、Game Player、Hue Lights、Turntable、Phone、Netzac）もあり、どれも
      Platinum の見た目になります。</td>
    <td><b>このコンピュータについて</b>で動いているバージョンが分かります。
      ソフトウェア・アップデート（Zac メニュー ▸ アップデートを取得）は ZacOS の新しい
      リリース、Debian のセキュリティ修正、エクストラをまとめてインストールします。</td>
  </tr>
</table>

<p align="center">
  <img src="assets/boot/happy-zac.png" alt="Happy Zac：ベージュのコンピュータの画面でほほえむ犬" width="140"><br>
  <i>起動は Mac らしく：Happy Zac、そして画面の下に機能拡張が並んでいきます。</i>
</p>

## プライバシー

ZacOS 9 はあなたを追跡しません。テレメトリ、アクセス解析、オンラインアカウント、
プロジェクト独自のサーバはどれもありません。プロジェクトはインストール数を数えることも
できず、数えようともしていません。ZacOS が行う数少ない通信（ソフトウェア・アップデート、
ソフトウェア、Web 検索、ローカルネットワーク）と、それぞれが何を送るかは
[PRIVACY.md](PRIVACY.md) にすべて書かれています。

## 入手方法

ZacOS 9 JA は、64 ビット PC（x86-64）か、その仮想マシンで動きます。入れ方は
2 つあります。ARM の 64 ビット（arm64）のパッケージもあります（B の方法で入れます。
ISO は x86-64 用だけです）。arm64 版は GitHub Actions で作ってテストしていますが、
実機ではまだ確かめていません。

### A. インストール用 ISO から入れる（おすすめ）

ISO が付いているリリース（現在は [1.18.79+ja1](https://github.com/wainohito/Zac-OS-9-JA/releases/tag/v1.18.79%2Bja1)）から
`zacos9-ja-…-netinst-amd64.iso`（約 1.8 GB）をダウンロードします。ISO から起動すると
ZacOS 9 JA が立ち上がり、**Mac 風のインストーラ**が開きます。Debian 本体と Web
ブラウザ（Firefox と Chromium。デスクトップにエイリアスが置かれます）は、インストール中に
インターネットから取得します（netinst 方式）。ISO はリリースごとには作らないので、
インストールしたあと「アップデートを取得」で最新版にしてください（下の手順 6）。

> **ご注意：** netinst 方式のため、インストール中に Debian と ZacOS 9 JA の
> パッケージ（1,000 個以上、合計 1 GB 程度）をダウンロードします。
> **高速なインターネット回線のある場所で、有線 LAN などで安定してつながった状態**で
> インストールしてください。回線が遅いと、インストールに長い時間がかかります。

1. ISO を USB メモリに書き込むか（[balenaEtcher](https://etcher.balena.io/)、
   Linux なら `dd`）、仮想マシン（UTM、VirtualBox など）の起動ディスクに指定して
   起動します。
2. ロゴのあと、ZacOS 9 JA のデスクトップとインストーラが開きます。言語（日本語が
   選ばれています）を確かめて「続ける」をクリックします。
3. キーボード（日本語 JIS・英語 US）を選びます。有線 LAN はつなぐだけで使えます。
   Wi-Fi は「TCP/IP…」で接続します。「続ける」をクリックすると、インターネットに
   つながっているかを確かめます。
4. インストール先のディスクを選びます。ディスク全体を消して使うことも、Windows などを
   残して空いているところに入れることもできます（16 GB 以上必要です）。消えるものは
   画面に表示されます。**「インストール」をクリックすると始まり、途中の確認はありません**
   ので、残したいファイルは先にバックアップしてください。
5. 終わったら「再起動」をクリックし、ISO（USB メモリ）を外します。最初の起動で
   設定アシスタントが開くので、名前、パスワード、コンピュータの名前、時間帯を決めます。
6. デスクトップが表示されたら、**Zac メニュー ▸ アップデートを取得** で最新版にして
   再起動します。

画面が表示されないときは、起動してロゴが出ている 3 秒の間に **Esc** を押して起動メニューを
開き、**safe graphics** を選びます。同じメニューの **Install with Debian's installer** は、
これまでの ISO と同じ Debian のインストーラで入れる方法です（ディスクの分け方を細かく
決めたい、ディスクを暗号化したい、というときはこちらです）。

MacBook など Intel プロセッサの Mac で、`wl` ドライバが必要な Broadcom の Wi-Fi を
積んでいるものには、`broadcom-sta-dkms` も自動で入ります。Mac 風のインストーラの
システムには `wl` ドライバが入っているので、インストール中も Wi-Fi を使えるはずですが、
実機ではまだ確かめていません。つながらないときは有線 LAN か USB テザリングを使って
ください（Debian のインストーラでは Wi-Fi は使えません）。

ISO の作り方は `scripts/build-netinst-ja.sh` と `iso-netinst/` にあります。

### B. Debian 13 にパッケージを入れる

[Debian 13 の netinst イメージ](https://www.debian.org/distrib/netinst)で、
「ソフトウェアの選択」の**デスクトップ環境のチェックを外して**インストールした
あと、[Releases の最新版](https://github.com/wainohito/Zac-OS-9-JA/releases/latest)
から `zacos9_…_amd64.deb`、`zacos9-session_…_amd64.deb`、
`zacos9-greeter_…_amd64.deb` の 3 つと、ファイアウォールの `whitegate_…_amd64.deb`、
通信量の表示の `olaireky_…_amd64.deb` を入れます（arm64 では `_amd64` を `_arm64` に
読みかえてください）（WhiteGate はインストールするとすぐに保護を始めます。SSH や共有は
初めは許可していないので、ZacOS ヘルプの「セキュリティと WhiteGate」を参照してください）。
改ざん検知の Inspectan は、コントロールパネル「セキュリティ」でオンにしたときに入ります。

```sh
sudo apt install curl
mkdir zacos9-ja && cd zacos9-ja
curl -s https://api.github.com/repos/wainohito/Zac-OS-9-JA/releases/latest \
  | grep -o 'https://[^"]*_amd64\.deb' | grep -v inspectan | xargs -n1 curl -LO
sudo apt install ./zacos9_*_amd64.deb ./zacos9-session_*_amd64.deb ./zacos9-greeter_*_amd64.deb ./whitegate_*_amd64.deb ./olaireky_*_amd64.deb
sudo reboot
```

`zacos9-greeter` は、greetd が Debian の初期設定（テキストのログイン）のままなら、
ZacOS のログイン画面を tty1 で起動するように設定します（元のファイルは
`/etc/greetd/config.toml.zacos9-orig` に残します）。すでに上流の ZacOS 9 が
入っている場合も、この手順で ZacOS 9 JA に置き換わります。

### インストールのあとで

- **日本語にする**（B で英語のまま入れた場合）：`sudo dpkg-reconfigure locales` で
  `ja_JP.UTF-8` を作って既定にし、ログインし直します。
- **キーボード配列**：ZacOS の中ではコントロールパネル ▸ キーボードで選びます。
  ログイン画面とテキストコンソールの配列は `/etc/default/keyboard` の `XKBLAYOUT`
  （`sudo dpkg-reconfigure keyboard-configuration`）で決まります。
- **クラシック Mac の実行（Old Dog）**：エミュレータ（SheepShaver と Basilisk II）は
  初めは入っていません。Old Dog がエミュレータを見つけられないときに、ZacOS 9 JA の
  リリースから入れるかを聞きます。
- **Windows のプログラム（Windows インストーラ）**：Wine は入っていないので、使うときは
  `sudo apt install wine` で入れてください。
- 詳しい使い方は、システムの中のヘルプメニュー ▸ ZacOS ヘルプ（日本語）の
  「日本語の入力と表示」にあります。

### アップデート

Zac メニュー ▸ アップデートを取得は、このリポジトリ（wainohito/Zac-OS-9-JA）の
リリースを確認します。上流の公式版で日本語化が上書きされることはありません。

### ソースからビルドして入れる

```sh
git clone https://github.com/wainohito/Zac-OS-9-JA.git
cd Zac-OS-9-JA
sudo apt build-dep ./            # debian/control が挙げるビルドとテストの依存
scripts/build-debs.sh            # build/packages/zacos9*.deb ができます
sudo apt install ./build/packages/zacos9_*_amd64.deb \
    ./build/packages/zacos9-session_*_amd64.deb ./build/packages/zacos9-greeter_*_amd64.deb
scripts/build-netinst-ja.sh      # インストール用 ISO（build/iso/）
```

## もっと知る

- [プロジェクトのサイト](https://chromasystemprofessional.com/zacos9/)（上流・英語）：スクリーンショット、テーマのデモ、ダウンロード
- [User guide](docs/user-guide.md)：サウンド、フルスクリーンのプログラム、Sniffer、ディスク、デスクトップのパターンと壁紙
- [Removable media](docs/removable-media.md)：CD／DVD、オーディオ CD、フロッピー／Zip、ディスクイメージ、自動再生
- [Themes and sound sets](docs/themes.md)：テーマインストーラが Mac OS 9 のシステムフォルダから読むもの
- [Software and updates](docs/appstore.md) と [Software Update](docs/updates.md)
- [Networking with Macs and Windows](docs/network.md) と [Mac disks](docs/mac-disks.md)
- [Hardware notes](docs/hardware.md)：Mac とその他の PC について
- [Security policy](SECURITY.md)：サポートするバージョンと非公開での報告
- [Privacy](PRIVACY.md)：ZacOS が決して送らないものと、行うすべての通信
- [Project status](PROJECT_STATUS.md)：いま動くものと次の予定
- システムの中では、ヘルプメニューの ZacOS ヘルプ

（`docs/` 以下の開発者向け文書は英語のままです。）

## ZacOS が生まれた理由（原作者より）

ZacOS は自分のために作りました。Mac OS 9 の使い心地が大好きで、あの落ち着いた
シンプルなデスクトップを、毎日使ういまの Linux で使いたかったのです。

暮らせるくらいに動くようになったとき、自分だけのものにしないことにしました。誰かの
コンピュータが少しでも心地よくなるなら、それがすべてです。無料で、ソースはすべてここに
あり、Apple のコード、フォント、アイコン、サウンドは含まれていません。

何かを売っているわけではなく、裏もありません。バグ報告、アイデア、貢献を歓迎します。
これをもとに違うものを作りたければ、GPL がそれを認めています。

## 謝辞

ZacOS 9 は一人のプロジェクトで、多くの人に助けられています。Felix Ding さんの
Hacker News への投稿でより多くの人に知られ、Liam Proven さんが The Register で
記事にしてくれました。Irontooth1、shiroankuroan、nanocodium、uityyy、Sad-Anon、
Sobserius、jploudre、Felix の各氏の報告が多くの修正につながりました。フォークし、
ダウンロードし、試してくれたすべての人に感謝します。（原作者より）

番号付きの完全な一覧は [THANKS.md](THANKS.md) にあります。

そして ZacOS 9 JA から、ZacOS 9 の作者に改めてお礼を申し上げます。素晴らしい
デスクトップをありがとうございます。

## ソースからのビルド

ZacOS 9 は C と C++（wlroots、Qt 6）で書かれ、Debian 13 上で Meson でビルドします。
[Contributing](CONTRIBUTING.md) にクローンからデスクトップの起動とテストの実行までの
手順が、[How ZacOS 9 fits together](ARCHITECTURE.md) にコードの全体像があります（英語）。

ZacOS 9 JA での変更に関する報告は、このリポジトリの
[Issues](https://github.com/wainohito/Zac-OS-9-JA/issues) へどうぞ。
ZacOS 9 そのものの問題は上流の
[Issues](https://github.com/chromasystemprofessional/Zac-OS-9/issues) へ。

## ライセンス

GPL-3.0-or-later（上流と同じ）。

ZacOS 9 は独立したプロジェクトで、Apple Inc. とは提携しておらず、承認や支援も
受けていません。Apple、Mac、Mac OS、Macintosh は Apple Inc. の商標です。Apple の
コード、ROM、フォント、アイコン、サウンドは含まれていません。すべての素材は独自の
ものか、自由なライセンスのものです。クラシック Mac のソフトウェアを動かすには、
ROM とシステムソフトウェアをご自身で用意してください。

ZacOS 9 JA は ZacOS 9 プロジェクトとも提携していません。
