"""Contrôle au cloud : tout ce que le jeu lit ou charge par son nom part avec lui.

  python3 unreal/tools/check_embarque.py             contrôle le dépôt (code de retour 1 au moindre écart)
  python3 unreal/tools/check_embarque.py --autotest  vérifie que le contrôle attrape les oublis connus

Refuse : un chemin bâti hors de BSGamePaths, un fichier lu que embarque.json n'embarque pas ou qui n'existe pas, un nouveau
lecteur de fichiers inconnu, un asset chargé par son nom hors des dossiers cuits, un écart entre embarque.json et DefaultGame.ini,
une image en niveaux de gris (le moteur la garde sur un canal : elle s'affiche en rouge).
"""
import re
import sys
import tempfile
from pathlib import Path

import embarquer

READERS = r"FFileHelper::LoadFileTo|\bReadWhole\(|FStandaloneCompositeFont>?\(|ImportFileAsTexture2D|CreateFileReader\(|->OpenRead\(|\.OpenRead\(|OpenAsync(?:Read|\()|FileManager::Get\(\)\.(?:Find|Iterate)"
OUTSIDE = r"FPaths::(?:ProjectDir|ProjectContentDir|EngineDir|EngineContentDir|RootDir|LaunchDir|GameSourceDir|ProjectConfigDir)\(\)"
HOME = "Private/Data/BSGamePaths.cpp"


def argument(text, start):
    """Texte entre la parenthèse ouverte en `start` et sa fermeture."""
    depth, i, quoted = 0, start, False
    while i < len(text):
        c = text[i]
        if quoted:
            if c == "\\":
                i += 1
            elif c == '"':
                quoted = False
        elif c == '"':
            quoted = True
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return text[start + 1:i].strip()
        i += 1
    return text[start + 1:]


def check_code(cfg, code, packed):
    """`packed` : chemins embarqués (« assets/… », « projet/… »). Rend la liste des écarts."""
    out = []
    computed = cfg["chemins_calcules"]
    images = {k[len("assets/ui/"):] for k in packed if k.startswith("assets/ui/")}

    def need(path, key, line):
        if "%" in key:
            shape = re.compile(re.sub(r"%[a-z]", "[^/]+", re.escape(key).replace(r"\%", "%")))
            ok = any(shape.fullmatch(k) for k in packed)
        else:
            ok = key in packed
        if not ok:
            out.append(f"{path}:{line} lit « {key} », qui ne part pas avec le jeu (embarque.json > fichiers)")

    for path, text in code:
        line = lambda pos: text.count("\n", 0, pos) + 1
        if path != HOME:
            for m in re.finditer(OUTSIDE, text):
                out.append(f"{path}:{line(m.start())} {m.group(0)} : passer par BSGamePaths, sinon le jeu empaqueté ne trouve pas le fichier")
            for m in re.finditer(r'TEXT\("(\.\.(?:/[^"]*)?)"\)', text):
                # BSGamePaths::UiImage ramène ces dossiers d'images au jeu empaqueté ; un fichier nommé en entier doit y être
                own = re.match(r"\.\./\.\./unreal/BestSlayer/(Data/(?:forge|cards|fonds|heros|lieux|matieres|portraits)/)(.*)", m.group(1))
                if own:
                    if "." in own.group(2):
                        need(path, "projet/" + own.group(1) + own.group(2), line(m.start()))
                else:
                    out.append(f"{path}:{line(m.start())} chemin « {m.group(1)} » qui remonte : passer par BSGamePaths::Asset")
        if re.search(READERS, text) and path not in cfg["lecteurs"]:
            out.append(f"{path}:{line(re.search(READERS, text).start())} nouvelle lecture de fichier : vérifier d'où vient le chemin, puis l'inscrire dans embarque.json > lecteurs")
        for m in re.finditer(r"BSGamePaths::(Asset|Project|UiImage)\(|(?<=[ (:])()(?:Project|Asset)\((?=Relative|FString\(TEXT\(\"ui/)", text):
            arg = argument(text, m.end() - 1)
            if path == HOME and arg.startswith("const FString&"):
                continue
            fixed = re.fullmatch(r'TEXT\("([^"]*)"\)', arg)
            kind = m.group(1)
            if fixed:
                key = {"Asset": "assets/", "Project": "projet/", "UiImage": "assets/ui/"}[kind] + fixed.group(1)
                if not re.search(r"\.[a-z0-9]+$", key):
                    if not any(k.startswith(key + "/") for k in packed) and key != "projet/Data/reglages":
                        out.append(f"{path}:{line(m.start())} dossier « {key} » vide dans le jeu empaqueté")
                else:
                    need(path, key, line(m.start()))
            elif arg not in computed:
                out.append(f"{path}:{line(m.start())} chemin calculé « {arg} » inconnu : l'inscrire dans embarque.json > chemins_calcules avec son motif")
        for m in re.finditer(r'(?:LoadDataFile|ReadJsonFile|LoadFile)\([^;]*?TEXT\("([a-z0-9_/%]+\.json)"\)', text):
            if "BSGamePaths::" not in m.group(0):
                need(path, "assets/data/" + m.group(1), line(m.start()))
        for m in re.finditer(r'TEXT\("((?:astral|cards|v3|roster|maps|icons|heroes|pvp|hub)/[A-Za-z0-9_/%.]+\.(?:png|jpg))"\)', text):
            if "%" in m.group(1):
                need(path, "assets/ui/" + m.group(1), line(m.start()))
            elif m.group(1) not in images:
                out.append(f"{path}:{line(m.start())} image d'écran « {m.group(1)} » absente du jeu empaqueté")
        for m in re.finditer(r'TEXT\("(/(?:Game|Engine)/[A-Za-z0-9_/%]+)', text):
            if not any(m.group(1) == d or m.group(1).startswith(d + "/") for d in cfg["cuits"]):
                out.append(f"{path}:{line(m.start())} asset « {m.group(1)} » hors des dossiers cuits (embarque.json > cuits et DefaultGame.ini)")
        for m in re.finditer(r'TEXT\("(/Game/BestSlayer/Maps/L_[A-Za-z0-9_]+)', text):
            if m.group(1) not in cfg["cartes"]:
                out.append(f"{path}:{line(m.start())} carte « {m.group(1)} » jamais cuite (embarque.json > cartes et DefaultGame.ini)")
    return out


def check_config(cfg, ini):
    out = []
    for key, field, want in (("DirectoriesToAlwaysCook", "Path", cfg["cuits"]), ("MapsToCook", "FilePath", cfg["cartes"]),
                             ("DirectoriesToAlwaysStageAsNonUFS", "Path", [cfg["dossier"]])):
        got = re.findall(rf'^\+{key}=\({field}="([^"]*)"\)', ini, re.M)
        if sorted(got) != sorted(want):
            out.append(f"DefaultGame.ini > {key} : {got} au lieu de {want} (embarque.json)")
    return out


def check_data(cfg, packed):
    """Images nommées par les données, et motifs des chemins calculés."""
    out = []
    repo = embarquer.REPO

    def walk(value, where):
        if isinstance(value, dict):
            for v in value.values():
                walk(v, where)
        elif isinstance(value, list):
            for v in value:
                walk(v, where)
        elif isinstance(value, str) and re.fullmatch(r"res://assets/ui/[^ ]+\.(png|jpg|json|txt)", value):
            shape = re.compile(re.escape("assets/" + value[len("res://assets/"):]).replace("%s", "[^/]+"))
            if not any(shape.fullmatch(k) for k in packed):
                out.append(f"{where} nomme « {value} », absent du jeu empaqueté")
        elif isinstance(value, str) and value.startswith("../../unreal/BestSlayer/") and value.endswith("/"):
            if not any(k.startswith("projet/" + value[len("../../unreal/BestSlayer/"):]) for k in packed):
                out.append(f"{where} nomme le dossier « {value} », vide dans le jeu empaqueté")
        elif isinstance(value, str) and value.startswith("../../unreal/BestSlayer/") and "projet/" + value[len("../../unreal/BestSlayer/"):] not in packed:
            out.append(f"{where} nomme « {value} », absent du jeu empaqueté")

    for path in [*(repo / "assets/data").rglob("*.json"), repo / "assets/ui/cards/card_art.json", repo / "assets/ui/maps/map_art.json",
                 repo / "assets/ui/credits.json", *(embarquer.PROJECT / "Data").rglob("*.json")]:
        walk(embarquer.load(path), path.relative_to(repo).as_posix())
    # Chaque clé de la liste d'images d'Unreal a son fichier
    art = embarquer.load(embarquer.PROJECT / "Data/reglages/ui/cards/card_art.json")
    keys = {k for group in ("items", "renamed", "uniques", "mutators") for k in art[group].values()} | {"defaut", "puissance", "cadence", "vitalite", "armure", "canalisation", "recharge"}
    for key in sorted(keys):
        if f"projet/Data/cards/emblem_{key}.png" not in packed:
            out.append(f"reglages/ui/cards/card_art.json : image « {key} » absente du jeu empaqueté")
    # Et chaque image de carte sa petite version, pour les cases de 32 à 64 px
    for name in sorted(k for k in packed if k.startswith(("projet/Data/cards/emblem_", "projet/Data/forge/mut_"))):
        folder, file = name.rsplit("/", 1)
        if f"{folder}/petit/{file}" not in packed:
            out.append(f"{name} : sans petite image ({folder[7:]}/petit, unreal/tools/cartes/cartes.py)")
    globs = {f"{r['racine']}:{m}" for r in cfg["fichiers"] for m in r["motifs"]}
    for name, pattern in cfg["chemins_calcules"].items():
        if not name.startswith("_") and pattern not in globs:
            out.append(f"embarque.json > chemins_calcules > {name} : le motif « {pattern} » n'est dans aucun groupe embarqué")
    return out


def is_grey(head):
    """PNG à un seul canal de couleur (gris, ou gris et transparence), d'après ses 26 premiers octets."""
    return head[:8] == b"\x89PNG\r\n\x1a\n" and head[25] in (0, 4)


def check_bundle(cfg):
    """Fabrique pour de vrai le dossier embarqué, sans les assets du PC."""
    with tempfile.TemporaryDirectory() as tmp:
        manifest, errors, _ = embarquer.build(Path(tmp) / "Embarque", False)
        packed = {f["chemin"] for f in manifest["fichiers"]}
        for f in manifest["fichiers"]:
            if (Path(tmp) / "Embarque" / f["chemin"]).stat().st_size != f["octets"]:
                errors.append(f"{f['chemin']} mal copié")
            if f["chemin"].endswith(".png"):
                with open(Path(tmp) / "Embarque" / f["chemin"], "rb") as image:
                    if is_grey(image.read(26)):
                        errors.append(f"{f['chemin']} en niveaux de gris : l'enregistrer en couleurs, sinon le moteur l'affiche en rouge")
    bad = [p for p in packed if "_local" in p or p.endswith(".import")]
    return packed, manifest, errors + [f"{p} ne doit jamais partir" for p in bad]


def selftest(cfg, packed):
    """Oublis plantés : chacun doit être vu, et le code sain ne doit rien déclencher."""
    planted = {
        "racine du projet": 'FPaths::ProjectDir() / TEXT("Data/neuf.json")',
        "fichier non embarqué": 'BSGamePaths::Project(TEXT("Data/neuf.txt"))',
        "fichier absent": 'BSGamePaths::Asset(TEXT("ui/cards/neuf.json"))',
        "chemin calculé inconnu": "BSGamePaths::Asset(Neuf + Extension)",
        "donnée absente": 'BSFlatJsonLoader::LoadDataFile(TEXT("neuf.json"), Json, Errors)',
        "image absente": 'Canvas.Image(TEXT("v3/neuf.png"))',
        "remontée": 'Dir / TEXT("../ui/x.png")',
        "nouveau lecteur": "FFileHelper::LoadFileToString(Text, *Path)",
        "asset hors dossiers cuits": 'LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/Neuf.Neuf"))',
        "carte jamais cuite": 'OpenLevel(TEXT("/Game/BestSlayer/Maps/L_Neuve"))',
    }
    missed = [n for n, line in planted.items() if not check_code(cfg, [("Private/Neuf.cpp", line)], packed)]
    sane = check_code(cfg, [("Private/Neuf.cpp", 'BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/coop.json")), J, E); LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));')], packed)
    if not check_config(cfg, "[/Script/UnrealEd.ProjectPackagingSettings]\n"):
        missed.append("configuration vide")
    ihdr = b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\0\1\0\0\0\1\x08"
    if not (is_grey(ihdr + b"\0") and is_grey(ihdr + b"\4")) or is_grey(ihdr + b"\2") or is_grey(ihdr + b"\6"):
        missed.append("image en gris")
    print(f"Autotest : {len(planted) + 2 - len(missed)}/{len(planted) + 2} oublis vus, {len(sane)} fausse alerte")
    return [f"oubli non vu : {m}" for m in missed] + sane


def main():
    cfg = embarquer.config()
    packed, manifest, errors = check_bundle(cfg)
    if "--autotest" in sys.argv:
        errors = selftest(cfg, packed)
    else:
        code = list(embarquer.sources())
        errors += check_code(cfg, code, packed) + check_data(cfg, packed)
        errors += check_config(cfg, (embarquer.PROJECT / "Config/DefaultGame.ini").read_text(encoding="utf-8"))
        need = embarquer.required_packages(cfg)
        errors += [f"{n} : {w}" for n, (_, w) in need.items() if "sans fichier source" in w]
        print(f"{len(code)} fichiers de code lus, {len(packed)} fichiers embarqués ({manifest['octets'] / 1e6:.1f} Mo), {len(need)} assets nommés")
    for e in errors:
        print(f"ERREUR {e}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
