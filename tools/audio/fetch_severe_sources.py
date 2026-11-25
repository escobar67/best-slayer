"""Télécharge les prises de son de Sévère listées dans tools/audio/severe_sources.json.

Chaque fichier arrive dans son propre dossier de destination (hors du dépôt), sous le nom de sa clé, avec son
extension d'origine. Les fichiers déjà présents sont gardés. Observations seulement : le script affiche ce qu'il a
récupéré, il ne juge pas la qualité.

    python3 tools/audio/fetch_severe_sources.py ~/banques/severe
"""
import json, os, sys, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))


def main():
    if len(sys.argv) != 2:
        sys.exit("usage : fetch_severe_sources.py <dossier de destination>")
    dest = os.path.expanduser(sys.argv[1])
    os.makedirs(dest, exist_ok=True)
    with open(os.path.join(HERE, "severe_sources.json"), encoding="utf-8") as f:
        sources = json.load(f)["sources"]
    for key, s in sources.items():
        ext = os.path.splitext(s["url"])[1]
        out = os.path.join(dest, key + ext)
        if not os.path.exists(out):
            with urllib.request.urlopen(s["url"], timeout=120) as r:
                data = r.read()
            if data.startswith(b"version https://git-lfs"):
                sys.exit("%s : l'adresse donne un pointeur Git LFS, utiliser media.githubusercontent.com" % key)
            with open(out, "wb") as f:
                f.write(data)
        print("%-20s %8d octets  %s — %s (%s)" % (key, os.path.getsize(out), s["oeuvre"], s["auteur"], s["licence"]))


if __name__ == "__main__":
    main()
