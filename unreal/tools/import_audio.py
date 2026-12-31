"""Import des sons et musiques de Best Slayer dans le projet Unreal (Python de l'éditeur Unreal).

Lancer (éditeur fermé) :
  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/import_audio.py" -unattended -stdout

Source unique : assets/audio/ du dépôt Godot (rien n'est copié dans le dépôt).
- assets/audio/sfx/<nom>.<wav|ogg|mp3>   → /Game/BestSlayer/Audio/sfx/<nom>
- assets/audio/music/<nom>.<wav|ogg|mp3> → /Game/BestSlayer/Audio/music/<nom>
C'est le chemin que lit UBSAudioSubsystem (BSAssetPaths : res://assets/audio/<dossier>/<nom>.<ext>).
assets/audio/music/_local/ (musiques privées, non versionnées) est ignoré.
Sons propres à Unreal : unreal/BestSlayer/Audio/sfx/ue_*.wav (unreal/tools/derive_sounds.sh) et ue_*.ogg (derive_world_sounds.py) → /Game/BestSlayer/Audio/sfx/ ;
leurs événements sont dans unreal/BestSlayer/Data/audio_cues.json > audio_overlay (même format qu'audio.json, prioritaires).
Musique propre à Unreal (unreal/tools/music/construire.py) : couches unreal/BestSlayer/Audio/music/<thème>_{0,1,2}.ogg, préférées
à la piste unique, et fins de partie bs_*.ogg (audio_cues.json > audio_overlay > music_score > end_themes, sans boucle)
→ /Game/BestSlayer/Audio/music/ ; motifs courts Audio/sfx/ue_mus_*.ogg → /Game/BestSlayer/Audio/sfx/.

Priorité moteur : celle de l'événement (P1 → 4 … P4 → 1 ; musique 5), pour que le moteur coupe d'abord les P4.
Boucles : la musique boucle sauf les pistes de fin (audio.json > music.end_themes) ; un son boucle si son événement d'audio.json
est une ambiance (amb_* ou citée par arena_maps.json > maps.*.ambience), une boucle de présence d'un boss
(audio.json > boss_soundscape > loops) ou porte « loop » (events.<id>.loop, vrai par défaut pour une ambiance, comme
audio_service.gd > play_ambience). Le jeu ne modifie jamais un asset : tout se règle ici.
Musique et boucles de présence des boss : jouées même muettes (virtualization_mode = PLAY_WHEN_SILENT), sinon une couche à 0 serait virtualisée
puis relancée du début et les 3 couches d'un thème se décaleraient.
Rapport : BestSlayer/Saved/import-audio.json (importés, déjà à jour, échecs, sons d'audio.json introuvables).
Relancer est sans risque : un asset déjà présent est réimporté par-dessus (replace_existing).
"""
import json
import os

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(TOOLS, "..", ".."))
PROJECT = os.path.normpath(os.path.join(TOOLS, "..", "BestSlayer"))
AUDIO = os.path.join(REPO, "assets", "audio")
AUDIO_JSON = os.path.join(REPO, "assets", "data", "audio.json")
REPORT = os.path.join(PROJECT, "Saved", "import-audio.json")
FOLDERS = ("sfx", "music")
EXTENSIONS = (".wav", ".ogg", ".mp3")
ARENA_MAPS_JSON = os.path.join(REPO, "assets", "data", "arena_maps.json")
UNREAL_AUDIO = os.path.join(PROJECT, "Audio")   # sons et couches de musique propres à Unreal
CUES_JSON = os.path.join(PROJECT, "Data", "audio_cues.json")
REFONTE_JSON = os.path.join(PROJECT, "Data", "audio_refonte.json")   # refonte des bruitages (tools/sfx_aaa), lue après


def destination(folder):
    return "/Game/BestSlayer/Audio/{}".format(folder)


def sources():
    """(dossier, nom, chemin absolu) de chaque fichier son, un seul par nom (wav avant ogg avant mp3)."""
    found = {}
    roots = [(folder, os.path.join(AUDIO, folder)) for folder in FOLDERS] + [(folder, os.path.join(UNREAL_AUDIO, folder)) for folder in FOLDERS]
    for folder, root in roots:
        if not os.path.isdir(root):
            continue
        for entry in sorted(os.listdir(root)):
            path = os.path.join(root, entry)
            name, ext = os.path.splitext(entry)
            if not os.path.isfile(path) or ext.lower() not in EXTENSIONS:
                continue
            key = (folder, name)
            if key in found and EXTENSIONS.index(os.path.splitext(found[key])[1].lower()) <= EXTENSIONS.index(ext.lower()):
                continue
            found[key] = path
    return [(f, n, p) for (f, n), p in sorted(found.items())]


def referenced_files():
    """(noms cités par audio.json, noms à faire boucler) d'après events.*.files / file et loop."""
    with open(AUDIO_JSON, encoding="utf-8") as handle:
        data = json.load(handle)
    with open(ARENA_MAPS_JSON, encoding="utf-8") as handle:
        maps = json.load(handle).get("maps", {})
    ambiences = {m.get("ambience") for m in maps.values() if isinstance(m, dict) and m.get("ambience")}
    # Boucles de présence des boss (boss_soundscape.gd les force en boucle quel que soit l'événement)
    presence = {lp.get("event") for b in data.get("boss_soundscape", {}).values() if isinstance(b, dict)
                for lp in b.get("loops", []) if isinstance(lp, dict)}
    events = dict(data.get("events", {}))
    with open(CUES_JSON, encoding="utf-8") as handle:
        overlay = json.load(handle).get("audio_overlay", {})
    events.update(overlay.get("events", {}))   # même règle que le jeu : l'overlay remplace
    if os.path.exists(REFONTE_JSON):
        with open(REFONTE_JSON, encoding="utf-8") as handle:
            events.update(json.load(handle).get("audio_overlay", {}).get("events", {}))
    names, looping, priority, presence_files = set(), set(), {}, set()
    for event_id, event in events.items():
        if event_id.startswith("_") or not isinstance(event, dict):
            continue
        files = event.get("files", [event["file"]] if "file" in event else [])
        loops = event_id in presence or bool(event.get("loop", event_id.startswith("amb_") or event_id in ambiences))
        # Priorité moteur (plus haut = gardé quand le moteur manque de voix) : P1 → 4 … P4 → 1, comme EnginePriority
        engine_priority = float(min(max(5 - int(event.get("priority", 3)), 1), 4))
        for file_name in files:
            names.add(os.path.splitext(file_name)[0])
            if event_id in presence:
                presence_files.add(os.path.splitext(file_name)[0])
            priority[os.path.splitext(file_name)[0]] = max(priority.get(os.path.splitext(file_name)[0], 0.0), engine_priority)
            if loops:
                looping.add(os.path.splitext(file_name)[0])
    end_themes = {v for music in (data.get("music", {}), overlay.get("music_score", {})) for v in music.get("end_themes", {}).values() if v}
    return names, looping, end_themes, priority, presence_files


def import_all():
    tasks = []
    for folder, name, path in sources():
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", path)
        task.set_editor_property("destination_path", destination(folder))
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        tasks.append((folder, name, path, task))
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t for _, _, _, t in tasks])

    referenced, looping, end_themes, priority, presence_files = referenced_files()
    report = {"imported": [], "failed": [], "missing_for_audio_json": []}
    present = set()
    for folder, name, path, task in tasks:
        object_path = "{}/{}.{}".format(destination(folder), name, name)
        asset = unreal.EditorAssetLibrary.load_asset(object_path)
        if not isinstance(asset, unreal.SoundWave):
            report["failed"].append({"file": os.path.relpath(path, REPO), "asset": object_path})
            continue
        present.add(name)
        if folder == "music":
            asset.set_editor_property("looping", name not in end_themes)
            asset.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
            asset.set_editor_property("priority", 5.0)   # au-dessus de tous les sons : jamais coupée
        else:
            asset.set_editor_property("looping", name in looping)
            asset.set_editor_property("priority", priority.get(name, 1.0))
            if name in presence_files or name in looping:
                # Boucle lancée à 0 puis montée en fondu (présence de boss, lieu_*, fond) : sans ça le moteur la coupe
                asset.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
        report["imported"].append({"asset": object_path, "duration_s": round(asset.get_editor_property("duration"), 3)})

    report["missing_for_audio_json"] = sorted(referenced - present)
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as handle:
        json.dump(report, handle, indent=2, ensure_ascii=False)
    unreal.log("import_audio : {} importés, {} échecs, {} sons d'audio.json introuvables. Rapport : {}".format(
        len(report["imported"]), len(report["failed"]), len(report["missing_for_audio_json"]), REPORT))


import_all()
