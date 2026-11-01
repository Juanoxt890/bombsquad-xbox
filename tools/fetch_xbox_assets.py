#!/usr/bin/env python3
"""
Downloads all Windows/Xbox media assets for BombSquad (Ballistica) from efrocache.
Filters out Android (.ktx) and iOS (.pvr) assets, keeping all:
- Fonts (.fdata)
- Audio (.ogg)
- Textures (.dds, .png)
- 3D Models & Collisions (.bob, .cob)
- Data & Translations (.json)
"""

import os
import sys
import json
import time
import zlib
import urllib.request
from concurrent.futures import ThreadPoolExecutor, as_completed

def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    root_dir = os.path.dirname(script_dir)
    ballistica_dir = os.path.join(root_dir, 'submodules', 'ballistica')
    cachemap_path = os.path.join(ballistica_dir, '.efrocachemap')

    if not os.path.exists(cachemap_path):
        print(f"Error: {cachemap_path} no encontrado.")
        sys.exit(1)

    with open(cachemap_path, 'r', encoding='utf-8') as f:
        cachemap = json.load(f)

    # Filtrar solo assets de ba_data para Windows/Xbox
    targets = {}
    for path, md5 in cachemap.items():
        if path.startswith('build/assets/ba_data/'):
            # Ignorar texturas de móviles
            if path.endswith('.ktx') or path.endswith('.pvr'):
                continue
            targets[path] = md5

    total = len(targets)
    print(f"=== Descargador de Assets para Xbox ===")
    print(f"Total de recursos a verificar/descargar: {total}")

    def download_asset(item):
        rel_path, md5 = item
        dest_path = os.path.join(ballistica_dir, rel_path.replace('/', os.sep))
        
        # Si ya existe y no es efca, omitir descarga
        if os.path.exists(dest_path) and os.path.getsize(dest_path) > 0:
            try:
                with open(dest_path, 'rb') as f:
                    head = f.read(4)
                if head != b'efca':
                    return False, rel_path
                # Si existe pero es un contenedor efca comprimido, descomprimirlo
                with open(dest_path, 'rb') as f:
                    raw = f.read()
                metalen = raw[4]
                datac = raw[5 + metalen:]
                data = zlib.decompress(datac)
                with open(dest_path, 'wb') as f:
                    f.write(data)
                return True, rel_path
            except Exception:
                pass

        os.makedirs(os.path.dirname(dest_path), exist_ok=True)
        subpath = f"{md5[:2]}/{md5[2:4]}/{md5[4:]}"
        url = f"https://files.ballistica.net/cache/ba1/{subpath}"
        req = urllib.request.Request(url, headers={'User-Agent': 'BallisticaXbox'})

        retries = 3
        while retries > 0:
            try:
                with urllib.request.urlopen(req, timeout=15) as resp:
                    raw = resp.read()

                # Descomprimir contenedor efrocache efca si está comprimido
                if raw[:4] == b'efca' and len(raw) > 5:
                    metalen = raw[4]
                    datac = raw[5 + metalen:]
                    data = zlib.decompress(datac)
                else:
                    data = raw

                with open(dest_path, 'wb') as f:
                    f.write(data)
                return True, rel_path
            except Exception as e:
                retries -= 1
                if retries == 0:
                    raise RuntimeError(f"Fallo descargando {rel_path} desde {url}: {e}")
                time.sleep(1)

    t0 = time.time()
    downloaded = 0
    cached = 0

    with ThreadPoolExecutor(max_workers=24) as executor:
        futures = {executor.submit(download_asset, item): item for item in targets.items()}
        for i, future in enumerate(as_completed(futures), start=1):
            is_new, path = future.result()
            if is_new:
                downloaded += 1
            else:
                cached += 1
            if i % 200 == 0 or i == total:
                elapsed = time.time() - t0
                print(f"[{i}/{total}] Progreso... ({downloaded} descargados, {cached} en caché) en {elapsed:.1f}s")

    t1 = time.time()
    print(f"=== Descarga completada en {t1 - t0:.2f} segundos ===")
    print(f"Total descargados: {downloaded}, ya en caché: {cached}")

if __name__ == '__main__':
    main()
