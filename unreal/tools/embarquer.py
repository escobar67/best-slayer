"""Prépare les fichiers que le jeu empaqueté lit tels quels (liste : embarque.json).

  python embarquer.py                      copie vers unreal/BestSlayer/Content/Embarque et écrit le manifeste
  python embarquer.py --nettoyer           efface ce dossier (il ne sert qu'à l'empaquetage, jamais dans le dépôt)
  python embarquer.py --verifier DOSSIER   compare un jeu empaqueté à son manifeste (rien ne manque, rien d'interdit)
  python embarquer.py --annexes DOSSIER    pose à côté du jeu les licences, les crédits et le mode d'emploi du testeur
  python embarquer.py --sortie DOSSIER --sans-contenu   essai au cloud, sans les assets importés sur le PC

Sans paquet à installer : tourne avec le Python livré avec Unreal (Engine/Binaries/ThirdParty/Python3/Win64/python.exe).
Le manifeste nomme chaque fichier avec sa taille et chaque asset Unreal attendu : le jeu le relit à son lancement
(Data/BSBundleGuard) et dit ce qui manque. Code de retour 1 dès qu'un fichier ou un asset nommé par le code ou les données est absent.
"""
import argparse
import datetime
import fnmatch
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
REPO = TOOLS.parent.parent
PROJECT = REPO / "unreal/BestSlayer"
SOURCE = PROJECT / "Source/BestSlayer"
GAME = "/Game/BestSlayer/"
MANIFEST = "embarque_manifeste.json"


def config():
    return json.loads((TOOLS / "embarque.json").read_text(encoding="utf-8"))


def base_of(root):
    return REPO / "assets" if root == "assets" else PROJECT


def never(cfg, rel):
    return any(fnmatch.fnmatch("/" + rel, p) or fnmatch.fnmatch(rel, p) for p in cfg["jamais"])


def files(cfg, on_pc):
    """[(« assets/ui/x.png », fichier source, vital)] ; une règle sans aucun fichier est une erreur."""
    out, errors = {}, []
    for rule in cfg["fichiers"]:
        base = base_of(rule["racine"])
        for pattern in rule["motifs"]:
            found = [p for p in base.glob(pattern) if p.is_file() and not never(cfg, p.relative_to(base).as_posix())]
            if not found and not rule.get("peut_etre_vide") and (on_pc or not rule.get("sur_pc")):
                errors.append(f"rien pour « {rule['racine']}/{pattern} » ({rule['pour']})")
            for p in found:
                key = f"{rule['racine']}/{p.relative_to(base).as_posix()}"
                out[key] = (p, out.get(key, (None, False))[1] or bool(rule.get("vital")))
    return [(k, v[0], v[1]) for k, v in sorted(out.items())], errors


def strip_comments(text):
    """Retire les commentaires C++ sans toucher aux textes (« http://… », « res://… »)."""
    return re.sub(r'"(?:\\.|[^"\\\n])*"|//[^\n]*|/\*.*?\*/', lambda m: m.group(0) if m.group(0)[0] == '"' else
                  "\n" * m.group(0).count("\n"), text, flags=re.S)


def is_test(path):
    return "/Tests/" in path.as_posix() or re.search(r"Test(Data|Kit)?\.(cpp|h)$|TestMacros\.h$|FanalFile\.h$", path.name) is not None


def sources():
    """Code du jeu, sans les tests : [(chemin relatif, texte sans commentaires)]."""
    for path in sorted(SOURCE.rglob("*")):
        if path.suffix in (".cpp", ".h") and not is_test(path.relative_to(SOURCE.parent)):
            yield path.relative_to(SOURCE).as_posix(), strip_comments(path.read_text(encoding="utf-8"))


def load(path):
    return json.loads(path.read_text(encoding="utf-8"))


def required_packages(cfg):
    """{asset attendu: (vital, où il est nommé)} ; « A|B » : l'un des deux suffit."""
    need = {}

    def want(name, vital, where):
        old = need.get(name)
        need[name] = (vital or (old[0] if old else False), old[1] if old else where)

    for m in cfg["cartes"]:
        want(m, True, "embarque.json > cartes")
    for path, text in sources():
        for name in re.findall(r'TEXT\("(/(?:Game|Engine)/[A-Za-z0-9_/]+)\.[A-Za-z0-9_]+"\)', text):
            want(name, "/Materials/Play/" in name, path)

    def models(value, where):
        if isinstance(value, dict):
            for v in value.values():
                models(v, where)
        elif isinstance(value, list):
            for v in value:
                models(v, where)
        elif isinstance(value, str) and re.fullmatch(r"res://assets/models/(?!pvp/)[^ ]+\.glb", value) and "/props/" in value:
            rel = value[len("res://assets/models/"):-len(".glb")]
            want(f"{GAME}Models/{rel}/SM_{rel.split('/')[-1]}", False, where)
        elif isinstance(value, str) and re.fullmatch(r"/Game/[A-Za-z0-9_/]+(\.[A-Za-z0-9_]+)?", value):
            want(value.split(".")[0], "/Materials/Play/" in value, where)

    show = load(PROJECT / "Data/presentation.json")
    for key, entry in show["models"].items():
        rel = entry["path"]
        name, tag = rel.split("/")[-1], entry["tag"]
        folder = f"{GAME}Models/{rel}"
        for part in entry.get("parts", []):
            want(f"{folder}/SM_{part}", False, f"presentation.json > {key}")
        if not entry.get("parts"):
            is_prop = "/props/" in rel
            want(f"{folder}/SK_{tag}" + (f"|{folder}/SM_{tag}|{folder}/SM_{name}" if is_prop else ""), not is_prop, f"presentation.json > {key}")
    models(show, "presentation.json")
    models(load(PROJECT / "Data/match_models.json"), "match_models.json")

    def sounds(value, known, where):
        if isinstance(value, dict):
            for v in value.values():
                sounds(v, known, where)
        elif isinstance(value, list):
            for v in value:
                sounds(v, known, where)
        elif isinstance(value, str) and re.sub(r"\.(wav|ogg|mp3)$", "", value) in known:
            stem = re.sub(r"\.(wav|ogg|mp3)$", "", value)
            want(f"{GAME}Audio/{known[stem]}/{stem}", False, where)
        elif isinstance(value, str) and re.fullmatch(r"[a-z0-9_]+\.(wav|ogg|mp3)", value):
            want(f"{GAME}Audio/sfx/{value.rsplit('.', 1)[0]}", False, where + ", sans fichier source dans le dépôt")

    known = {}
    for root in (REPO / "assets/audio", PROJECT / "Audio"):
        for folder in ("sfx", "music"):
            for p in (root / folder).glob("*.*"):
                if p.suffix in (".wav", ".ogg", ".mp3"):
                    known[p.stem] = folder
    for name, folder in known.items():
        if folder == "music":
            want(f"{GAME}Audio/music/{name}", False, "assets/audio/music")
    sounds(load(REPO / "assets/data/audio.json"), known, "audio.json")
    sounds(load(PROJECT / "Data/audio_cues.json"), known, "audio_cues.json")
    return need


def present_packages():
    """Assets importés sur ce PC que le jeu charge par leur nom ; les restes de l'import, propres à l'éditeur, n'y sont pas."""
    content = PROJECT / "Content"
    out = set()
    for p in (content / "BestSlayer").rglob("*"):
        if p.suffix in (".uasset", ".umap") and (re.match(r"(SK|SM|MI|M|L|T_Flip)_", p.stem) or p.parent.name in ("Animations", "sfx", "music")):
            out.add("/Game/" + p.relative_to(content).with_suffix("").as_posix())
    return out


def settle(need, present):
    """Noms uniques et présents ; ce qui manque sort en clair."""
    names, missing = {}, []
    for name, (vital, where) in need.items():
        options = name.split("|")
        found = [o for o in options if o in present or o.startswith("/Engine/")]
        if not found:
            missing.append(f"{'VITAL ' if vital else ''}{options[0]}  ({where})")
        for f in found:
            names[f] = names.get(f, False) or vital
    for name in present:
        names.setdefault(name, "/Models/" in name and "/props/" not in name or "/Maps/" in name)
    return names, missing


def build(out, with_content):
    cfg = config()
    listed, errors = files(cfg, with_content)
    if out.exists():
        shutil.rmtree(out)
    rows, total = [], 0
    for key, src, vital in listed:
        dst = out / key
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, dst)
        size = src.stat().st_size
        total += size
        rows.append({"chemin": key, "octets": size, "vital": vital})
    packages, missing = {}, []
    if with_content:
        packages, missing = settle(required_packages(cfg), present_packages())
        show = load(PROJECT / "Data/presentation.json")
        for key, entry in show["models"].items():
            side = entry.get("clips_sidecar")
            if side and not (PROJECT / side).is_file():
                errors.append(f"{side} absent ({key}) : lancer unreal/tools/prepare-models.ps1")
    commit = subprocess.run(["git", "-C", str(REPO), "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
    manifest = {"version": 1, "commit": commit, "octets": total, "fichiers": rows,
                "paquets": [{"chemin": n, "vital": bool(v)} for n, v in sorted(packages.items())]}
    (out / MANIFEST).write_text(json.dumps(manifest, ensure_ascii=False, indent=1), encoding="utf-8")
    return manifest, errors, missing


def verify(game):
    """Relit le jeu empaqueté comme le fera le testeur : chaque fichier promis, à sa taille ; aucun fichier interdit."""
    cfg = config()
    bundles = list(game.rglob(MANIFEST))
    if len(bundles) != 1:
        return [f"{len(bundles)} manifeste(s) sous {game}, un seul attendu : Content/{cfg['dossier']} n'est pas parti avec le jeu"]
    root, manifest = bundles[0].parent, load(bundles[0])
    out = []
    for f in manifest["fichiers"]:
        p = root / f["chemin"]
        if not p.is_file():
            out.append(f"{f['chemin']} absent du jeu empaqueté")
        elif p.stat().st_size != f["octets"]:
            out.append(f"{f['chemin']} : {p.stat().st_size} octets au lieu de {f['octets']}")
    for p in game.rglob("*"):
        if p.is_file() and never(cfg, p.relative_to(game).as_posix()):
            out.append(f"{p.relative_to(game).as_posix()} ne doit jamais partir")
    if not list(game.rglob("*.utoc")) and not list(game.rglob("*.pak")):
        out.append("aucun .utoc ni .pak : les assets Unreal ne sont pas là")
    return out


def notices(out):
    """« Licences et crédits/ » et « LISEZ-MOI.txt », lisibles sans ouvrir le jeu."""
    cfg = config()
    folder = out / "Licences et crédits"
    n = 0
    for key, src, _ in files(cfg, False)[0]:
        if src.suffix not in (".txt", ".md"):
            continue
        folder.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, folder / re.sub(r"^(assets|projet)/", "", key).replace("/", " - "))
        n += 1
    credits = load(REPO / "assets/ui/credits.json")
    lines = ["BEST SLAYER : CRÉDITS", ""]
    for section in credits["sections"]:
        lines += [section["title"].upper()]
        for e in section["entries"]:
            lines += ["- " + ", ".join(str(e[k]) for k in ("name", "author", "role", "license", "url") if e.get(k))]
            lines += [f"  {e['notice']}"] if e.get("notice") else []
        lines += [""]
    lines += ["MOTEUR", "Best Slayer uses the Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of "
              "America and elsewhere.", f"Unreal® Engine, Copyright 1998 – {datetime.date.today().year}, Epic Games, Inc. All rights reserved.", ""]
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "CRÉDITS.txt").write_text("\n".join(lines), encoding="utf-8-sig", newline="\r\n")
    (out / "LISEZ-MOI.txt").write_text(README, encoding="utf-8-sig", newline="\r\n")
    return n + 2


README = """BEST SLAYER, version d'essai

JOUER
1. Décompresse toute l'archive dans un dossier (pas seulement le .exe).
2. Lance BestSlayer.exe. Windows peut dire « Windows a protégé votre ordinateur » : le jeu n'est pas encore signé.
   Clique sur « Informations complémentaires », puis « Exécuter quand même ».
3. S'il manque un composant de Windows, le jeu propose de l'installer. Accepte, puis relance.
Au premier lancement, le jeu mesure ta machine et choisit ses réglages. Tu peux tout changer dans Options > Vidéo.

IL TE FAUT
Windows 10 ou 11 en 64 bits et une carte graphique DirectX 12 à jour (modèle de shader 6). Une manette marche aussi.

SI ÇA NE MARCHE PAS
- Un message te dit que des fichiers manquent : décompresse de nouveau l'archive entière.
- Le jeu rame : Options > Vidéo > Qualité, puis Résolution interne.
- Le jeu se ferme tout seul : envoie le dossier %LOCALAPPDATA%\\BestSlayer\\Saved à la personne qui t'a donné le jeu.

À part ce composant de Windows, rien n'est installé : pour tout enlever, efface ce dossier et %LOCALAPPDATA%\\BestSlayer.
"""


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser()
    ap.add_argument("--sortie", type=Path, default=PROJECT / "Content" / config()["dossier"])
    ap.add_argument("--sans-contenu", action="store_true")
    ap.add_argument("--nettoyer", action="store_true")
    ap.add_argument("--verifier", type=Path)
    ap.add_argument("--annexes", type=Path)
    a = ap.parse_args()
    if a.verifier:
        bad = verify(a.verifier)
        for b in bad:
            print(f"ERREUR {b}")
        print("Contenu du jeu empaqueté conforme au manifeste" if not bad else f"{len(bad)} écart(s)")
        return 1 if bad else 0
    if a.annexes:
        print(f"{notices(a.annexes)} fichiers de licences, crédits et mode d'emploi")
        return 0
    if a.nettoyer:
        shutil.rmtree(a.sortie, ignore_errors=True)
        return 0
    manifest, errors, missing = build(a.sortie, not a.sans_contenu)
    print(f"{len(manifest['fichiers'])} fichiers embarqués ({manifest['octets'] / 1e6:.1f} Mo), {len(manifest['paquets'])} assets attendus")
    for e in errors:
        print(f"ERREUR {e}")
    for m in missing:
        print(f"ABSENT {m}")
    return 1 if errors or any(m.startswith("VITAL") for m in missing) else 0


if __name__ == "__main__":
    sys.exit(main())
