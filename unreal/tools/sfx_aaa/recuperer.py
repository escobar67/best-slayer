#!/usr/bin/env python3
"""Récupère les banques CC0 d'OpenGameArt listées dans pages.txt (une fois ; les prises retenues sont ensuite dans le dépôt).

  python3 unreal/tools/sfx_aaa/recuperer.py <cache> [mot…]     cache = dossier hors du dépôt

Chaque page est relue : sans mention CC0, elle est refusée. Écrit <cache>/index.json (page, auteur, fichiers, sha256).
Les archives sont décompressées chacune dans son dossier vide ; seuls les fichiers audio sont gardés.
"""
import concurrent.futures as cf
import hashlib
import html
import json
import os
import re
import subprocess
import sys
import urllib.parse
import urllib.request
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
SITE = "https://opengameart.org"
SOUND = (".wav", ".ogg", ".flac", ".mp3", ".aif", ".aiff")
MAX = 180_000_000


def get(url, tries=3):
    for k in range(tries):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
            return urllib.request.urlopen(req, timeout=90).read(MAX)
        except Exception as e:
            err = e
    raise err


def one(slug, cache):
    out = os.path.join(cache, slug)
    page = get("{}/content/{}".format(SITE, slug)).decode("utf-8", "replace")
    if "publicdomain/zero" not in page and ">CC0<" not in page:
        return slug, {"refus": "pas CC0"}
    author = re.search(r'field-name-author-submitter.*?<a [^>]*>([^<]+)</a>', page, re.S)
    block = page.split("field-name-field-art-files", 1)[-1].split("field-name-", 1)[0]
    urls = sorted(set(html.unescape(u) for u in re.findall(r'href="(https://opengameart\.org/sites/default/files/[^"]+)"', block)))
    os.makedirs(out, exist_ok=True)
    files = []
    for url in urls:
        name = re.sub(r"[^\w.\-]", "_", urllib.parse.unquote(url.rsplit("/", 1)[-1]))
        low = name.lower()
        if not low.endswith(SOUND + (".zip", ".7z", ".rar", ".gz")):
            continue
        path = os.path.join(out, name)
        if not os.path.exists(path):
            with open(path, "wb") as h:
                h.write(get(url))
        with open(path, "rb") as h:
            files.append({"url": url, "sha256": hashlib.sha256(h.read()).hexdigest()})
        if low.endswith(".zip"):
            with zipfile.ZipFile(path) as z:
                for info in z.infolist():
                    base = re.sub(r"[^\w.\-]", "_", info.filename.replace("/", "__"))
                    if info.is_dir() or "__MACOSX" in info.filename or not base.lower().endswith(SOUND) or info.file_size > MAX:
                        continue
                    with open(os.path.join(out, base), "wb") as h:
                        h.write(z.read(info))
        elif low.endswith((".7z", ".rar", ".gz")):
            files[-1]["note"] = "archive non lue"
    return slug, {"auteur": author.group(1) if author else "?", "fichiers": files}


def main():
    cache, words = sys.argv[1], sys.argv[2:]
    with open(os.path.join(HERE, "pages.txt"), encoding="utf-8") as h:
        slugs = [s.strip() for s in h if s.strip() and (not words or any(w in s for w in words))]
    path = os.path.join(cache, "index.json")
    index = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
    with cf.ThreadPoolExecutor(6) as pool:
        jobs = {pool.submit(one, s, cache): s for s in slugs if "fichiers" not in index.get(s, {})}
        for job in cf.as_completed(jobs):
            try:
                slug, info = job.result()
            except Exception as e:
                slug, info = jobs[job], {"refus": str(e)[:120]}
            index[slug] = info
            with open(path, "w", encoding="utf-8") as h:
                json.dump(index, h, indent=1, ensure_ascii=False, sort_keys=True)


if __name__ == "__main__":
    main()
