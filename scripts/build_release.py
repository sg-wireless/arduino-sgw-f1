#!/usr/bin/env python3
"""
Builds a complete, single-URL Arduino IDE Boards Manager release for SG Wireless F1.

What this script does:
  1. Fetches Espressif's official package_esp32_index.json (stable 3.x core).
  2. Downloads Espressif's core archive and merges SG Wireless F1's:
       - boards.txt
       - variants/sgw3501_f1_starterkit/pins_arduino.h
       - tools/partitions/sgw_f1_16MB.csv
       - libraries/SGWireless_F1/
  3. Produces dist/sgw-f1-<version>.zip + computes SHA-256 & byte size.
  4. Writes a self-contained docs/package_sgw_index.json (embedding Espressif's
     matching tool download links so customers only need ONE Boards Manager URL!).

Usage:
  python3 scripts/build_release.py --version 1.0.0
  python3 scripts/build_release.py --version 1.0.0 --repo sg-wireless/arduino-sgw-f1
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import tempfile
import urllib.request
import zipfile
from pathlib import Path

ESPRESSIF_INDEX_URL = "https://espressif.github.io/arduino-esp32/package_esp32_index.json"
REPO_ROOT = Path(__file__).resolve().parent.parent


def fetch_json(url: str) -> dict:
    req = urllib.request.Request(url, headers={"User-Agent": "sgw-f1-arduino-builder/1.0"})
    with urllib.request.urlopen(req, timeout=60) as resp:
        return json.loads(resp.read().decode("utf-8"))


def download_file(url: str, dest: Path) -> None:
    print(f"Downloading {url} ...")
    req = urllib.request.Request(url, headers={"User-Agent": "sgw-f1-arduino-builder/1.0"})
    with urllib.request.urlopen(req, timeout=180) as resp, open(dest, "wb") as out:
        shutil.copyfileobj(resp, out)


def parse_semver(v: str):
    m = re.match(r"^(\d+)\.(\d+)\.(\d+)$", v.strip())
    return tuple(int(x) for x in m.groups()) if m else None


def pick_espressif_platform(index: dict, requested_ver: str | None) -> tuple[dict, list[dict]]:
    pkg = index["packages"][0]
    platforms = pkg["platforms"]
    tools = pkg["tools"]

    if requested_ver:
        for p in platforms:
            if p.get("version") == requested_ver:
                return p, tools
        raise RuntimeError(f"Requested arduino-esp32 version '{requested_ver}' not found.")

    stable_v3 = []
    for p in platforms:
        sv = parse_semver(p.get("version", ""))
        if sv and sv[0] == 3:
            stable_v3.append((sv, p))
    if not stable_v3:
        raise RuntimeError("No stable 3.x platform found in Espressif index.")
    stable_v3.sort(key=lambda item: item[0])
    return stable_v3[-1][1], tools


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def zip_directory(src_dir: Path, zip_path: Path) -> None:
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for root, dirs, files in os.walk(src_dir):
            dirs.sort()
            files.sort()
            for fname in files:
                fpath = Path(root) / fname
                arcname = fpath.relative_to(src_dir.parent)
                zf.write(fpath, arcname)


def main() -> None:
    ap = argparse.ArgumentParser(description="Build SG Wireless F1 Arduino Boards Manager release")
    ap.add_argument("--version", required=True, help="Release version, e.g. 1.0.0")
    ap.add_argument("--repo", default="sg-wireless/arduino-sgw-f1", help="GitHub owner/repo")
    ap.add_argument("--esp32-version", default=None, help="Optional pinned arduino-esp32 version (e.g. 3.1.1)")
    args = ap.parse_args()

    version = args.version.lstrip("v")
    tag = f"v{version}"
    dist_dir = REPO_ROOT / "dist"
    dist_dir.mkdir(parents=True, exist_ok=True)
    docs_dir = REPO_ROOT / "docs"
    docs_dir.mkdir(parents=True, exist_ok=True)

    print(f"Fetching Espressif Arduino-ESP32 index from {ESPRESSIF_INDEX_URL} ...")
    esp_index = fetch_json(ESPRESSIF_INDEX_URL)
    esp_plat, esp_tools = pick_espressif_platform(esp_index, args.esp32_version)
    esp_ver = esp_plat["version"]
    print(f"Using base Espressif arduino-esp32 core v{esp_ver}")

    with tempfile.TemporaryDirectory(prefix="sgw_f1_build_") as tmp:
        tmp_path = Path(tmp)
        esp_zip = tmp_path / esp_plat["archiveFileName"]
        download_file(esp_plat["url"], esp_zip)

        extract_dir = tmp_path / "extracted"
        with zipfile.ZipFile(esp_zip, "r") as zf:
            zf.extractall(extract_dir)

        top_dirs = [p for p in extract_dir.iterdir() if p.is_dir()]
        if len(top_dirs) != 1:
            raise RuntimeError(f"Unexpected archive layout inside {esp_zip.name}")
        base_core_dir = top_dirs[0]

        stage_dir = tmp_path / f"sgw-f1-{version}"
        shutil.move(str(base_core_dir), str(stage_dir))

        # 1. Replace boards.txt so Arduino IDE shows a clean SG Wireless F1 board menu
        shutil.copy2(REPO_ROOT / "boards.txt", stage_dir / "boards.txt")

        # 2. Update platform.txt display name & version
        plat_txt = stage_dir / "platform.txt"
        txt = plat_txt.read_text(encoding="utf-8")
        txt = re.sub(r"^name=.*$", "name=SG Wireless F1 Boards", txt, flags=re.MULTILINE)
        txt = re.sub(r"^version=.*$", f"version={version}", txt, flags=re.MULTILINE)
        plat_txt.write_text(txt, encoding="utf-8")

        # 3. Keep only SG Wireless F1 variant (plus esp32s3 fallback) to keep archive lean
        variants_dir = stage_dir / "variants"
        keep_variants = {"esp32s3"}
        for child in list(variants_dir.iterdir()):
            if child.is_dir() and child.name not in keep_variants:
                shutil.rmtree(child)
        shutil.copytree(
            REPO_ROOT / "variants" / "sgw3501_f1_starterkit",
            variants_dir / "sgw3501_f1_starterkit",
            dirs_exist_ok=True,
        )

        # 4. Add SG Wireless F1 16MB partition table
        shutil.copy2(
            REPO_ROOT / "tools" / "partitions" / "sgw_f1_16MB.csv",
            stage_dir / "tools" / "partitions" / "sgw_f1_16MB.csv",
        )

        # 5. Bundle SGWireless_F1 library directly into platform libraries/
        shutil.copytree(
            REPO_ROOT / "libraries" / "SGWireless_F1",
            stage_dir / "libraries" / "SGWireless_F1",
            dirs_exist_ok=True,
        )

        archive_name = f"sgw-f1-{version}.zip"
        out_zip = dist_dir / archive_name
        print(f"Packaging {out_zip} ...")
        zip_directory(stage_dir, out_zip)

    checksum = sha256_file(out_zip)
    size_bytes = out_zip.stat().st_size
    print(f"Built {archive_name}: {size_bytes:,} bytes | SHA-256: {checksum}")

    # Filter Espressif tools to ONLY ESP32-S3 tools (5x faster install in Arduino IDE!)
    s3_skip_prefixes = ("esp-rv32", "riscv32-", "esp32-libs", "esp32c", "esp32h", "esp32p", "esp32s2")
    filtered_deps = [
        d for d in esp_plat.get("toolsDependencies", [])
        if not d["name"].startswith(s3_skip_prefixes)
    ]
    needed_tools = {(d["name"], d["version"]) for d in filtered_deps}
    bundled_tool_defs = [
        t for t in esp_tools if (t.get("name"), t.get("version")) in needed_tools
    ]
    sgw_deps = [
        {
            "packager": "sgwireless" if d.get("packager") == "esp32" else d.get("packager"),
            "name": d["name"],
            "version": d["version"],
        }
        for d in filtered_deps
    ]

    download_url = f"https://github.com/{args.repo}/releases/download/{tag}/{archive_name}"
    new_platform = {
        "name": "SG Wireless F1 Boards",
        "architecture": "esp32",
        "version": version,
        "category": "Contributed",
        "url": download_url,
        "archiveFileName": archive_name,
        "checksum": f"SHA-256:{checksum}",
        "size": str(size_bytes),
        "boards": [
            {"name": "SG Wireless F1 Starter Kit (SGW3501)"}
        ],
        "toolsDependencies": sgw_deps,
    }

    index_path = docs_dir / "package_sgw_index.json"
    existing_platforms = []
    existing_tools = []
    if index_path.exists():
        try:
            old = json.loads(index_path.read_text(encoding="utf-8"))
            old_pkg = old["packages"][0]
            existing_platforms = [
                p for p in old_pkg.get("platforms", [])
                if p.get("version") != version and "REPLACE_AFTER_RELEASE" not in p.get("checksum", "")
            ]
            existing_tools = old_pkg.get("tools", [])
        except Exception:
            pass

    # Merge tool definitions without duplicates
    merged_tools_map = {(t["name"], t["version"]): t for t in existing_tools}
    for t in bundled_tool_defs:
        merged_tools_map[(t["name"], t["version"])] = t

    out_index = {
        "packages": [
            {
                "name": "sgwireless",
                "maintainer": "SG Wireless",
                "websiteURL": "https://sgwireless.com",
                "email": "support@sgwireless.com",
                "help": {
                    "online": f"https://github.com/{args.repo}"
                },
                "platforms": [new_platform] + existing_platforms,
                "tools": list(merged_tools_map.values()),
            }
        ]
    }

    index_path.write_text(json.dumps(out_index, indent=2) + "\n", encoding="utf-8")
    print(f"Updated {index_path}")
    print("\nNext steps:")
    print(f"  1. Upload dist/{archive_name} to GitHub Release tag '{tag}'")
    print("  2. Push docs/package_sgw_index.json to 'main' (GitHub Pages /docs)")


if __name__ == "__main__":
    main()
