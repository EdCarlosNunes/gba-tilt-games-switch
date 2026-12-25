"""
Baixador Automático de Capas GBA (estilo Nintendo Switch Online)
Uso: python baixar_capas.py <pasta_das_roms> [pasta_das_capas]
Se nenhuma pasta for informada, abre uma janela para escolher a pasta das ROMs.
"""

import os
import re
import sys
import urllib.parse
import requests
from pathlib import Path
import tkinter as tk
from tkinter import filedialog

LIBRETRO_BASE = "https://thumbnails.libretro.com/Nintendo%20-%20Game%20Boy%20Advance/Named_Boxarts/"
STEAMGRIDDB_API_KEY = "dfe07460786bc32c8d58f8a932b014e0"


def clean_name(stem: str) -> str:
    s = stem.replace("_", " ")
    s = re.sub(r"^\d+\s*-\s*", "", s)
    cleaned = re.sub(r"\([^)]*\)|\[[^\]]*\]", "", s)
    return " ".join(cleaned.split())


def download_cover(rom_path: Path, covers_dir: Path) -> bool:
    stem = rom_path.stem
    out_file = covers_dir / f"{stem}.png"
    if out_file.exists():
        print(f"[OK] Já existe: {out_file.name}")
        return True

    clean = clean_name(stem)
    candidates = [
        stem,
        f"{clean} (USA)",
        f"{clean} (USA, Europe)",
        f"{clean} (Europe)",
        clean,
    ]

    for name in candidates:
        url = LIBRETRO_BASE + urllib.parse.quote(name) + ".png"
        try:
            resp = requests.get(url, timeout=10)
            if resp.status_code == 200 and len(resp.content) > 1000:
                out_file.write_bytes(resp.content)
                print(f"[BAIXADA - Libretro] {out_file.name} <- {name}")
                return True
        except requests.RequestException:
            pass

    if STEAMGRIDDB_API_KEY and clean:
        headers = {"Authorization": f"Bearer {STEAMGRIDDB_API_KEY}"}
        try:
            sr = requests.get(
                f"https://www.steamgriddb.com/api/v2/search/autocomplete/{urllib.parse.quote(clean)}",
                headers=headers,
                timeout=10,
            )
            if sr.status_code == 200 and sr.json().get("data"):
                game_id = sr.json()["data"][0]["id"]
                gr = requests.get(
                    f"https://www.steamgriddb.com/api/v2/grids/game/{game_id}",
                    headers=headers,
                    timeout=10,
                )
                if gr.status_code == 200 and gr.json().get("data"):
                    img_url = gr.json()["data"][0]["url"]
                    img_resp = requests.get(img_url, timeout=10)
                    if img_resp.status_code == 200 and len(img_resp.content) > 1000:
                        out_file.write_bytes(img_resp.content)
                        print(f"[BAIXADA - API] {out_file.name} <- {clean}")
                        return True
        except requests.RequestException:
            pass

    print(f"[NÃO ENCONTRADA] {rom_path.name}")
    return False


def main():
    if len(sys.argv) >= 2:
        roms_dir = Path(sys.argv[1])
    else:
        root = tk.Tk()
        root.withdraw()
        selected = filedialog.askdirectory(title="Selecione a pasta onde estão suas ROMs (.gba)")
        if not selected:
            print("Nenhuma pasta selecionada.")
            return
        roms_dir = Path(selected)

    if len(sys.argv) >= 3:
        covers_dir = Path(sys.argv[2])
    else:
        covers_dir = roms_dir.parent / "covers"

    covers_dir.mkdir(parents=True, exist_ok=True)
    roms = sorted([p for p in roms_dir.rglob("*") if p.is_file() and p.suffix.lower() in (".gba", ".zip")])

    print(f"Pasta de ROMs:  {roms_dir}")
    print(f"Pasta de Capas: {covers_dir}")
    print(f"Encontradas {len(roms)} ROMs .gba\n")

    ok = 0
    for rom in roms:
        if download_cover(rom, covers_dir):
            ok += 1

    print(f"\nConcluído! {ok}/{len(roms)} capas disponíveis em: {covers_dir}")


if __name__ == "__main__":
    main()
