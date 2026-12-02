"""Sons publiés des 7 événements qui n'existaient qu'en local (feuille de route M1 : « musique et sons présents dans la
build exportée »). Les prises du « catalogue Edge » (origine inconnue) restent dans le dossier local ignoré ; la décision
« Décidé » de la feuille de route est de les remplacer par des sons à licence vérifiée.

Source : BigSoundBank et packs OpenGameArt, CC0 1.0, via le miroir github.com/mydevspace2/free-sfx-download
(déjà crédité dans assets/audio/CREDITS.md). Traitement : mono, 48 kHz, 16 bits, longueur bornée, fondu de sortie.

    git clone --depth 1 https://github.com/mydevspace2/free-sfx-download /tmp/free-sfx
    python3 tools/audio/build_export_sfx.py /tmp/free-sfx
"""
import os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SFX = os.path.join(os.path.dirname(os.path.dirname(HERE)), "assets", "audio", "sfx")

# événement → (fichier source dans sounds/, durée max en s)
RECIPES = {
    "menu_mode_pick": ("ui-clicks/ui-select.wav", 0.6),
    "stage_start": ("impacts-hits/gong-strike.wav", 3.0),
    "coop_revive": ("notifications-alerts/success-chime.wav", 2.0),
    "breche_shockwave": ("booms-explosions/explosion-blast.wav", 1.6),
    "breche_skill_layer": ("whooshes-transitions/metal-tube-whoosh-deep.wav", 1.2),
    "severe_fireball": ("booms-explosions/fire-ignition-whoomp.wav", 1.2),
    "boss_projectile_impact": ("impacts-hits/punch-impact-dry.wav", 0.6),
}


def build(src_root: str) -> None:
    for event, (rel, max_s) in RECIPES.items():
        src = os.path.join(src_root, "sounds", rel)
        dst = os.path.join(SFX, event + "_1.wav")
        fade = min(0.25, max_s / 4)
        af = f"atrim=0:{max_s},afade=t=out:st={max_s - fade:.3f}:d={fade:.3f}"
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", src, "-ac", "1", "-ar", "48000",
                        "-sample_fmt", "s16", "-af", af, dst], check=True)
        print(event, "←", rel)


if __name__ == "__main__":
    build(sys.argv[1] if len(sys.argv) > 1 else "/tmp/free-sfx")
