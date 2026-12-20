#!/usr/bin/env python3
"""Download licensed Dirt Town Workshop content separately; stage mods for GGhuB.

Run download as a dedicated, unprivileged SteamCMD user, never inside a tenant
game container. Authenticate SteamCMD interactively first, using an account
that legitimately has access. No passwords, Steam Guard codes or tokens here.
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import tempfile
import time
import tomllib

APP = "5275590"
MAX_BYTES = 256 * 1024 * 1024
MAX_ITEMS = 64


def item_ids(value):
    values = value.split(",") if isinstance(value, str) else value
    result = []
    for raw in values:
        value = raw.strip()
        if not re.fullmatch(r"[1-9][0-9]{0,19}", value) or int(value) >= 2**64:
            raise ValueError("Workshop IDs must be positive decimal uint64 values")
        if value not in result:
            result.append(value)
    if not result or len(result) > MAX_ITEMS:
        raise ValueError(f"Specify 1..{MAX_ITEMS} Workshop IDs")
    return result


def reject_links(path):
    for component in (path, *path.parents):
        if component.is_symlink() or getattr(component, "is_junction", lambda: False)():
            raise ValueError(f"Symbolic link or junction not allowed: {component}")


def inspect_mod(path):
    reject_links(path)
    if not path.is_dir() or not (path / "mod.toml").is_file():
        raise ValueError(f"Expected a mod.toml directly in {path}")
    total = 0
    digest = hashlib.sha256()
    for entry in sorted(path.rglob("*")):
        reject_links(entry)
        mode = entry.lstat().st_mode
        if stat.S_ISDIR(mode):
            continue
        if not stat.S_ISREG(mode):
            raise ValueError(f"Unsupported file: {entry}")
        total += entry.stat().st_size
        if total > MAX_BYTES:
            raise ValueError(f"Mod exceeds {MAX_BYTES} bytes: {path.name}")
        digest.update(entry.relative_to(path).as_posix().encode("utf-8") + b"\0")
        digest.update(entry.stat().st_size.to_bytes(8, "big"))
        with entry.open("rb") as f:
            for block in iter(lambda: f.read(1024 * 1024), b""):
                digest.update(block)
    tomllib.loads((path / "mod.toml").read_text(encoding="utf-8-sig"))
    return digest.hexdigest()


def sync_mods(source, target, backups, ids):
    source, target, backups = map(Path, (source, target, backups))
    for path in (source, target, backups):
        reject_links(path)
    ids = item_ids(ids)
    # Validate the entire requested set before altering any installed mods.
    hashes = {item: inspect_mod(source / item) for item in ids}
    target.mkdir(parents=True, exist_ok=True)
    backups.mkdir(parents=True, exist_ok=True)
    for item in ids:
        dest = target / item
        reject_links(dest)
        if dest.exists() and not dest.is_dir():
            raise ValueError(f"Refusing to overwrite non-directory {dest}")
        if dest.exists() and inspect_mod(dest) == hashes[item]:
            print(f"[Workshop] {item}: unchanged", flush=True)
            continue
        with tempfile.TemporaryDirectory(prefix="stage-", dir=backups) as tmp:
            staged = Path(tmp) / item
            shutil.copytree(source / item, staged)
            if inspect_mod(staged) != hashes[item]:
                raise ValueError(f"Source changed during copy: {item}")
            old = None
            if dest.exists():
                old = backups / f"{item}-{time.time_ns()}"
                dest.rename(old)
            try:
                staged.rename(dest)
            except OSError:
                if old is not None:
                    old.rename(dest)
                raise
            print(f"[Workshop] {item}: installed" + (f"; previous copy in {old}" if old else ""), flush=True)


def native_mods(game, steam_id):
    if not re.fullmatch(r"[1-9][0-9]{16}", steam_id):
        raise ValueError("DT_WORKSHOP_SERVER_ID must be the persistent 17-digit game-server Steam ID")
    number = int(steam_id)
    if ((number >> 52) & 15) != 3 or not (number & 0xFFFFFFFF):
        raise ValueError("Workshop installation requires a persistent GameServer Steam ID")
    return Path(game) / "serverdata-native" / "Dirt Town" / str(number & 0xFFFFFFFF) / "mods"


def install_cached(root, steam_id, ids):
    root = Path(root)
    target = native_mods(root / "game", steam_id)
    sync_mods(root / "workshop-cache", target, target.parent / "mod-backups", ids)


def download(args):
    steamcmd = Path(args.steamcmd).expanduser().absolute()
    if not steamcmd.is_file():
        raise ValueError(f"SteamCMD not found: {steamcmd}")
    if not re.fullmatch(r"[A-Za-z0-9_]{1,64}", args.account):
        raise ValueError("Provide a Steam account login name, not a password or token")
    ids = item_ids(args.ids)
    content = Path(args.content_dir).expanduser() if args.content_dir else steamcmd.parent / "steamapps" / "workshop" / "content" / APP
    for item in ids:
        cmd = [str(steamcmd), "+@ShutdownOnFailedCommand", "1", "+@NoPromptForPassword", "1",
               "+login", args.account, "+workshop_download_item", APP, item, "+quit"]
        # SteamCMD can return 0 after a failed workshop download. Require its
        # explicit per-item success message; do not silently export stale files.
        result = subprocess.run(cmd, cwd=steamcmd.parent, stdin=subprocess.DEVNULL,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, errors="replace", timeout=900)
        if result.returncode or not re.search(rf"Success\.\s+Downloaded item\s+{item}\b", result.stdout, re.I):
            for line in result.stdout.splitlines():
                if re.search(r"\b(error|fail(?:ed|ure)?|denied|timeout)\b", line, re.I):
                    print(line)
            raise ValueError(f"SteamCMD did not confirm download of {item}. Check access and interactive login; no stale export.")
        print(f"[Workshop] SteamCMD confirmed {item}", flush=True)
        inspect_mod(content / item)
    output = Path(args.output).expanduser().absolute()
    sync_mods(content, output, output.parent / (output.name + "-backups"), ids)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    d = sub.add_parser("download", help="Download using an authenticated private SteamCMD profile")
    d.add_argument("--steamcmd", required=True)
    d.add_argument("--account", required=True)
    d.add_argument("--content-dir", help="SteamCMD workshop/content/5275590 directory if non-default")
    d.add_argument("--output", required=True, help="Credential-free export containing item ID folders")
    d.add_argument("ids", nargs="+")
    i = sub.add_parser("install", help="Install cached mods with the game stopped")
    i.add_argument("--root", required=True, help="Game instance root, e.g. /home/container")
    i.add_argument("--steam-id", required=True)
    i.add_argument("ids", nargs="+")
    args = parser.parse_args()
    if hasattr(os, "geteuid") and os.geteuid() == 0:
        parser.error("Run unprivileged, never as root")
    try:
        if args.action == "download":
            download(args)
        else:
            install_cached(args.root, args.steam_id, args.ids)
    except (ValueError, OSError, subprocess.SubprocessError) as exc:
        parser.exit(1, f"[Workshop] ERROR: {exc}\n")


if __name__ == "__main__":
    main()
