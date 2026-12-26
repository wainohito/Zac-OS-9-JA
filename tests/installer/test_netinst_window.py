#!/usr/bin/python3
"""The installer on the network install ISO (ZacOS 9 JA), against stand-ins
for lsblk, zacos9-netinst and zacos9-install: Continue on Welcome stays there
while no Debian mirror answers, goes on once one does; the keyboard in use
reaches zacos9-install; and a failed install can be tried again.

    test_netinst_window.py ZACOS9-WM ZACOS9-INSTALLER VPTR
"""
import os
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "disksetup"))
from stage import GiB, Stage, skip_unless_ready  # noqa: E402

skip_unless_ready()
compositor, installer, vptr = (Path(a).resolve() for a in sys.argv[1:4])
FACE = (0xDD, 0xDD, 0xDD)  # the window, GRAY(0xD)
FAT = (0xFF, 0xCC, 0x66)  # the map's EFI System partition
MAP_TOP, INSTALL = 172, (424 + 40, 404 + 10)  # installer.cpp: the map's top, Install's middle


def wait_for(test, what):
    end = time.monotonic() + 15
    while time.monotonic() < end:
        if test():
            return
        time.sleep(0.2)
    raise AssertionError(what)


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    asked, online, runs = root / "asked", root / "online", root / "runs"
    (root / "bin").mkdir()
    (root / "conf").mkdir()
    programs = {
        root / "bin" / "lsblk": """#!/bin/sh
echo 'NAME="sdz" TYPE="disk" SIZE="128G" FSTYPE="" MODEL="Fake Disk 128" PKNAME="" LABEL=""'
""",
        root / "netinst": f"""#!/bin/sh
echo "$*" >>{asked}
[ -e {online} ] && echo http://mirror.example/debian
""",
        root / "install": f"""#!/bin/sh
case "$1" in --detect) exit 0 ;; --min-size) echo "min-size {20 * GiB}"; exit 0 ;; esac
echo "$*" >>{runs}
echo "progress 3 40 Downloading software..."
echo "error The software couldn't be installed"
exit 1
""",
    }
    for path, text in programs.items():
        path.write_text(text)
        path.chmod(0o755)
    keyboard = root / "keyboard"
    keyboard.write_text('XKBLAYOUT="us"\n')
    env = {"ZACOS9_INSTALL_HELPER": str(root / "install"), "ZACOS9_NETINST_HELPER": str(root / "netinst"),
           "ZACOS9_NETINST_DIR": str(root / "conf"), "ZACOS9_FIRMWARE_EFI": directory,
           "ZACOS9_KEYBOARD_DEFAULTS": str(keyboard),
           "PATH": f"{root / 'bin'}:{os.environ['PATH']}", "LANG": "en_US.UTF-8"}

    def count(path):
        return len(path.read_text().splitlines()) if path.exists() else 0

    with Stage(compositor, [installer], env, vptr) as stage:
        fx0, fy0, _, _ = stage.look(FACE)
        stage.pointer("home", "move", fx0 + 10, fy0 + 10, "click", "wait", 300)
        # (The first key of a new virtual keyboard is lost: Escape.)
        stage.pointer("key", "Escape", "wait", 300, "key", "Return", "wait", 1500, "key", "Return")
        wait_for(lambda: count(asked) == 1, "Continue checks the internet connection")
        time.sleep(1)
        # Still on Welcome: Continue again.
        online.touch()
        stage.pointer("key", "Return", "wait", 1500)
        assert count(asked) == 2, "Continue asks again"
        assert not runs.exists(), "nothing is installed yet"
        # Select: the disk, then Install.
        stage.pointer("key", "Down", "wait", 1000)
        fat = stage.look(FAT)
        button = (fat[0] - 1 - 16 + INSTALL[0], fat[1] - 1 - MAP_TOP + INSTALL[1])
        stage.pointer("home", "move", *button, "click")
        wait_for(lambda: count(runs) == 1, "Install starts zacos9-install")
        time.sleep(1)
        # It failed: Return is Try Again's, back to the disks; Install again.
        stage.pointer("key", "Return", "wait", 1500, "key", "Down", "wait", 1000)
        stage.look(FAT)
        stage.pointer("home", "move", *button, "click")
        wait_for(lambda: count(runs) == 2, "a failed install can be tried again")
    lines = runs.read_text().splitlines()

print("\n".join(lines))
for line in lines:
    # (The stand-in UDisks' drive has Windows on it: ZacOS goes beside it.)
    assert line.startswith("--locale en_US.UTF-8 --keyboard us --beside /dev/sdz Zacintosh HD "), line
print("ok: the installer checks the connection, passes the keyboard on, and can try again")
