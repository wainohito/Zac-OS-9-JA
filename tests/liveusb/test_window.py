#!/usr/bin/python3
"""The live USB's window (shell/liveusb) with macbook12-check, pactl, the
player and the installer faked: the results appear, a side's button plays
that side only and softly, the slider sets the volume, and Install only opens
the installer.

    test_window.py ZACOS9-WM ZACOS9-LIVE-USB VPTR
LIVEUSB_PNG=FILE keeps a picture of it.
"""
import array
import os
import subprocess
import sys
import tempfile
import time
import wave
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "disksetup"))
from stage import Stage, skip_unless_ready  # noqa: E402

skip_unless_ready()
compositor, program, vptr = (Path(a).resolve() for a in sys.argv[1:4])
FACE, GREEN = (0xDD, 0xDD, 0xDD), (0x00, 0x88, 0x00)
SOUND_Y = 82 + 11 * 19 + 10 + 18  # main.cpp
BTN_Y = SOUND_Y + 92 + 16


def wait(path, what):
    end = time.monotonic() + 10
    while time.monotonic() < end:
        if path.exists() and path.read_text().strip():
            return path.read_text()
        time.sleep(0.1)
    raise AssertionError(what)


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    where = root
    report = root / "macbook-MacBook10_1-20261229-0800.txt"
    report.write_text("report\n")
    scripts = {
        "check": f"""cat <<'E'
ZacOS 9 JA 動作確認  2026-12-29 08:00
機種: MacBook10,1 (12インチ 2017)   カーネル: 6.12

○ 内蔵キーボード
○ トラックパッド
○ Wi-Fi: 電波 10 件、disconnected
○ Bluetooth
○ スピーカーのドライバ: 音は耳で確かめてください
○ 画面の明るさ
○ 画面の描画 (GPU)
○ バッテリー: 残り 99%、Full、新品時の 70%、充放電 518 回、25℃
○ 内蔵SSD: 233.8G
× カメラ: Linux のドライバがない (Broadcom 1570)
― スリープ: s2idle [deep]（スリープして戻るか試してください）

くわしい記録: {where} の {report.name}
E""",
        "pactl": f"""case $1 in
subscribe) exec sleep 60 ;;
get-default-sink) echo alsa_output.pci-0000_00_1f.3.macbook-speaker ;;
get-sink-volume) echo "Volume: front-left: 52428 /  80% / -5.81 dB" ;;
get-sink-mute) echo "Mute: no" ;;
*) echo "$*" >>{root}/pactl.log ;;
esac""",
        "player": f'cp "$1" {root}/played.wav; echo "$1" >>{root}/player.log',
        "xdg-open": f'echo "$1" >>{root}/opened.log',
        "installer": f"echo opened >>{root}/installer.log",
    }
    for name, text in scripts.items():
        (root / name).write_text("#!/bin/sh\n" + text + "\n")
        (root / name).chmod(0o755)
    env = {"ZACOS9_LIVE_CHECK": str(root / "check"), "ZACOS9_PACTL": str(root / "pactl"),
           "ZACOS9_LIVE_PLAYER": str(root / "player"), "ZACOS9_LIVE_INSTALLER": str(root / "installer"),
           "ZACOS9_LIVE_MODEL": "MacBook10,1", "LANG": "ja_JP.UTF-8", "LC_ALL": "C.UTF-8",
           "PATH": f"{root}:{os.environ['PATH']}"}
    with Stage(compositor, [program], env, vptr) as stage:
        x, y, _, _ = stage.look(FACE)
        # look() wants more of a colour than the marks have.
        from PIL import Image
        end = time.monotonic() + 10
        while True:
            subprocess.run(["grim", stage.root / "shot.png"], env=stage.env, check=True)
            shot = Image.open(stage.root / "shot.png").convert("RGB")
            if sum(n for n, colour in shot.getcolors(1 << 20) if colour == GREEN) >= 9 * 60:
                break
            assert time.monotonic() < end, "the green marks"
            time.sleep(0.2)
        print("ok: what works has its green mark")
        # The window's own top-left: where the list's black frame starts,
        # less its place in the window.
        ox, oy = next((px - 16, py - 82) for py in range(y, shot.height) for px in range(x, shot.width - 488)
                      if all(shot.getpixel((px + d, py)) == (0, 0, 0) for d in range(0, 488, 8))
                      and shot.getpixel((px + 4, py + 2)) == (255, 255, 255))
        if os.environ.get("LIVEUSB_PNG"):
            time.sleep(1)
            subprocess.run(["grim", os.environ["LIVEUSB_PNG"]], env=stage.env, check=True)

        def click(dx, dy):
            stage.pointer("home", "move", ox + dx, oy + dy, "wait", 100, "click", "wait", 300)

        assert not (root / "player.log").exists(), "no sound by itself"
        click(16 + 14 + 29, SOUND_Y + 32)
        wait(root / "player.log", "Left plays")
        with wave.open(str(root / "played.wav")) as w:
            assert (w.getnchannels(), w.getframerate()) == (2, 48000)
            samples = array.array("h", w.readframes(w.getnframes()))
        left, right = max(samples[0::2]), max(map(abs, samples[1::2]))
        assert left > 200 and right == 0, f"the left side only: {left} {right}"
        assert left <= 0.25 * 32767 / 8 + 1, f"at 80% as soft as at 40%: {left}"
        print("ok: Left plays the left side only, softly")
        (root / "player.log").unlink()
        click(16 + 14 + 68 + 29, SOUND_Y + 32)
        wait(root / "player.log", "Right plays")
        with wave.open(str(root / "played.wav")) as w:
            samples = array.array("h", w.readframes(w.getnframes()))
        assert max(map(abs, samples[0::2])) == 0 and max(samples[1::2]) > 200, "the right side only"
        print("ok: and Right the right")
        click(16 + 290 + 60, SOUND_Y + 28)
        said = wait(root / "pactl.log", "the slider sets the volume")
        assert "set-sink-volume @DEFAULT_SINK@" in said, said
        print("ok: the slider sets the volume:", said.split()[-1])
        click(16 + 138 + 52, BTN_Y + 10)
        assert wait(root / "opened.log", "the report opens").strip() == str(report)
        print("ok: the report opens")
        assert not (root / "installer.log").exists()
        click(520 - 16 - 60, BTN_Y + 10)
        wait(root / "installer.log", "Install opens the installer")
        print("ok: Install opens the installer")
