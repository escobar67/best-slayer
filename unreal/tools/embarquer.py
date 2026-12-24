"""Prépare les fichiers que le jeu empaqueté lit tels quels (liste : embarque.json).

  python embarquer.py                      copie vers unreal/BestSlayer/Content/Embarque et écrit le manifeste
  python embarquer.py --nettoyer           efface ce dossier (il ne sert qu'à l'empaquetage, jamais dans le dépôt)
  python embarquer.py --sortie DOSSIER --sans-contenu   essai au cloud, sans les assets importés sur le PC

Sans paquet à installer : tourne avec le Python livré avec Unreal (Engine/Binaries/ThirdParty/Python3/Win64/python.exe).
Le manifeste nomme chaque fichier avec sa taille et chaque asset Unreal attendu : le jeu le relit à son lancement
(Data/BSBundleGuard) et dit ce qui manque. Code de retour 1 dès qu'un fichier ou un asset nommé par le code ou les données est absent.
"""
import argparse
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
        for name in re.findall(r'TEXT\("(/Game/[A-Za-z0-9_/]+)\.[A-Za-z0-9_]+"\)', text):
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
        found = [o for o in options if o in present]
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


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser()
    ap.add_argument("--sortie", type=Path, default=PROJECT / "Content" / config()["dossier"])
    ap.add_argument("--sans-contenu", action="store_true")
    ap.add_argument("--nettoyer", action="store_true")
    a = ap.parse_args()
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
