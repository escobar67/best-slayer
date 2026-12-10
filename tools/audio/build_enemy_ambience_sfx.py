"""Monte les sons propres des ennemis et les ambiances d'arène à partir de prises CC0 d'OpenGameArt (2026-12-09).

Audit AAA du 2026-12-09, constat 15 : les impacts sur les ennemis réutilisaient des sons du héros (`blade_catch`,
`shield_block`, transposés), une seule mort générique (`enemy_die`) servait à tous, aucune ambiance d'arène.
Ce script produit, sans aucun son fabriqué (chaque couche est une prise réelle, découpée, transposée, filtrée,
superposée, placée en réverbération) :

- par type d'ennemi (faucheur, tireur, tank, petard) :
  `enemy_<type>_hit_N` (3 « claques » : la matière touchée), `enemy_<type>_body_N` (3 « masses » : le poids),
  `enemy_<type>_death_N` (2 morts), `enemy_<type>_voc_N` (3 vocalisations jouées à la préparation d'attaque) ;
- par arène : `amb_cour`, `amb_radome`, `amb_fonderie` (boucles stéréo de 60 s, sans clic au raccord).

Identité (GDD Sons & musique R6 ; silhouettes de l'art bible) :
- Faucheur (pointu, lame et os) : craquement de bois sec et tintement de lame, choc de chair ; cri strident.
- Tireur (rond, orifice, crache la Faille) : coquille creuse de pot, giclée visqueuse ; gargouillis avant le crachat.
- Tank (large, carré, bouclier) : plaque de tôle grave, coup sourd lourd ; grognement grave.
- Pétard (petit, rond, mèche) : petite boîte de fer-blanc, bruit sourd léger ; couinement aigu.
- Cour des Astres : vent bas et gouttes (bassins), rafales, rumeur de foule très lointaine.
- Radôme 12 : vent de montagne fort, bourdonnement d'appareils.
- La Fonderie : grondement de four, machines, coups de marteau au loin.

Sources (toutes CC0, vérifiées sur leur page OpenGameArt le 2026-12-09 ; fichiers bruts hors dépôt, voir
assets/audio/CREDITS.md) : rubberduck (« 80 CC0 creature SFX », « 80 CC0 creture SFX #2 », « 80 CC0 RPG SFX »,
« 75 CC0 breaking / falling / hit sfx », « 100 CC0 metal and wood SFX », « 100 CC0 SFX », « 100 CC0 SFX #2 »,
« 30 CC0 SFX loops », « 40 CC0 water / splash / slime SFX »), JaggedStone (« Loopable Dungeon Ambience »),
IgnasD (« Wind »), SketchMan3 (« wind whoosh loop »), StarNinjas (« Crowd Shouting/Speaking Ambience »),
PagDev (« Fireplace Sound loop »).

    python3 tools/audio/build_enemy_ambience_sfx.py --oga ~/banques/oga   # dossier des archives décompressées
    (structure attendue : voir SOURCES ci-dessous ; chaque zip décompressé dans un dossier de même nom)

Sortie : assets/audio/sfx/*.ogg (OGG Vorbis 44,1 kHz ; sons courts en mono, ambiances en stéréo). Déterministe
(graine fixe). Dépendances : numpy, scipy, ffmpeg.
"""
import argparse
import os
import subprocess
import tempfile

import numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "assets", "audio", "sfx")
OGA = ""
RNG = np.random.default_rng(20261209)

# Dossiers de prises (nom de l'archive OpenGameArt décompressée)
CREA1 = "80-CC0-creature-SFX_0"
CREA2 = "80-CC0-creature-sfx-2"
RPG = "80-CC0-RPG-SFX_0"
BREAK = "sfx_breaking_and_falling"
WOODMETAL = "100-CC0-wood-metal-SFX"
SFX100 = "100-CC0-SFX_0"
SFX100B = "sfx_100_v2"
LOOPS = "sfx_loops"
SLIME = "water-splash-slime-sfx"


# --- outils -----------------------------------------------------------------------------------------------------------

def load(rel, stereo=False):
    """Prise réelle décodée par ffmpeg, flottants. Mono (moyenne) sauf `stereo` (2 canaux, mono dupliqué)."""
    path = os.path.join(OGA, rel)
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-ac", "2" if stereo else "1", "-ar", str(SR),
                          "-f", "f32le", "-"], capture_output=True, check=True).stdout
    x = np.frombuffer(raw, dtype=np.float32).astype(np.float64)
    return x.reshape(-1, 2).T.copy() if stereo else x


def norm(x, peak_db=-1.0):
    return x * (10 ** (peak_db / 20) / max(np.abs(x).max(), 1e-9))


def gain(x, db):
    return x * 10 ** (db / 20)


def pitch(x, semitones):
    """Transposition façon échantillonneur (la durée change avec la hauteur)."""
    f = 2.0 ** (semitones / 12.0)
    return signal.resample(x, max(int(x.shape[-1] / f), 8), axis=-1)


def band(x, lo=None, hi=None, order=4):
    if lo:
        x = signal.sosfilt(signal.butter(order, lo, "highpass", fs=SR, output="sos"), x, axis=-1)
    if hi:
        x = signal.sosfilt(signal.butter(order, hi, "lowpass", fs=SR, output="sos"), x, axis=-1)
    return x


def trim(x, thresh_db=-40.0):
    """Coupe le silence de tête (début au premier échantillon au-dessus du seuil, avec 2 ms de marge)."""
    env = np.abs(x if x.ndim == 1 else x.mean(axis=0))
    idx = np.where(env > env.max() * 10 ** (thresh_db / 20))[0]
    a = max(int(idx[0]) - int(0.002 * SR), 0) if len(idx) else 0
    return x[..., a:]


def cut(x, dur, start=0.0):
    a = int(start * SR)
    return x[..., a:a + int(dur * SR)].copy()


def fades(x, fin=0.002, fout=0.06):
    x = x.copy()
    n = x.shape[-1]
    a, b = min(int(fin * SR), n // 2), min(int(fout * SR), n // 2)
    if a > 0:
        x[..., :a] *= np.linspace(0.0, 1.0, a)
    if b > 0:
        x[..., -b:] *= np.linspace(1.0, 0.0, b) ** 2.0
    return x


def mix(*layers):
    """Superpose des couches (signal, décalage en s) ; mono ou stéréo selon la première."""
    n = max(int(off * SR) + l.shape[-1] for l, off in layers)
    shape = (2, n) if layers[0][0].ndim == 2 else (n,)
    out = np.zeros(shape)
    for l, off in layers:
        a = int(off * SR)
        if out.ndim == 2 and l.ndim == 1:
            l = np.vstack([l, l])
        out[..., a:a + l.shape[-1]] += l
    return out


def reverb(x, seconds=1.2, wet=0.3, hi=4000, seed=1):
    """Réverbération simple par convolution avec une queue de bruit décroissante (déterministe)."""
    rng = np.random.default_rng(seed)
    n = int(seconds * SR)
    ir = rng.standard_normal(n) * np.exp(-6.9 * np.arange(n) / n)
    ir = band(ir, 150, hi)
    ir /= np.sqrt((ir ** 2).sum())
    wet_sig = signal.fftconvolve(x, ir if x.ndim == 1 else ir[None, :], axes=-1)
    dry = np.zeros_like(wet_sig)
    dry[..., :x.shape[-1]] = x
    return dry * (1 - wet) + wet_sig * wet


def save_ogg(name, x, quality=4):
    x = np.clip(x, -1.0, 1.0)
    data = (x.T if x.ndim == 2 else x)
    with tempfile.NamedTemporaryFile(suffix=".wav", delete=False) as t:
        wavfile.write(t.name, SR, (data * 32767).astype(np.int16))
        tmp = t.name
    path = os.path.join(OUT, name + ".ogg")
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", tmp, "-c:a", "libvorbis", "-q:a", str(quality),
                    "-map_metadata", "-1", path], check=True)
    os.unlink(tmp)
    print("  %-28s %5.2f s  %s" % (name + ".ogg", data.shape[0] / SR, "stéréo" if x.ndim == 2 else "mono"))


def oneshot(name, layers, peak_db=-1.0, dur=None, fout=0.06):
    x = mix(*layers)
    if dur:
        x = cut(x, dur)
    save_ogg(name, norm(fades(x, fout=fout), peak_db))


def P(folder, f):
    return trim(load(os.path.join(folder, f)))


# --- ennemis ----------------------------------------------------------------------------------------------------------

def enemies():
    print("Ennemis")
    # Faucheur : bois sec + lame courte (claque) ; choc de chair (masse) ; cri strident (préparation) ; mort criée
    blades = ["blade_01.ogg", "blade_02.ogg", "blade_03.ogg"]
    for i, (wood, st) in enumerate([("wood_hit_03.ogg", 2), ("wood_hit_04.ogg", 1), ("wood_hit_06.ogg", 3)]):
        oneshot("enemy_faucheur_hit_%d" % (i + 1), [
            (band(pitch(P(WOODMETAL, wood), st), 300), 0.0),
            (gain(band(cut(P(RPG, blades[i]), 0.12), 2500), -9), 0.004)], dur=0.24)
    for i, (f, st) in enumerate([("sfx100v2_wood_hit_01.ogg", -3), ("sfx100v2_wood_hit_02.ogg", -4),
                                 ("sfx100v2_hit_01.ogg", -2)]):
        oneshot("enemy_faucheur_body_%d" % (i + 1), [(band(pitch(P(SFX100B, f), st), 60, 3000), 0.0)], dur=0.22)
    for i, (f, st) in enumerate([("alien_03.ogg", -2), ("attack_03.ogg", -1), ("bug_04.ogg", -3)]):
        folder = CREA2 if f.startswith("attack") else CREA1
        oneshot("enemy_faucheur_voc_%d" % (i + 1), [(band(pitch(P(folder, f), st), 250), 0.0)], dur=0.6, fout=0.15)
    oneshot("enemy_faucheur_death_1", [
        (band(pitch(P(CREA2, "die_04.ogg"), -2), 200), 0.0),
        (gain(band(P(BREAK, "bfh1_wood_breaking_03.ogg"), 400), -4), 0.18),
        (gain(band(P(BREAK, "bfh1_wood_falling_02.ogg"), 300), -7), 0.32)], dur=1.1, fout=0.25)
    oneshot("enemy_faucheur_death_2", [
        (band(pitch(P(CREA2, "die_02.ogg"), -1), 200), 0.0),
        (gain(band(P(BREAK, "bfh1_wood_breaking_04.ogg"), 400), -4), 0.15),
        (gain(band(P(BREAK, "bfh1_breaking_03.ogg"), 300), -8), 0.3)], dur=1.1, fout=0.25)

    # Tireur : coquille creuse (pot) ; giclée visqueuse ; gargouillis avant le crachat ; mort qui se vide
    for i, (f, folder, st) in enumerate([("pot_01.ogg", SFX100, 1), ("pot_02.ogg", SFX100, 2),
                                         ("bfh1_glass_hit_01.ogg", BREAK, -7)]):
        oneshot("enemy_tireur_hit_%d" % (i + 1), [(band(pitch(P(folder, f), st), 400, 9000), 0.0)], dur=0.2)
    for i, f in enumerate(["slime_04.ogg", "slime_15.ogg", "slime_16.ogg"]):
        oneshot("enemy_tireur_body_%d" % (i + 1), [(band(pitch(P(SLIME, f), -3), 80, 6000), 0.0)], dur=0.24)
    for i, (f, folder, st) in enumerate([("spit_02.ogg", CREA1, -2), ("creature_slime_01.ogg", RPG, -3),
                                         ("burble_02.ogg", CREA1, -1)]):
        oneshot("enemy_tireur_voc_%d" % (i + 1), [(band(pitch(P(folder, f), st), 150), 0.0)], dur=0.7, fout=0.15)
    oneshot("enemy_tireur_death_1", [
        (band(pitch(P(CREA1, "burble_01.ogg"), -3), 120), 0.0),
        (gain(band(P(SLIME, "slime_09.ogg"), 100), -3), 0.12),
        (gain(band(pitch(P(SFX100, "pot_02.ogg"), -3), 200), -6), 0.05)], dur=1.1, fout=0.3)
    oneshot("enemy_tireur_death_2", [
        (band(pitch(P(RPG, "creature_slime_02.ogg"), -3), 120), 0.0),
        (gain(band(P(SLIME, "slime_10.ogg"), 100), -3), 0.1),
        (gain(band(pitch(P(SFX100, "pot_01.ogg"), -2), 200), -6), 0.03)], dur=1.1, fout=0.3)

    # Tank : plaque de tôle grave ; coup sourd lourd ; grognement grave ; mort : râle et armure qui s'effondre
    for i, (f, st) in enumerate([("metal_sheet_03.ogg", -4), ("metal_sheet_05.ogg", -5), ("metal_sheet_01.ogg", -3)]):
        oneshot("enemy_tank_hit_%d" % (i + 1), [
            (band(pitch(P(WOODMETAL, f), st), 150, 8000), 0.0),
            (gain(band(pitch(P(WOODMETAL, "metal_hit_03.ogg"), -3), 200), -6), 0.0)], dur=0.32, fout=0.12)
    for i, (f, st) in enumerate([("slam_02.ogg", -4), ("slam_04.ogg", -5), ("metal_08.ogg", -4)]):
        oneshot("enemy_tank_body_%d" % (i + 1), [(band(pitch(P(SFX100, f), st), 40, 2500), 0.0)], dur=0.34, fout=0.14)
    for i, (f, folder, st) in enumerate([("grunt_07.ogg", CREA2, -2), ("roar_04.ogg", CREA2, -2),
                                         ("troll_02.ogg", CREA1, -4)]):
        oneshot("enemy_tank_voc_%d" % (i + 1), [(band(pitch(P(folder, f), st), 50, 6000), 0.0)], dur=0.9, fout=0.2)
    oneshot("enemy_tank_death_1", [
        (band(pitch(P(RPG, "creature_die_01.ogg"), -2), 40), 0.0),
        (gain(band(pitch(P(BREAK, "bfh1_metal_falling_01.ogg"), -3), 100), -3), 0.35)], dur=1.6, fout=0.4)
    oneshot("enemy_tank_death_2", [
        (band(pitch(P(CREA2, "roar_06.ogg"), -3), 40), 0.0),
        (gain(band(pitch(P(BREAK, "bfh1_metal_falling_02.ogg"), -3), 100), -3), 0.3)], dur=1.6, fout=0.4)

    # Pétard : petite boîte en fer-blanc ; bruit sourd léger ; couinement aigu ; mort (avant la mèche) : couic et pop
    for i, (f, st) in enumerate([("metal_hit_01.ogg", 3), ("metal_hit_04.ogg", 2), ("metal_hit_05.ogg", 3)]):
        oneshot("enemy_petard_hit_%d" % (i + 1), [(band(pitch(P(WOODMETAL, f), st), 600), 0.0)], dur=0.16)
    for i, (f, folder, st) in enumerate([("plop_02.ogg", SFX100, -2), ("sfx100v2_hit_02.ogg", SFX100B, 1),
                                         ("bfh1_wood_hit_01.ogg", BREAK, 2)]):
        oneshot("enemy_petard_body_%d" % (i + 1), [(band(pitch(P(folder, f), st), 90, 5000), 0.0)], dur=0.16)
    for i, (f, st) in enumerate([("cute_04.ogg", 2), ("cute_05.ogg", 3), ("cute_09.ogg", 2)]):
        oneshot("enemy_petard_voc_%d" % (i + 1), [(band(pitch(P(CREA1, f), st), 300), 0.0)], dur=0.5, fout=0.12)
    oneshot("enemy_petard_death_1", [
        (band(pitch(P(CREA1, "cute_04.ogg"), 4), 300), 0.0),
        (gain(band(P(SFX100, "plop_02.ogg"), 100), -2), 0.12),
        (gain(band(pitch(P(WOODMETAL, "metal_hit_05.ogg"), 1), 500), -8), 0.13)], dur=0.8, fout=0.2)
    oneshot("enemy_petard_death_2", [
        (band(pitch(P(CREA1, "cute_09.ogg"), 4), 300), 0.0),
        (gain(band(P(SFX100, "plop_01.ogg"), 100), -2), 0.14),
        (gain(band(pitch(P(WOODMETAL, "metal_hit_01.ogg"), 1), 500), -8), 0.15)], dur=0.8, fout=0.2)


# --- ambiances --------------------------------------------------------------------------------------------------------

LOOP_S = 60.0
XFADE_S = 3.0


def bed(src, seconds, xf=0.4, stereo_offset=None):
    """Tapis de `seconds` s fait de répétitions d'une prise en fondus enchaînés, à départs tirés (graine fixe).
    Une prise mono devient stéréo : deux tirages différents à gauche et à droite (décorrélés)."""
    if src.ndim == 1:
        other = np.roll(src, len(src) // 3)
        return np.vstack([bed(np.vstack([src, src]), seconds, xf)[0], bed(np.vstack([other, other]), seconds, xf)[0]])
    n = int(seconds * SR)
    out = np.zeros((2, n + src.shape[-1]))
    seg = src.shape[-1]
    k = int(xf * SR)
    pos = 0
    while pos < n:
        start = int(RNG.integers(0, max(seg // 3, 1)))
        piece = src[:, start:].copy()
        if piece.shape[-1] < 2 * k:
            piece = src.copy()
        piece[:, :k] *= np.sqrt(np.linspace(0, 1, k))
        piece[:, -k:] *= np.sqrt(np.linspace(1, 0, k))
        out[:, pos:pos + piece.shape[-1]] += piece
        pos += piece.shape[-1] - k
    return out[:, :n]


def events_layer(sources, seconds, every, jitter, db, pan=0.7, rev=None):
    """Événements ponctuels (rafales, coups de marteau…) placés au hasard (graine fixe), panoramiqués."""
    n = int(seconds * SR)
    out = np.zeros((2, n + 10 * SR))
    t = float(RNG.uniform(0.5, every))
    while t < seconds:
        s = sources[int(RNG.integers(0, len(sources)))]
        p = float(RNG.uniform(-pan, pan))
        l, r = np.sqrt((1 - p) / 2), np.sqrt((1 + p) / 2)
        a = int(t * SR)
        mono = s if s.ndim == 1 else s.mean(axis=0)
        mono = gain(mono, db + float(RNG.uniform(-3, 1)))
        out[0, a:a + len(mono)] += mono * l
        out[1, a:a + len(mono)] += mono * r
        t += every + float(RNG.uniform(-jitter, jitter))
    out = out[:, :n + 4 * SR]
    if rev:
        out = reverb(out, *rev)
    # la queue qui dépasse revient au début : l'événement continue au raccord de la boucle
    head = out[:, :n].copy()
    tail = out[:, n:]
    head[:, :tail.shape[-1]] += tail[:, :n]
    return head


def rms_db(x):
    return 20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-12)


def at_rms(x, db):
    return x * 10 ** ((db - rms_db(x)) / 20)


def seamless(x):
    """Boucle sans clic : les `XFADE_S` dernières secondes sont fondues (à puissance constante) dans le début."""
    n = int(LOOP_S * SR)
    k = int(XFADE_S * SR)
    assert x.shape[-1] >= n + k
    out = x[:, :n].copy()
    w = np.linspace(0, 1, k)
    out[:, :k] = x[:, :k] * np.sqrt(w) + x[:, n:n + k] * np.sqrt(1 - w)
    return out


def ambience(name, layers, rms=-24.0):
    x = sum(layers)
    x = band(x, 30)
    out = at_rms(seamless(x), rms)
    peak = np.abs(out).max()
    if peak > 0.89:   # crête plafonnée à -1 dBFS
        out *= 0.89 / peak
    save_ogg(name, out, quality=3)
    print("    RMS %.1f dBFS, crête %.1f dBFS, saut au raccord %.4f" % (
        rms_db(out), 20 * np.log10(np.abs(out).max()), np.abs(out[:, 0] - out[:, -1]).max()))


def ambiences():
    print("Ambiances")
    total = LOOP_S + XFADE_S
    wind1 = load("wind/wind/Wind.ogg")
    wind2 = load("wind/wind/Wind2.ogg")
    whoosh = load("wind_woosh_loop.ogg", stereo=True)

    # Cour des Astres : grotte/vent bas + gouttes (bassins), rafales, rumeur de foule très lointaine
    dungeon = load("dungeon_ambient_1_0.ogg", stereo=True)
    crowd = load("crowd_shouting_0.ogg", stereo=True)
    crowd_far = reverb(band(crowd, 180, 700), 2.5, 0.6, 1500, seed=3)
    ambience("amb_cour", [
        at_rms(bed(dungeon, total, 2.0), -26),
        events_layer([band(wind1, 200, 5000), band(wind2, 200, 5000)], total, 9.0, 3.0, -10, 0.8),
        at_rms(bed(crowd_far, total, 2.0), -44),
    ], rms=-26.0)

    # Radôme 12 : vent de montagne fort et sifflant, bourdonnement d'appareils dans le dôme
    hum = load(os.path.join(LOOPS, "ambient_01.ogg"), stereo=True)
    machine = load(os.path.join(SFX100B, "sfx100v2_loop_machine_01.ogg"), stereo=True)
    ambience("amb_radome", [
        at_rms(bed(band(whoosh, 120), total, 1.0), -27),
        events_layer([band(wind1, 150), band(wind2, 150), band(pitch(wind1, 3), 300)], total, 6.0, 2.5, -6, 0.9),
        at_rms(bed(band(hum, 40, 2000), total, 1.0), -33),
        at_rms(bed(band(machine, 40, 1500), total, 1.0), -36),
    ], rms=-25.0)

    # La Fonderie : grondement de four, machines, coups de marteau au loin
    fire = load("fireplace.wav", stereo=True)
    roar = band(pitch(fire, -7), 30, 1200)
    mach2 = load(os.path.join(SFX100B, "sfx100v2_loop_machine_02.ogg"), stereo=True)
    mach8 = load(os.path.join(LOOPS, "machine_08.ogg"), stereo=True)
    hammers = [band(load(os.path.join(WOODMETAL, "hammer_0%d.ogg" % i)), 150, 6000) for i in range(1, 5)]
    ambience("amb_fonderie", [
        at_rms(bed(roar, total, 1.5), -27),
        at_rms(bed(band(fire, 800), total, 1.5), -40),
        at_rms(bed(band(mach2, 40, 4000), total, 1.0), -33),
        at_rms(bed(band(pitch(mach8, -5), 40, 2500), total, 0.5), -36),
        events_layer(hammers, total, 4.5, 1.5, -24, 0.6, rev=(1.6, 0.55, 3000, 7)),
    ], rms=-25.0)


def main():
    global OGA
    ap = argparse.ArgumentParser()
    ap.add_argument("--oga", required=True, help="dossier des archives OpenGameArt décompressées")
    ap.add_argument("--only", choices=["enemies", "ambiences"], default=None)
    a = ap.parse_args()
    OGA = os.path.expanduser(a.oga)
    if a.only in (None, "enemies"):
        enemies()
    if a.only in (None, "ambiences"):
        ambiences()


if __name__ == "__main__":
    main()
