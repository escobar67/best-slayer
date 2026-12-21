"""Import des sons et musiques de Best Slayer dans le projet Unreal (Python de l'éditeur Unreal).

Lancer (éditeur fermé) :
  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/import_audio.py" -unattended -stdout

Source unique : assets/audio/ du dépôt Godot (rien n'est copié dans le dépôt).
- assets/audio/sfx/<nom>.<wav|ogg|mp3>   → /Game/BestSlayer/Audio/sfx/<nom>
- assets/audio/music/<nom>.<wav|ogg|mp3> → /Game/BestSlayer/Audio/music/<nom>
C'est le chemin que lit UBSAudioSubsystem (BSAssetPaths : res://assets/audio/<dossier>/<nom>.<ext>).
assets/audio/music/_local/ (musiques privées, non versionnées) est ignoré.

Boucles : la musique boucle sauf victory/defeat (pistes de fin) ; les sons ne bouclent pas à l'import, le
sous-système règle la boucle d'une ambiance d'après audio.json > events.<id>.loop.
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
NO_LOOP_MUSIC = ("victory", "defeat")


def destination(folder):
    return "/Game/BestSlayer/Audio/{}".format(folder)


def sources():
    """(dossier, nom, chemin absolu) de chaque fichier son, un seul par nom (wav avant ogg avant mp3)."""
    found = {}
    for folder in FOLDERS:
        root = os.path.join(AUDIO, folder)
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
    """Noms de fichiers cités par audio.json (events.*.files / file), pour signaler les manquants."""
    with open(AUDIO_JSON, encoding="utf-8") as handle:
        data = json.load(handle)
    names = set()
    for event_id, event in data.get("events", {}).items():
        if event_id.startswith("_") or not isinstance(event, dict):
            continue
        files = event.get("files", [event["file"]] if "file" in event else [])
        for file_name in files:
            names.add(os.path.splitext(file_name)[0])
    return names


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
            asset.set_editor_property("looping", name not in NO_LOOP_MUSIC)
            unreal.EditorAssetLibrary.save_loaded_asset(asset)
        report["imported"].append({"asset": object_path, "duration_s": round(asset.get_editor_property("duration"), 3)})

    report["missing_for_audio_json"] = sorted(referenced_files() - present)
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as handle:
        json.dump(report, handle, indent=2, ensure_ascii=False)
    unreal.log("import_audio : {} importés, {} échecs, {} sons d'audio.json introuvables. Rapport : {}".format(
        len(report["imported"]), len(report["failed"]), len(report["missing_for_audio_json"]), REPORT))


import_all()
