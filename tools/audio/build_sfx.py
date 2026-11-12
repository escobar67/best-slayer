"""Monte les effets sonores de Best Slayer à partir des banques Sonniss GDC 2026 et Flame Sound « Free Cinematic SFX ».

Chaque événement de jeu (assets/data/audio.json) est une recette : extraits découpés dans les banques, superposés,
filtrés, transposés, avec une courte réverbération de « cour de pierre » pour les sons amples. Plusieurs variantes par
événement fréquent. Sortie : assets/audio/sfx/<événement>_<n>.wav (mono 48 kHz 16 bits ; stéréo pour l'interface).

    python3 tools/audio/build_sfx.py --bank ~/Downloads          # dossier contenant les .zip des banques
    python3 tools/audio/build_sfx.py --bank ~/Downloads --only hit,dash

Dépendances : numpy, scipy, soundfile, ffmpeg. Les fichiers bruts des banques ne vont jamais dans le dépôt
(licences : utilisation intégrée au jeu seulement) ; seul le résultat monté est versionné.
"""
import argparse, json, os, subprocess, sys, tempfile, zipfile
import numpy as np
import soundfile as sf
from scipy import signal

SR = 48000
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(ROOT, "assets", "audio", "sfx")
SOURCES = json.load(open(os.path.join(HERE, "sfx_sources.json"), encoding="utf-8"))
_cache = {}
BANK = ""
TMP = tempfile.mkdtemp(prefix="bs_sfx_")


# --- Sources ---------------------------------------------------------------------------------------------

def src(key):
    """Fichier de banque converti en mono 48 kHz (60 s max), mis en cache."""
    if key in _cache:
        return _cache[key]
    zip_name, member = SOURCES[key]
    raw = os.path.join(TMP, key + "_raw.wav")
    with zipfile.ZipFile(os.path.join(BANK, zip_name)) as z, open(raw, "wb") as f:
        f.write(z.read(member))
    conv = os.path.join(TMP, key + ".wav")
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", raw, "-t", "60", "-ar", str(SR), "-ac", "1",
                    "-c:a", "pcm_f32le", conv], check=True)
    os.remove(raw)
    x, _ = sf.read(conv, dtype="float32")
    _cache[key] = x
    return x


def env_db(x, win=0.01):
    n = int(SR * win)
    m = np.pad(x, (0, (-len(x)) % n))
    return 20 * np.log10(np.sqrt((m.reshape(-1, n) ** 2).mean(1) + 1e-12))


def segments(x, thr=-38.0, gap=0.08, minlen=0.04, win=0.01):
    """Coups distincts d'un fichier qui en contient plusieurs (début, fin en secondes)."""
    e = env_db(x, win)
    on = e > e.max() + thr
    out, i, n, g = [], 0, len(e), int(gap / win)
    while i < n:
        if on[i]:
            j = i
            while j < n and (on[j] or on[j:j + g].any()):
                j += 1
            if (j - i) * win >= minlen:
                out.append((i * win, j * win))
            i = j
        else:
            i += 1
    return out


# --- Traitements -------------------------------------------------------------------------------------------

def cut(key, start=0.0, length=None, seg=None, pre=0.005):
    """Extrait : soit [start, start+length], soit le segment n° `seg` détecté (coupé à `length` s si donné)."""
    x = src(key)
    if seg is not None:
        a, b = segments(x)[seg]
        start = max(a - pre, 0.0)
        length = min(length, b - start + 0.05) if length else b - start + 0.05
    a = int(start * SR)
    b = len(x) if length is None else min(len(x), a + int(length * SR))
    y = x[a:b].copy()
    # Fondu de sortie systématique : un extrait coupé net claque (clic audible)
    return fade(y, 0.002, min(0.25, 0.3 * len(y) / SR))


def at_peak(x, pre=0.01):
    """Recale un extrait pour que son point le plus fort arrive `pre` s après le début (réactivité des coups)."""
    k = int(np.argmax(np.abs(lp(x, 4000)))) - int(pre * SR)
    return x[max(k, 0):]


def fade(x, fin=0.002, fout=0.05):
    x = x.copy()
    n_in, n_out = min(int(fin * SR), len(x)), min(int(fout * SR), len(x))
    if n_in:
        x[:n_in] *= np.linspace(0, 1, n_in)
    if n_out:
        x[-n_out:] *= np.linspace(1, 0, n_out) ** 2
    return x


def gain(x, db):
    return x * (10 ** (db / 20))


def norm(x, peak_db=-1.0):
    p = np.abs(x).max()
    return x if p < 1e-9 else x * (10 ** (peak_db / 20) / p)


def hp(x, hz, order=2):
    return signal.sosfilt(signal.butter(order, hz, "highpass", fs=SR, output="sos"), x).astype("float32")


def lp(x, hz, order=2):
    return signal.sosfilt(signal.butter(order, hz, "lowpass", fs=SR, output="sos"), x).astype("float32")


def pitch(x, semitones):
    """Transposition par rééchantillonnage (change aussi la durée, comme un échantillonneur)."""
    if abs(semitones) < 1e-3:
        return x
    ratio = 2 ** (semitones / 12)
    up, down = 1000, int(round(1000 * ratio))
    g = np.gcd(up, down)
    return signal.resample_poly(x, up // g, down // g).astype("float32")


def rev(x):
    return x[::-1].copy()


def mix(*layers):
    """Superpose des couches (signal, décalage en s)."""
    n = max(int(o * SR) + len(s) for s, o in layers)
    out = np.zeros(n, dtype="float32")
    for s, o in layers:
        a = int(o * SR)
        out[a:a + len(s)] += s
    return out


_ir = None


def court(x, wet=0.18, size=0.9):
    """Réverbération courte de cour de pierre (réponse impulsionnelle synthétique, déterministe)."""
    global _ir
    if _ir is None or len(_ir) != int(size * SR):
        rng = np.random.default_rng(7)
        n = int(size * SR)
        t = np.arange(n) / SR
        ir = rng.standard_normal(n) * np.exp(-t / (size / 5.5))
        ir = lp(hp(ir.astype("float32"), 180), 5200)
        _ir = ir / np.sqrt((ir ** 2).sum())
    tail = signal.fftconvolve(x, _ir)[: len(x) + len(_ir)].astype("float32")
    dry = np.pad(x, (0, len(tail) - len(x)))
    return dry * (1 - wet * 0.5) + tail * wet


def trim_tail(x, thr=-60.0):
    e = env_db(x)
    keep = np.where(e > e.max() + thr)[0]
    end = (keep[-1] + 2) * int(SR * 0.01) if len(keep) else len(x)
    return x[:min(end, len(x))]


def finish(x, peak=-1.0, fout=0.04):
    return norm(fade(trim_tail(hp(x, 30)), 0.001, fout), peak)


# --- Recettes ---------------------------------------------------------------------------------------------
# Direction : Cour des Astres Morts. Le héros = acier + énergie cyan qui crépite ; Brèche = poings et cristal de Faille ;
# Sévère = braise ; Demain-9 = coups de pied vifs et temps qui se replie ; ennemis = carcasses minérales qui se brisent.

def crackle(length=0.22, db=-12.0, start=0.05):
    return gain(hp(fade(cut("arc15", start, length), 0.001, 0.08), 1800), db)


def r_hit(i):
    # Lame qui tranche et mord la cible + coup sourd du corps + crépitement d'énergie
    slice_ = cut("sword_cuts", seg=i, length=0.5)
    body = gain(hp(lp(cut("punch_body", seg=i % 4, length=0.35), 1400), 90), -11)
    return finish(mix((pitch(slice_, [0, 1.2, -0.8, 0.6][i]), 0), (body, 0.01),
                      (crackle(0.18, -14, 0.02 + 0.1 * i), 0.02)), fout=0.06)


def r_finisher(i):
    heavy = at_peak(cut("swing_thud", seg=i, length=0.75), 0.03)
    ring = gain(cut("sword_hit", 0.0, 0.9), -5)
    zap = gain(hp(fade(cut("elec_impact", 0.0, 0.7), 0.001, 0.25), 600), -9)
    return finish(court(mix((heavy, 0), (pitch(ring, [-2, -1, -3][i]), 0.03), (zap, 0.06)), 0.14), fout=0.15)


def r_blade_throw(i):
    w = at_peak(pitch(cut("metal_whoosh", 0.0, 0.7), [3, 4.5][i]), 0.05)
    air = gain(hp(cut("wind_whoosh", 0.0, 0.55), 900), -6)
    return finish(mix((w, 0), (air, 0.0), (crackle(0.25, -16, 0.3), 0.05)), fout=0.12)


def r_blade_catch(i):
    tap = pitch(cut("metal_tap", 0.1, 0.32), [0, 2][i])
    click = gain(cut("latch", 0.0, 0.2), -4)
    return finish(mix((click, 0), (tap, 0.004), (crackle(0.12, -15, 0.4), 0.0)))


def r_dash(i):
    w = at_peak(pitch(fade(cut("wind_whoosh", 0.05, 0.5), 0.02, 0.15), [2, 3, 1][i]), 0.025)
    sweep = gain(pitch(cut("woosh_sweep", 0.0, 0.3), [0, 1, -1][i]), -3)
    return finish(mix((w, 0), (sweep, 0.0)), fout=0.1)


def r_hurt(i):
    hit = at_peak(cut("anime_punch", 0.0, 0.4), 0.004)
    thud = gain(lp(at_peak(cut("punch_body", seg=(i + 2) % 4, length=0.35), 0.004), 900), -2)
    sting = gain(lp(cut("gore_smash", 0.0, 0.35), 3000), -8)
    return finish(mix((thud, 0), (pitch(hit, [-3, -4][i]), 0.0), (sting, 0.0)))


def r_enemy_die(i):
    pop = pitch(cut("anime_expl", 0.0, 0.7), [-2, 0, -4][i])
    crack = gain(hp(cut("ice_crushed", [0.25, 0.6, 1.0][i], 0.45), 500), -5)
    return finish(court(mix((pop, 0), (crack, 0.01)), 0.1), fout=0.2)


def loudest(key, rank, length, pre=0.004):
    """Le `rank`-ième transitoire le plus fort d'un long fichier (explosions, coups en série)."""
    x = src(key)
    e = env_db(x, 0.01)
    peaks = []
    for k in np.argsort(e)[::-1]:
        if all(abs(k - p) > 60 for p in peaks):
            peaks.append(k)
        if len(peaks) > rank:
            break
    start = max(peaks[rank] * 0.01 - 0.05, 0.0)
    return at_peak(cut(key, start, length + 0.1), pre)[: int(length * SR)]


def r_explosion(i):
    blast = fade(loudest("fireworks_near", i, 1.0), 0.001, 0.4)
    low = gain(lp(at_peak(cut("in_morph", 0.0, 1.4), 0.01), 220), -8)
    return finish(court(mix((low, 0), (gain(hp(blast, 120), 3), 0.0)), 0.16), fout=0.35)


def r_fuse_beep(i):
    b = pitch(cut("pop_high", 0.0, 0.12), 5)
    tick = gain(hp(cut("arc15", 0.4, 0.07), 3000), -10)
    return finish(mix((b, 0), (tick, 0)), peak=-3, fout=0.03)


def r_telegraph(i):
    # Souffle métallique inversé : monte et s'arrête net au moment du coup
    swell = fade(rev(cut("sword_hit", 0.0, 0.55)), 0.06, 0.004)
    low = gain(lp(rev(cut("in_short11", 0.1, 0.55)), 900), -10) * np.linspace(0, 1, int(0.55 * SR)) ** 2
    return finish(mix((swell, 0), (low, 0)), peak=-2, fout=0.01)


def r_level_up(i):
    shine = cut("anime_powerup", 0.0, 1.25)
    magic = gain(cut("magic_light", 0.0, 1.4), -6)
    return finish(court(mix((shine, 0), (magic, 0.03)), 0.2), fout=0.4)


def r_gem(i):
    g = pitch(cut("accept_glassy", 0.0, 0.25), 7)
    tw = gain(hp(cut("arp_twinkle", 0.0, 0.18), 3000), -10)
    return finish(mix((g, 0), (tw, 0.0)), peak=-3, fout=0.06)


def r_card_pick(i):
    return finish(mix((cut("accept_glassy", 0.0, 0.35), 0), (gain(cut("perc_snap", 0.0, 0.3), -5), 0.0)), fout=0.08)


def r_ultimate(i):
    charge = gain(hp(fade(cut("arc_pwr", 0.0, 0.7), 0.05, 0.12), 900), -7)
    boom = cut("in_bigbang", 0.0, 2.6)
    zap = gain(cut("elec_impact", 0.0, 1.6), -4)
    return finish(court(mix((boom, 0), (zap, 0.02), (charge, 0)), 0.18), fout=0.8)


def r_boss_slam(i):
    hit = at_peak(cut("fc_smacker", 0.0, 2.0), 0.01)
    sub = gain(lp(at_peak(cut("boom075", 0.0, 3.2), 0.02), 160), -1)
    debris = gain(hp(cut("woosh_debris", 0.1, 1.1), 400), -6)
    stone = gain(at_peak(cut("fc_avalanche", 0.4, 2.0), 0.01), -4)
    return finish(court(mix((sub, 0), (hit, 0.0), (stone, 0.0), (debris, 0.05)), 0.2), fout=0.7)


def r_shield_block(i):
    clang = at_peak(pitch(cut("sword_hit", 0.0, 0.8), [-4, -5][i]), 0.004)
    thud = gain(at_peak(cut("metal_thud_ring", 0.0, 0.8), 0.004), -4)
    return finish(mix((thud, 0), (clang, 0.0)), fout=0.25)


def r_reflect(i):
    ting = pitch(cut("metal_tap", 0.1, 0.3), 3)
    snap = gain(cut("whip", 0.1, 0.4), -6)
    return finish(mix((ting, 0), (snap, 0.01), (crackle(0.25, -10, 0.15), 0.0)), fout=0.1)


def r_wave_start(i):
    # Cloche de la cour + cuivre sombre : le combat reprend
    x = src("church_near")
    a, _ = segments(x)[0]
    bell = at_peak(cut("church_near", a, 3.4), 0.01)[: int(2.6 * SR)]
    horn = gain(lp(cut("horn_braam67", 0.0, 2.4), 2500), -9)
    return finish(mix((bell, 0), (horn, 0.0)), peak=-2, fout=0.9)


def r_breche_garde(i):
    clamp = cut("latch", 0.0, 0.25)
    plate = gain(at_peak(cut("metal_thud_ring", 0.0, 0.7), 0.004), -2)
    shard = gain(hp(cut("glass_whoosh", 1.0, 0.35), 2500), -12)
    return finish(mix((plate, 0), (clamp, 0.0), (shard, 0.03)), fout=0.2)


def r_breche_lance(i):
    shards = at_peak(cut("glass_whoosh", 0.1, 1.0), 0.06)
    rift = gain(pitch(cut("elec_impact", 0.0, 1.1), -5), -5)
    return finish(court(mix((shards, 0), (rift, 0.08)), 0.15), fout=0.3)


def r_breche_coup(i):
    fist = at_peak(cut("punch_body", seg=i, length=0.4), 0.004)
    snap = gain(at_peak(pitch(cut("anime_punch", 0.0, 0.35), [-1, 1, -2][i]), 0.004), -5)
    shard = gain(hp(cut("ice_crushed", 0.3 + 0.3 * i, 0.2), 2500), -14)
    return finish(mix((fist, 0), (snap, 0.0), (shard, 0.01)))


def r_severe_braise(i):
    return finish(court(at_peak(cut("fire_whoosh", 0.0, 1.9), 0.08), 0.12), fout=0.4)


def r_severe_coup(i):
    slice_ = gain(at_peak(cut("sword_slice_td", 0.0, 0.8), 0.02), -2)
    ember = gain(hp(fade(at_peak(cut("fire_whoosh", 0.0, 1.2), 0.02)[: int(0.5 * SR)], 0.01, 0.2), 300), -6)
    return finish(mix((pitch(slice_, [1, 0, 2][i]), 0), (ember, 0.0)), fout=0.15)


def r_severe_couronne(i):
    fire = cut("fire_whoosh", 0.0, 1.9)
    boom = gain(cut("in_cavern", 0.0, 2.2), -3)
    return finish(court(mix((boom, 0), (fire, 0.0)), 0.2), fout=0.7)


def r_demain_dash(i):
    glitch = gain(hp(cut("glitch_err", [0.4, 1.3, 2.2][i], 0.18), 1200), -6)
    air = at_peak(pitch(cut("woosh_sweep", 0.0, 0.3), 2), 0.02)
    return finish(mix((air, 0), (glitch, 0.02)), fout=0.06)


def r_demain_echo(i):
    # Le temps se replie : tic d'horloge, souffle inversé, retour
    tick = cut("clock1", seg=2, length=0.15)
    back = gain(fade(rev(cut("rapid_chord", 0.0, 0.6)), 0.05, 0.005), -4)
    return finish(court(mix((back, 0), (tick, 0.6), (gain(tick, -8), 0.78)), 0.2), fout=0.3)


def r_demain_coup(i):
    kick = at_peak(pitch(cut("anime_punch", 0.0, 0.36), [2, 3, 1][i]), 0.004)
    snap = gain(cut("whip", 0.12, 0.3), -9)
    return finish(mix((kick, 0), (snap, 0.0)))


RECIPES = {
    "hit": (r_hit, 4), "finisher": (r_finisher, 3), "blade_throw": (r_blade_throw, 2), "blade_catch": (r_blade_catch, 2),
    "dash": (r_dash, 3), "hurt": (r_hurt, 2), "enemy_die": (r_enemy_die, 3), "explosion": (r_explosion, 3),
    "fuse_beep": (r_fuse_beep, 1), "telegraph": (r_telegraph, 1), "level_up": (r_level_up, 1), "gem": (r_gem, 1),
    "card_pick": (r_card_pick, 1), "ultimate": (r_ultimate, 1), "boss_slam": (r_boss_slam, 1),
    "shield_block": (r_shield_block, 2), "reflect": (r_reflect, 1), "wave_start": (r_wave_start, 1),
    "breche_garde": (r_breche_garde, 1), "breche_lance": (r_breche_lance, 1), "breche_coup": (r_breche_coup, 3),
    "severe_braise": (r_severe_braise, 1), "severe_coup": (r_severe_coup, 3), "severe_couronne": (r_severe_couronne, 1),
    "demain_dash": (r_demain_dash, 3), "demain_echo": (r_demain_echo, 1), "demain_coup": (r_demain_coup, 3),
}


def main():
    global BANK
    ap = argparse.ArgumentParser()
    ap.add_argument("--bank", default=os.path.expanduser("~/Downloads"))
    ap.add_argument("--only", default="")
    a = ap.parse_args()
    BANK = os.path.expanduser(a.bank)
    only = [s for s in a.only.split(",") if s]
    os.makedirs(OUT, exist_ok=True)
    manifest = {}
    for name, (fn, count) in RECIPES.items():
        if only and name not in only:
            continue
        files = []
        for i in range(count):
            x = np.clip(fn(i), -1, 1)
            fname = "%s_%d.wav" % (name, i + 1)
            sf.write(os.path.join(OUT, fname), x, SR, subtype="PCM_16")
            files.append(fname)
            print("%-22s %.2f s" % (fname, len(x) / SR))
        manifest[name] = files
    json.dump(manifest, open(os.path.join(HERE, "sfx_manifest.json"), "w"), indent=1, sort_keys=True)


if __name__ == "__main__":
    main()
