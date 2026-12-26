#!/usr/bin/env python3
"""Contrôle des textes que le joueur lit : aucun en dur, tous en français et en anglais, une seule voix.

Usage : check_textes.py            contrôle tout, code 1 s'il manque quelque chose
        check_textes.py --autotest vérifie que le contrôle attrape les oublis connus
        check_textes.py --manque   écrit seulement les phrases sans anglais, prêtes à coller dans un .po

Ce qui est refusé :
- un texte français écrit dans le code sans passer par BS_TR, BS_N, BS_SAY, BS_LIVE, BS_COUNT ou BS_PACK ;
- un seul mot français dans un dessin ou une addition (« jouer », « Vague » + N), dans FString::Printf comme ailleurs ;
- LOCTEXT, FText::AsNumber, BS_PACK dessiné sans BSLangue::Show, « J » + numéro : ils ne suivent pas la langue choisie ;
- la même phrase deux fois dans un .po ;
- un mot français ajouté par +=, Append, Join ou FString::Format, posé dans une variable ou un tableau de mots ;
- un mot anglais que le glossaire bannit (gamepad, slay, slain, dives), restes d'assets/i18n/en.po compris ;
- le nom ou la description d'une donnée dessinés sans BSLangue::Tr ou Show, dans un fichier que les tests du cloud ne voient pas ;
- une phrase du code, d'un JSON ou d'un .po sans anglais ;
- des trous différents (%d, %s, {n}) entre le français et l'anglais ;
- « vous », « votre » ou un verbe en -ez (sauf VOUS_PERMIS) et le tiret long.
Mode d'emploi pour ajouter un texte : unreal/BestSlayer/Data/reglages/i18n/README.md.
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "unreal/tools/cloud-tests"))
import tuned_data  # noqa: E402

CODE = ROOT / "unreal/BestSlayer/Source/BestSlayer"
OWN = ROOT / "unreal/BestSlayer/Data"
MARKS = r"\b(BS_TR|BS_SAY|BS_LIVE|BS_COUNT|BS_N|BS_PACK)\s*\("
LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"')

# Champs affichés de chaque fichier de données (dernière clé du chemin, ou chemin entier après « / »)
SHOWN = {
    "arena_waves.json": r"(label|sub|reward_label|wave_label|wave_sub)$",
    "bosses.json": r"^adaptive\.lines\.|(^|\.)(epithet|name)$|\.coop_hint\.(text|title)$",
    "currencies.json": r"\.(label|short|usage)$",
    "enemies.json": r"^elite\..*\.label$",
    "events.json": r"\.(label|sub)$|\.pitches\.",
    "forge.json": r"\.(desc|label|toll|weapon)$",
    "arena_mue.json": r"\.(title|line)$",
    "foyer.json": r"\.(court|dit|lu|nom|objet|ouvrage|texte|titre)$",
    "heroes": r"^combo_help\..*\.effect$|^role$|^(?!look|attach|entrance|cape|vfx|animation|orbit).*\bname$|\.release_name$",
    "hud.json": r"^sound_captions\..*\.text$",
    "loot_items.json": r"_labels\.|\.(description|name|label|sub)$",
    "meta.json": r"\.(label|name)$",
    "mutators.json": r"\.(label|desc|desc_coop)$",
    "pvp_items.json": r"\.(description|name|reponse)$",
    "tutorial.json": r"\.label$",
    "credits.json": r"\.role$|^sections\.\d+\.title$",
}
# Crédits : noms, auteurs et licences restent tels quels, sauf leurs mots français
CREDIT_NAMES = r"\.(name|author|license|notice)$"
CREDIT_FRENCH = re.compile(r"\b(de|des|du|et|les|sons|son|pour|libre|ressources|prises|disponible)\b", re.I)
# Phrases où « vous » parle vraiment à plusieurs
VOUS_PERMIS = set()
# Mots en -ez qui ne sont pas des verbes à la deuxième personne du pluriel
EZ = {"nez", "chez", "assez", "rez", "rendez"}
# Même texte dans les deux langues : pas de traduction à écrire
SAME = re.compile(r"^[\W\d_]*$")


def read_po(path):
    out, mode, key, value = {}, None, "", ""

    def plain(s):
        return re.sub(r"\\(.)", lambda m: "\n" if m[1] == "n" else m[1], s)
    for line in path.read_text(encoding="utf-8").split("\n") + ['msgid ""']:
        line = line.strip()
        if line.startswith("msgid "):
            if mode == 2 and key:
                out[key] = value
            key, value, mode = plain(line[7:-1]), "", 1
        elif line.startswith("msgstr "):
            value, mode = plain(line[8:-1]), 2
        elif line.startswith('"'):
            if mode == 1:
                key += plain(line[1:-1])
            else:
                value += plain(line[1:-1])
    return out


def tables():
    out = []
    for lang in ("fr", "en"):
        table = read_po(ROOT / f"assets/i18n/{lang}.po")
        for path in sorted((OWN / "reglages/i18n" / lang).glob("*.po")):
            table.update(read_po(path))
        out.append(table)
    return out


def bare(source):
    """Le code sans ses commentaires, lignes gardées."""
    pattern = r'"(?:[^"\\\n]|\\.)*"|/\*.*?\*/|//[^\n]*'
    return re.sub(pattern, lambda m: m[0] if m[0][0] == '"' else re.sub(r"[^\n]", "", m[0]), source, flags=re.S)


def calls(source):
    """(marque, début, fin, texte des arguments) de chaque BS_…( ), parenthèses et guillemets suivis."""
    for m in re.finditer(MARKS, source):
        i, depth, quoted = m.end(), 1, False
        while depth and i < len(source):
            c = source[i]
            if quoted:
                i += c == "\\"
                quoted = c != '"' if c != "\\" else True
            elif c == '"':
                quoted = True
            else:
                depth += (c == "(") - (c == ")")
            i += 1
        yield m[1], m.end(), i - 1, source[m.end():i - 1]


def unescape(s):
    s = re.sub(r"\\u([0-9A-Fa-f]{4})", lambda m: chr(int(m[1], 16)), s)
    return re.sub(r"\\(.)", lambda m: {"n": "\n", "t": "\t"}.get(m[1], m[1]), s)


def phrases_of(mark, args):
    """Les phrases d'un appel : la première pour BS_TR et ses pareils, les deux accords pour BS_COUNT."""
    rest = args.lstrip() if mark != "BS_COUNT" else args
    found = []
    if mark == "BS_COUNT":
        texts = LITERAL.findall(rest)
        found = texts[-2:]
    elif rest.startswith('"'):
        run = re.match(r'(?:"(?:[^"\\\n]|\\.)*"\s*)+', rest)
        found = ["".join(LITERAL.findall(run[0]))]
    return [unescape(t) for t in found]


def sources():
    for path in sorted(CODE.rglob("*")):
        if path.suffix in (".cpp", ".h") and "Tests" not in path.parts and not re.search(r"Test|Recorder|Golden", path.name) and path.name != "BSLangue.h":
            yield path, bare(path.read_text(encoding="utf-8"))


# Instructions qui n'écrivent rien à l'écran : journal, erreurs de lecture, moteur
QUIET = re.compile(r"UE_LOG|Error|ensure|(?-i:\bcheckf?\()|Problems?\b|IConsole|ConsoleVar|UPROPERTY|UFUNCTION|UCLASS|USTRUCT|UENUM|UMETA|static_assert"
                   r"|Damaged|OutWhy|CreateDefaultSubobject|AddInfo|WriteReport\(|Trace|Parameter|SetScalar|SetVector", re.I)
FRENCH = re.compile("[àâäéèêëîïôöùûüçœÀÂÉÈÊÎÔÛÇŒ«»’]")
# Fichiers sans texte pour le joueur, ou dont les mots français sont des noms (touches, matières) traduits au dessin
KEYS = {"BSSettingsModel.cpp", "BSKeyGlyph.cpp", "BSPvpCanvas.cpp", "BSTutorialKeys.cpp"}
TOOLS = re.compile(r"Probe|Pilot|Bench|ShotTool|Console|Capture|BSOpeningRules|BSNetUpnp|VfxConfig")
# Vus et gardés : noms de fichiers dans une erreur, mentions légales en anglais, langue écrite dans sa langue, repères de lecture
KEPT = re.compile(r"\.json|^Unreal® Engine|Epic Games|^Français$|^ \((?:à gauche|à droite)\)$|^Ouvre |^Jeu en ligne : host|^bûcher$|^îlot $|^Foyer : |^objet au maximum$|^offre déjà prise$|std::|push_back|FString"
                  # motif de refus écrit au journal ; genres et noms internes ; mots cherchés dans une phrase déjà traduite
                  r"|^(?:partie finie|demande invalide| \((?:hôte|prêt)\)| J%d %s%s)$|^(?:faille|box|coup|fanal|actions|@petit|Profil-|Porte%s|Corps%d|Tour%d|socle %d)$"
                  r"|^(?:port|max_players|snapshot_\w+|input_\w+|prediction_\w+) : .*(?:attendu|snapshot_hz)$|^les héros ne sont pas prêts$"
                  r"|^PERMISSION & CONDITIONS$|^ des $|^ puis saut\)$|^Toucher avec $")


# Appels et additions qui finissent à l'écran : un seul mot français y suffit pour être un oubli
DRAWN = re.compile(r"\b(?:KeyLine|SetNotice|FromString|MatchText|WrappedCentered|TextCentered|Announce|Toast|Say|Text|TextFit|Paragraph|Printf|Keys)\b")
JOINED = re.compile(r"\+\s*(?:FString\(\s*)?TEXT\(\s*$")
# Texte qui grandit morceau par morceau : « Ligne += », Append, Join, FString::Format
GROWS = re.compile(r"(?:\+=[^;=]*|\b(?:Append|Join|Format)\([^;]*)$")
# Mot posé dans une variable ou un tableau : un oubli, sauf s'il sert de nom interne (données, comparaisons, décor, animations)
SETS = re.compile(r"(?:(?<![=!<>+])=(?!=)[^;]*|[{,]\s*(?:FString\(\s*)?)TEXT\(\s*$")
SCENERY = re.compile(r"^(?:Private|Public)/(?:Arena|Presentation|Animation|Vfx|Audio)/|BSHubTourStops|BSPvpArenaActor")
NAMES = {"connexion", "cadeau", "dette", "petit", "les ", "Les ", "ouvert", "?BSTeam=coop", "Halo"}  # causes, genres et dossiers lus par le code seul
COMPARED = re.compile(r'(?:[=!]=\s*|\b(?:Is|Equals|Contains|Find|StartsWith|EndsWith|Key|FName)\(\s*)(?:FString\(\s*)?TEXT\("(\w+)"\)')
JOINS = re.compile(r"^\s*\)\s*\)?\s*\+")
# Textes d'Unreal : ils suivent la langue du moteur, pas celle choisie dans le jeu
# Numéro de joueur collé à sa lettre : « J2 » se dit « P2 » en anglais
PLAYER_TAG = re.compile(r'TEXT\("(?:J|Nv|niv\.?) ?"\)\)?\s*\+\s*FString::FromInt|Printf\(TEXT\("(?:J|Nv )%d')
ENGINE_TEXT = re.compile(r"\b(?:NS)?LOCTEXT\s*\(|\bINVTEXT\s*\(|\bFText::As(?:Number|Percent|Date|Time)\w*\s*\(")
# Phrase à morceaux (BS_PACK) ou à traduire plus tard (BS_N) posée telle quelle dans un dessin
# Ce que l'hôte envoie à ses invités
TRAVELS = re.compile(r"/(?:Match|Net|Waves|Progression|Items|Enemies|Bosses)/")
UNREAD = re.compile(r"\b(?:FromString|MatchText|WrappedCentered|SetNotice|KeyLine)\(\s*(?:FString\(\s*)?BS_(?:PACK|N)\(")


def words_of(text):
    return re.findall(r"[a-zà-ÿœ]{3,}", re.sub(r"\{\w+\}", " ", text.lower()).replace("’", "'"))


def french_words():
    """Mots des phrases françaises connues que l'anglais du jeu n'emploie jamais : « jouer », « vague », « perdue »."""
    fr, en = tables()
    said = {w for key, value in en.items() for w in words_of(fr.get(key, key))}
    return said - {w for value in en.values() for w in words_of(value)}


def is_key_name(text):
    """Nom de touche : reste français dans le code, BSKeyGlyph et BSPvpDraw::KeyNames le traduisent au dessin."""
    if re.fullmatch(r"(?:clic|croix|stick) (?:[gd]|haut|bas|gauche|droite?|molette|[↑↓←→ ]+)|souris|verr\. maj", text.lower()):
        return True
    return text in {"Maj", "Gauche", "Droite", "Échap", "Entrée", "ENTRÉE", "ÉCHAP", "Retour arrière", "à régler", "Clic gauche", "Clic droit", "relâcher", "Vue"}


# Champ d'une donnée, français par nature, posé tel quel dans un dessin
RAW = re.compile(r"\b(?:FromString|MatchText|WrappedCentered|KeyLine|SetNotice)\(.*(?:\b(?:BossName|BossEpithet)\b|\b\w+(?:\(\))?(?:\.|->)(?:Name|Description|Epithet|Label|Sub)\b(?!\())")


def tested():
    """Fichiers que les tests du cloud compilent : leurs écrans sont rejoués en anglais (BSLangueProbe.h)."""
    lists = (ROOT / "unreal/tools/cloud-tests/modules").glob("*.txt")
    return {line.split("#")[0].strip() for one in lists for line in one.read_text(encoding="utf-8").splitlines()}


def raw_fields(code=None):
    """Noms et descriptions dessinés sans passer par la langue, dans les fichiers que seul le moteur compile."""
    seen = tested()
    out = []
    for path, source in code if code is not None else sources():
        if path.relative_to(CODE).as_posix() in seen or TOOLS.search(path.name):
            continue
        for number, line in enumerate(source.split("\n"), 1):
            if RAW.search(line) and "BSLangue::" not in line:
                out.append((f"{path.relative_to(CODE)}:{number}", line.strip()))
    return out


def internal_names(code):
    """Mots qui servent de nom interne : clés et valeurs des données, mots comparés dans le code."""
    out = set(NAMES)

    def walk(value):
        if isinstance(value, dict):
            out.update(value)
            value = list(value.values())
        for inner in value if isinstance(value, list) else []:
            if isinstance(inner, str):
                out.add(inner) if " " not in inner else None
            else:
                walk(inner)
    for base in (ROOT / "assets/data", OWN):
        for path in base.rglob("*.json"):
            walk(json.loads(path.read_text(encoding="utf-8")))
    return out.union(*(COMPARED.findall(source) for _, source in code))


DRAWS = r"\b(?:FromString|MatchText|WrappedCentered|SetNotice|KeyLine|Text|TextFit|TextCentered|Paragraph|Printf)\("


def kept_packs(code=None):
    """Phrase à morceaux rangée dans une variable, puis dessinée dans la même fonction sans BSLangue::Show."""
    out = []
    for path, source in code if code is not None else sources():
        for m in re.finditer(r"\b(\w+)\s*=\s*[^;=]*\bBS_(?:PACK|N)\(", source):
            stop = re.search(r"\n\t?\}", source[m.end():])
            body = source[m.end():m.end() + stop.start() if stop else len(source)]
            for use in re.finditer(DRAWS + r"[^;]*(?<![\w.])" + m[1] + r"\b[^;]*;", body):
                if "BSLangue::" not in use[0]:
                    out.append((f"{path.relative_to(CODE)}:{source.count(chr(10), 0, m.end() + use.start()) + 1}", use[0]))
    return out


def engine_texts(code=None):
    """Textes qui échappent à la langue du jeu : LOCTEXT, FText::AsNumber, BS_PACK dessiné sans BSLangue::Show, « J » + numéro."""
    out = []
    for path, source in code if code is not None else sources():
        if TOOLS.search(path.name):
            continue
        for number, line in enumerate(source.split("\n"), 1):
            if ENGINE_TEXT.search(line) or UNREAD.search(line) or PLAYER_TAG.search(line):
                out.append((f"{path.relative_to(CODE)}:{number}", line.strip()))
    return out


def packet_room():
    """Longueur permise à un texte du réseau : BSNetEvents::TextMax, au-delà il part coupé."""
    return int(re.search(r"TextMax = (\d+);", (CODE / "Public/Net/BSNetEvents.h").read_text(encoding="utf-8"))[1])


def packet_size(text):
    """Pire taille en route : la phrase, puis chaque morceau (nom de 60 signes, nombre de 7) et ses marques."""
    return len(text) + sum(63 if hole in ("%s", "%S") else 8 for hole in re.findall(r"%[sSd]", text))


def trials_size(labels):
    """Toutes les épreuves à la fois : « %s, %s » emboîté d'un nom à l'autre (BSMatchDirectorBuild.cpp)."""
    size = 0
    for label in labels:
        size = size + (0 if size == len(labels[0]) else 2) + len(label) + 8 if size else len(label)
    return size


def trials():
    book = json.loads((OWN / "reglages/mutators.json").read_text(encoding="utf-8"))["mutators"]
    return [m["label"] for m in book.values() if isinstance(m, dict) and m.get("epreuve")]


def too_long_to_travel(code=None, data=None):
    """Annonces de partie qui dépasseraient un paquet : l'invité les lirait coupées, ou sans leurs morceaux."""
    out, room = [], packet_room()
    for path, source in code if code is not None else sources():
        if not TRAVELS.search(str(path.relative_to(CODE))):
            continue
        for mark, start, _, args in calls(source):
            for text in phrases_of(mark, args) if mark in ("BS_PACK", "BS_N") else []:
                if packet_size(text) > room:
                    out.append((f"{path.relative_to(CODE)}:{source.count(chr(10), 0, start) + 1}", f"{packet_size(text)} signes : {text}"))
    for where, text in data if data is not None else data_texts():
        if re.search(r"mutators|events|arena_waves|bosses|enemies", where) and packet_size(text) > room:
            out.append((where, f"{packet_size(text)} signes : {text}"))
    if data is None and trials_size(trials()) > room:
        out.append(("mutators.json", f"{trials_size(trials())} signes : les épreuves dites ensemble"))
    return out


def hard_coded(code=None):
    """Textes français écrits dans une instruction ordinaire, hors marques."""
    out = []
    french = french_words()
    code = list(code if code is not None else sources())
    names = internal_names(code)
    for path, source in code:
        if path.name in KEYS or TOOLS.search(path.name):
            continue
        blank = list(source)
        for _, start, end, _ in calls(source):
            for k in range(start, end):
                if blank[k] == '"':
                    blank[k] = "'"
        text_now = "".join(blank)
        # Un « ; » ou une accolade dans un texte (« Vague {0} ») ne finit pas l'instruction
        outside = LITERAL.sub(lambda m: re.sub(r"[;{}]", "_", m[0]), text_now)
        at = 0
        for size in map(len, re.split(r"(?<=[;{}])", outside)):
            first, at = at, at + size
            part = text_now[first:at]
            if QUIET.search(part):
                continue
            for m in LITERAL.finditer(part):
                text = unescape(m[1])
                words = re.findall(r"[A-Za-zÀ-ÿœ’']{2,}", text)
                known = [w for w in words_of(text) if w in french]
                line = source[source.rfind("\n", 0, first + m.start()) + 1:].split("\n", 1)[0]
                shown = DRAWN.search(line) or DRAWN.search(part) or JOINED.search(part[:m.start()]) or JOINS.search(part[m.end():])
                set_down = SETS.search(text_now[max(first - 1, 0):first + m.start()]) and text not in names and "#" not in text and not SCENERY.search(path.relative_to(CODE).as_posix())
                shown = shown or GROWS.search(part[:m.start()]) and text not in names or set_down
                loose = bool(known) and "_" not in text and (" " in text.strip() or bool(shown) and not re.search(r"[.:/]\w|\w[.:/]", text))
                if re.search(r"IsFrench\(\) \? (?:FString\()?TEXT\($", part[:m.start()]):
                    continue  # l'anglais est écrit juste après
                if (FRENCH.search(text) and words and any(len(w) > 1 for w in words) or len(words) >= 3 and " " in text.strip() or loose) and not is_key_name(text) and not KEPT.search(text):
                    out.append((f"{path.relative_to(CODE)}:{source.count(chr(10), 0, first + m.start()) + 1}", text))
    return out


def data_files():
    base = ROOT / "assets/data"
    for path in sorted(base.rglob("*.json")):
        name = path.relative_to(base).as_posix()
        rule = SHOWN.get("heroes" if name.startswith("heroes/") else name)
        if rule is None:
            continue
        data = json.loads(path.read_text(encoding="utf-8"))
        over = OWN / "reglages" / name
        if over.exists():
            tuned_data.merge(data, json.loads(over.read_text(encoding="utf-8")))
        yield name, data, rule
    yield "arena_mue.json", json.loads((OWN / "arena_mue.json").read_text(encoding="utf-8")), SHOWN["arena_mue.json"]
    yield "foyer.json", json.loads((OWN / "foyer.json").read_text(encoding="utf-8")), SHOWN["foyer.json"]
    yield "credits.json", json.loads((ROOT / "assets/ui/credits.json").read_text(encoding="utf-8")), SHOWN["credits.json"]


def data_texts():
    def walk(path, value):
        if isinstance(value, dict):
            for key, inner in value.items():
                if not key.startswith("_"):
                    yield from walk(f"{path}.{key}" if path else key, inner)
        elif isinstance(value, list):
            for i, inner in enumerate(value):
                yield from walk(f"{path}.{i}", inner)
        elif isinstance(value, str):
            yield path, value
    for name, data, rule in data_files():
        for path, text in walk("", data):
            french = name == "credits.json" and re.search(CREDIT_NAMES, path) and CREDIT_FRENCH.search(text) and "Godot" not in text
            if (re.search(rule, path) or french) and text.strip():
                yield f"{name}:{path}", text


def unique_names():
    """Tous les noms d'Uniques que BSUniqueGenerator peut composer."""
    data = json.loads((ROOT / "assets/data/loot_items.json").read_text(encoding="utf-8"))
    over = OWN / "reglages/loot_items.json"
    tuned_data.merge(data, json.loads(over.read_text(encoding="utf-8")))
    made = data["unique_generator"]
    for prefix in made["prefixes"]:
        for owner in made["owners"]:
            word = owner
            for article, joined in (("le ", "du "), ("les ", "des ")):
                if owner.startswith(article):
                    word = joined + owner[len(article):]
                    break
            else:
                word = ("d'" if FRENCH.match(owner[0]) or owner[0].lower() in "aeiouyh" else "de ") + owner
            yield f"{prefix} {word}"


def has_english(text, en):
    """Comme BSLangue::Tr, puis ShowLines : phrase entière, sinon ligne à ligne, « +12 % dégâts » par son libellé."""
    if text in en or SAME.match(text):
        return True
    lines = text.split("\n")
    if len(lines) > 1:
        return all(has_english(line, en) for line in lines)
    bonus = re.match(r"^[+\-−×][\d  .,]*(?:[  ]?%)?[  ]*(.+?)$", text)
    return bool(bonus) and bonus[1] != text and bonus[1] in en


def holes(text):
    return sorted(re.findall(r"%(?:\.\d)?[dsSf]|\{[a-z_0-9]+\}", text.replace("%%", "")))


def voice(text):
    """Ce qui casse la voix du jeu dans une phrase française ; vide : rien."""
    if text in VOUS_PERMIS:
        return ""
    if re.search(r"\b(vous|votre|vos)\b", text, re.I):
        return "« vous »"
    for word in re.findall(r"\b\w+ez\b", text, re.I):
        if word.lower() not in EZ:
            return f"« {word} »"
    return "tiret long" if re.search(r"[—–]", text) else ""


# Mots que le glossaire écarte (Data/reglages/i18n/README.md), et celui qu'il choisit
BANNED = (("gamepads?", "controller"), ("sl(?:ay|ays|ayed|aying|ain|ew)", "kill, defeat"), ("dives", "plunges (« Dive » : le Piqué seul)"))


def banned(text):
    """Le premier mot banni d'un texte anglais et son remplaçant ; vide : rien. « Best Slayer » reste."""
    for word, wanted in BANNED:
        found = re.search(rf"\b{word}\b", text, re.I)
        if found:
            return f"« {found[0]} », écrire {wanted}"
    return ""


def selftest():
    """Oublis plantés : chacun doit être attrapé, et son écriture correcte acceptée."""
    here = CODE / "Private/Match/BSPlante.cpp"
    faults = []

    def expect(what, got, wanted):
        if bool(got) != wanted:
            faults.append(f"autotest : {what} : {'laissé passer' if wanted else 'refusé à tort'}")
    expect("phrase en dur", hard_coded([(here, 'Say(TEXT("La porte est fermée"));')]), True)
    expect("phrase marquée", hard_coded([(here, 'Say(BS_TR("La porte est fermée"));')]), False)
    expect("nom de boss brut", raw_fields([(here, "Text(FText::FromString(Data.Name));")]), True)
    expect("nom de boss traduit", raw_fields([(here, "Text(FText::FromString(BSLangue::Tr(Data.Name)));")]), False)
    expect("deux mots sans accent", hard_coded([(here, 'Notice = TEXT("Partie perdue");')]), True)
    expect("mot joint à un nombre", hard_coded([(here, 'Title = TEXT("Vague ") + FString::FromInt(N);')]), True)
    expect("fin de phrase jointe à un nom", hard_coded([(here, 'Panel->SetNotice(Name + TEXT(" : vaincu"));')]), True)
    expect("mot seul sous une touche", hard_coded([(here, 'Keys = {{Go, TEXT("jouer")}, {Leave, TEXT("quitter")}};')]), True)
    expect("FString::Printf", hard_coded([(here, 'Line = FString::Printf(TEXT("Vague %d"), N);')]), True)
    expect("ligne qui contient Report", hard_coded([(here, 'Report.Title = TEXT("Il manque des sons");')]), True)
    expect("ligne qui contient Note(", hard_coded([(here, 'Note(TEXT("La porte est fermée"));')]), True)
    expect("mot ajouté par +=", hard_coded([(here, 'Line += TEXT(" perdue");')]), True)
    expect("mot ajouté par Append", hard_coded([(here, 'Line.Append(TEXT(" perdue"));')]), True)
    expect("FString::Format", hard_coded([(here, 'Line = FString::Format(TEXT("Vague {0}"), {N});')]), True)
    expect("FString::Format d'un seul mot", hard_coded([(here, 'Show(FString::Format(TEXT("vague{0}"), {N}));')]), True)
    expect("mot de liaison dans Join", hard_coded([(here, 'Line = FString::Join(Names, TEXT(" puis "));')]), True)
    expect("mot posé dans une variable", hard_coded([(here, 'Title = TEXT("Perdue");')]), True)
    expect("mot choisi par une condition", hard_coded([(here, 'Title = bWon ? TEXT("Gagnée") : TEXT("Perdue");')]), True)
    expect("tableau de mots", hard_coded([(here, 'const TCHAR* const Words[] = {TEXT("Perdue"), TEXT("Suspendue")};')]), True)
    expect("tableau de mots marqués", hard_coded([(here, 'const TCHAR* const Words[] = {BS_N("Perdue"), BS_N("Suspendue")};')]), False)
    expect("nom interne comparé", hard_coded([(here, 'Kind = TEXT("Perdue"); if (Kind == TEXT("Perdue")) { Go(); }')]), False)
    expect("BS_PACK rangé puis dessiné", kept_packs([(here, 'const FString A = BS_PACK("Vague %d", N);\nText(FText::FromString(A));')]), True)
    expect("BS_PACK rangé puis lu par Show", kept_packs([(here, 'const FString A = BS_PACK("Vague %d", N);\nText(FText::FromString(BSLangue::Show(A)));')]), False)
    expect("Boss.Name brut", raw_fields([(here, "Text(FText::FromString(Boss.Name));")]), True)
    expect("ligne qui contient Failure", hard_coded([(here, 'Failure = TEXT("La porte est fermée");')]), True)
    expect("ligne qui contient Checked(", hard_coded([(here, 'Checked(TEXT("La porte est fermée"));')]), True)
    expect("ligne qui contient Material", hard_coded([(here, 'MaterialLabel = TEXT("La porte est fermée");')]), True)
    expect("les deux langues côte à côte", hard_coded([(here, 'Line += BSLangue::IsFrench() ? TEXT(" puis ") : TEXT(" then ");')]), False)
    expect("mot banni", banned("Slay 10 enemies"), True)
    expect("mot banni en tête de phrase", banned("Gamepad sensitivity"), True)
    expect("Dive, l'attaque de Demain-9", banned("Dive: a diagonal kick"), False)
    expect("journal", hard_coded([(here, 'UE_LOG(LogBestSlayer, Log, TEXT("La porte est fermée"));')]), False)
    expect("identifiant", hard_coded([(here, 'Page.Find(TEXT("quitter_partie"));')]), False)
    expect("LOCTEXT", engine_texts([(here, 'Text(FText::Format(LOCTEXT("Hp", "/ {0}"), Max));')]), True)
    expect("nombre au format du PC", engine_texts([(here, "Text(FText::AsNumber(Hp));")]), True)
    expect("BS_PACK dessiné sans Show", engine_texts([(here, 'Text(FText::FromString(BS_PACK("Vague %d", N)));')]), True)
    expect("BS_PACK lu par Show", engine_texts([(here, 'Text(FText::FromString(BSLangue::Show(BS_PACK("Vague %d", N))));')]), False)
    expect("J et un numéro", engine_texts([(here, 'return FString(TEXT("J")) + FString::FromInt(Slot);')]), True)
    expect("phrase sans anglais", not has_english("La porte est fermée", {}), True)
    expect("bonus lu par son libellé", not has_english("+12 % dégâts", {"dégâts": "damage"}), False)
    expect("vous", voice("Vous gagnez"), True)
    expect("verbe en -ez", voice("Appuyez ici"), True)
    expect("tu", voice("Tu gagnes assez d'or"), False)
    expect("trous différents", holes("Vague %d") != holes("Wave"), True)
    expect("annonce plus longue qu'un paquet", bool(too_long_to_travel([(CODE / "Private/Match/BSFaux.cpp", 'Say(BS_PACK("' + "mot " * 40 + '%s", Nom));')], [])), True)
    expect("épreuves dites ensemble", trials_size(["Sans répit", "Jamais seul", "La relève"]) == len("%s, %s_<%s, %s_Sans répit_Jamais seul>_La relève"), True)
    expect("annonce qui tient", bool(too_long_to_travel([(CODE / "Private/Match/BSFaux.cpp", 'Say(BS_PACK("Mutateur : %s", Nom));')], [("mutators.json:x", "mot " * 40)])), False)
    expect("donnée trop longue", bool(too_long_to_travel([], [("mutators.json:x", "mot " * 60)])), True)
    return faults


def main():
    if "--autotest" in sys.argv:
        faults = selftest()
        for fault in faults:
            print(fault)
        return 1 if faults else 0
    fr, en = tables()
    said = {}  # phrase → premier endroit
    keys = {}
    twice = []
    for path in sorted((OWN / "reglages/i18n").glob("*/*.po")):
        seen = set()
        for key in re.findall(r'^msgid "(.+)"$', path.read_text(encoding="utf-8"), re.M):
            plain = key.replace("\u00a0", " ").replace("’", "'")
            twice += [f"deux fois dans {path.name} : {key}"] if plain in seen else []
            seen.add(plain)
    for path, source in sources():
        for mark, start, _, args in calls(source):
            where = f"{path.relative_to(CODE)}:{source.count(chr(10), 0, start) + 1}"
            for text in phrases_of(mark, args):
                said.setdefault(text, where)
    for where, text in data_texts():
        said.setdefault(text, where)
    for text in unique_names():
        said.setdefault(text, "nom d'Unique composé (loot_items.json:unique_generator)")
    missing = {text: where for text, where in said.items() if not has_english(text, en)}
    if "--manque" in sys.argv:
        for text, where in missing.items():
            quoted = text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
            print(f'#: {where}\nmsgid "{quoted}"\nmsgstr ""\n')
        return 0
    faults = [f"sans anglais : {where} : {text!r}" for text, where in missing.items()]
    faults += [f"en dur : {where} : {text!r}" for where, text in hard_coded()]
    faults += twice
    faults += [f"hors de la langue du jeu : {where} : {line}" for where, line in engine_texts() + kept_packs()]
    faults += [f"trop long pour le réseau : {where} : {text}" for where, text in too_long_to_travel()]
    faults += [f"dessiné sans traduction : {where} : {line}" for where, line in raw_fields()]
    for key in sorted(set(fr) | set(en)):
        dotted = re.fullmatch(r"[a-z0-9_]+(\.[a-z0-9_]+)+", key) is not None
        if dotted and key not in fr:
            faults.append(f"clé sans français : {key}")
        if key not in en or not en[key]:
            faults.append(f"clé sans anglais : {key}")
        elif holes(en[key]) != holes(fr[key] if dotted and key in fr else key):
            faults.append(f"trous différents : {key} : {holes(fr.get(key, key))} / {holes(en[key])}")
        keys[key] = dotted
    lines = [(f"fr.po {k}", v) for k, v in fr.items() if keys.get(k)] + [(where, text) for text, where in said.items()]
    faults += [f"voix ({voice(text)}) : {where} : {text}" for where, text in lines if voice(text)]
    faults += [f"tiret long en anglais : {k} : {v}" for k, v in en.items() if re.search(r"[—–]", v) and (k in said or keys.get(k))]
    faults += [f"mot banni ({banned(v)}) : {k} : {v}" for k, v in en.items() if banned(v)]
    for fault in faults:
        print(fault)
    print(f"Textes : {len(said)} phrases du code et des données, {len(fr)} clés, {len(en)} traductions, {len(faults)} défaut(s)")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
