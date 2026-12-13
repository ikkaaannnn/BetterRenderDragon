#!/usr/bin/env python3
"""
Script auto-update Minecraft Bedrock Dedicated Server (BDS) ke versi terbaru.
"""

import os
import re
import shutil
import sys
import zipfile
from datetime import datetime
import urllib.request

BDS_PAGE_URL = "https://www.minecraft.net/en-us/download/server/bedrock"
SERVER_DIR = "bedrock-server"
IMPORTANT_FILES = ["server.properties", "allowlist.json", "permissions.json", "worlds"]

def main():
    print("[+] Memeriksa versi terbaru Minecraft Bedrock Dedicated Server...")
    req = urllib.request.Request(
        BDS_PAGE_URL,
        headers={"User-Agent": "Mozilla/5.0 (Windows NT 10.0; Win64; x64)"}
    )

    try:
        with urllib.request.urlopen(req) as resp:
            html = resp.read().decode('utf-8')
    except Exception as e:
        print(f"[-] Gagal mengakses halaman download: {e}")
        sys.exit(1)

    match = re.search(r'(https://[^"]+bin-win/bedrock-server-[^"]+\.zip)', html)
    if not match:
        print("[-] Link download BDS Windows tidak ditemukan.")
        sys.exit(1)

    download_url = match.group(1)
    file_name = os.path.basename(download_url)
    print(f"[+] Link ditemukan: {download_url}")

    temp_zip = os.path.join(os.environ.get("TEMP", "/tmp"), file_name)
    print(f"[+] Mengunduh {file_name}...")

    urllib.request.urlretrieve(download_url, temp_zip)

    if not os.path.exists(SERVER_DIR):
        os.makedirs(SERVER_DIR)

    # Backup data penting
    backup_dir = os.path.join(SERVER_DIR, f"_backup_{datetime.now().strftime('%Y%m%d_%H%M%S')}")
    has_backup = False

    for item in IMPORTANT_FILES:
        src = os.path.join(SERVER_DIR, item)
        if os.path.exists(src):
            if not has_backup:
                os.makedirs(backup_dir)
                has_backup = True
            dst = os.path.join(backup_dir, item)
            if os.path.isdir(src):
                shutil.copytree(src, dst)
            else:
                shutil.copy2(src, dst)
            print(f"[+] Backup disimpan: {item}")

    # Ekstrak zip update
    print("[+] Mengekstrak file update...")
    with zipfile.ZipFile(temp_zip, 'r') as zip_ref:
        zip_ref.extractall(SERVER_DIR)

    # Restore data penting dari backup
    if has_backup:
        for item in IMPORTANT_FILES:
            src = os.path.join(backup_dir, item)
            dst = os.path.join(SERVER_DIR, item)
            if os.path.exists(src):
                if os.path.isdir(src):
                    if os.path.exists(dst):
                        shutil.rmtree(dst)
                    shutil.copytree(src, dst)
                else:
                    shutil.copy2(src, dst)
        print("[+] File konfigurasi & dunia berhasil dipulihkan dari backup.")

    if os.path.exists(temp_zip):
        os.remove(temp_zip)

    print("[v] Minecraft Bedrock Server berhasil diupdate ke versi terbaru!")

if __name__ == "__main__":
    main()
