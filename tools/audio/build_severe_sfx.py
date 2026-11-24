"""Monte TOUS les sons de Sévère en « feu magique » (2026-11-24, demande de Juan David : « le sound design de Sévère
ne correspond pas trop au personnage » → « feu, mais plutôt magique »).

Avant, ses sons n'étaient que du feu de forge en synthèse (souffles, ronflements, crépitements, et deux sons faits à
89 % de grave). Sévère est une prêtresse austère qui lévite, drapée de velours, armée d'éclats d'obsidienne : son feu
est un SORTILÈGE, pas un incendie. Chaque son garde donc une flamme, mais accordée et tenue :

- la flamme CHANTE : le souffle de feu passe dans un résonateur accordé (filtre en peigne) sur une note ;
- une CLOCHE DE VERRE marque chaque coup (partiels de cloche, synthèse), accordée en ré mineur — la gamme de Sévère :
  ré, mi, fa, sol, la, do ; les gros coups posent l'accord ré-la, l'ultime monte l'arpège ré-la-ré ;
- des SCINTILLEMENTS suivent les éclats (banque), des ASPIRATIONS précèdent les gros sorts (souffles inversés) ;
- le VELOURS de la robe s'entend quand elle s'élève, glisse ou se pose ; l'OBSIDIENNE se fend quand ses croissants
  se séparent (verre brisé, transposé) ;
- le grave est court et rare : elle ne cogne pas, elle consume.

Sources (les fichiers bruts ne vont pas dans le dépôt, seul le résultat monté est versionné) :
- « SFX Kit » de Wyzowl, CC0 (github.com/wyzowl/sfx-kit) : souffles, scintillements, aspirations, montées, zips, booms ;
- « Oculus Audio Pack 01 » d'Oculus VR, LLC, CC BY 4.0 (github.com/facebookincubator/meta-open-sound, release
  oculus-audio-pack-v1.0.0, archive WAV) : verre brisé, mouvements de tissu ;
- synthèse maison (numpy) : flamme, cloche de verre, résonateur, braises.

    python3 tools/audio/build_severe_sfx.py --bank ~/banques/oculus-wav.zip --kit ~/banques/wyzowl/sfx-kit
    python3 tools/audio/build_severe_sfx.py --bank … --kit … --only severe_swing,severe_impact

Sortie : assets/audio/sfx/severe_*.wav (mono 48 kHz 16 bits), mêmes noms qu'avant. Déterministe.
Dépendances : numpy, scipy, soundfile.
"""
import argparse, os, sys, zipfile
import numpy as np
import soundfile as sf
from scipy import signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, fade, gain, hp, lp, pitch, rev, mix, court, finish, at_peak  # noqa: E402
import build_attack_sfx as ba  # noqa: E402  (banque Oculus, flamme et braises en synthèse)
from build_attack_sfx import bank, cut, sub, crack, flame_whoosh, crackle, fwoomp, roar, snap  # noqa: E402

# Gamme de Sévère : ré mineur (Hz)
D3, A3 = 146.83, 220.0
D4, E4, F4, G4, A4, C5 = 293.66, 329.63, 349.23, 392.0, 440.0, 523.25
D5, E5, F5, A5 = 587.33, 659.25, 698.46, 880.0

_kit_dir = ""
_kit_cache = {}


def kit(rel):
    """Un son du SFX Kit de Wyzowl (chemin sous `sounds/`, sans extension), en mono 48 kHz."""
    if rel not in _kit_cache:
        data, sr = sf.read(os.path.join(_kit_dir, "sounds", rel + ".wav"), dtype="float32", always_2d=True)
        x = data.mean(axis=1)
        if sr != SR:
            x = signal.resample_poly(x, SR, sr).astype("float32")
        _kit_cache[rel] = x
    return _kit_cache[rel].copy()


def head(x, dur):
    return x[: int(dur * SR)].copy()


def bell(hz, dur=0.6, bright=1.0, seed=0):
    """Cloche de verre : partiels de cloche (1 ; 2 ; 2,76 ; 4,07 ; 5,4) qui s'éteignent, les aigus plus vite.
    Attaque douce de 2 ms : elle tinte, elle ne claque pas."""
    t = np.arange(int(dur * SR)) / SR
    x = np.zeros_like(t)
    for i, (ratio, amp) in enumerate(((1.0, 0.6), (2.0, 0.6), (2.76, 0.55), (4.07, 0.4 * bright), (5.4, 0.28 * bright))):
        x += amp * np.sin(2 * np.pi * hz * ratio * t + seed + i * 1.7) * np.exp(-t / (dur * (0.34 - 0.055 * i)))
    return fade((x * np.clip(t / 0.002, 0, 1)).astype("float32"), 0.0005, dur * 0.35)


def sing(x, hz, feedback=0.9):
    """Fait chanter un bruit : résonateur en peigne accordé sur `hz` (la flamme prend une note)."""
    d = max(int(round(SR / hz)), 2)
    a = np.zeros(d + 1)
    a[0], a[d] = 1.0, -feedback
    y = signal.lfilter([1.0], a, x).astype("float32")
    return y * (np.abs(x).max() / max(np.abs(y).max(), 1e-9))


def swell(x, dur):
    """Montée : le son joué à l'envers, coupé à `dur` (il enfle jusqu'à son attaque)."""
    return fade(rev(head(x, dur)), dur * 0.5, 0.004)


def velvet(take, start, dur, semis=0.0):
    """Velours de la robe : mouvement de tissu de la banque, débarrassé de son grave."""
    return fade(hp(pitch(cut(bank("CLOTHMvmt_ClothingMovement", take), start, dur * 2 ** (semis / 12)), semis), 220), 0.01, dur * 0.4)


# --- Attaques -----------------------------------------------------------------------------------------------------

def severe_swing(v):
    """Lancer d'un croissant : un souffle d'air léger, la flamme qui chante sur une note, un scintillement."""
    note = [D5, F5, C5, E5][v]
    air = fade(hp(pitch(kit("swishes-and-zips/swish-soft"), [3, 5, 1, 4][v]), 450), 0.003, 0.12)
    flame = sing(flame_whoosh(0.3, 520, 2400, 900, spin=[21.0, 25.0, 19.0, 23.0][v], seed=v, early=0.55), note / 2, 0.88)
    spark = fade(head(pitch(kit("shimmers/shimmer-short-sparkle"), [0, 2, -2, 3][v]), 0.3), 0.005, 0.2)
    return finish(mix((gain(head(air, 0.3), -2), 0.0), (gain(hp(flame, 320), -7), 0.0), (gain(spark, -13), 0.04)), -2.0)


def severe_impact(v):
    """Croissant qui touche : la braise éclate (claquement), bouffée de flamme claire, la cloche de verre tinte."""
    note = [A4, D5, F5, C5][v]
    return finish(mix((gain(snap(v, 2200), -3), 0.0),
                      (gain(hp(fwoomp(0.24, v, 1.3), 220), -3), 0.001),
                      (gain(bell(note, 0.34, 1.0, v), -9), 0.0),
                      (gain(sub(170, 85, 0.08), -15), 0.0),
                      (gain(fade(head(kit("shimmers/shimmer-short-sparkle"), 0.24), 0.004, 0.18), -10), 0.01)), -1.0, 0.06)


def severe_coup(v):
    """Coup léger de secours (même famille que l'impact, autres notes)."""
    note = [G4, A4, C5][v]
    return finish(mix((gain(snap(20 + v, 2000), -3), 0.0), (gain(hp(fwoomp(0.2, 20 + v, 1.3), 240), -3), 0.001),
                      (gain(bell(note, 0.3, 0.9, 20 + v), -9), 0.0)), -1.5, 0.06)


def severe_finisher(v):
    """Les croissants se séparent : l'obsidienne se fend, deux souffles s'écartent, l'accord ré-la sonne."""
    glass = at_peak(bank("GLASBrk_WindowPaneSmallBreak", 1), 0.004)
    glass = fade(hp(pitch(head(glass, 0.5), [-5, -3, -7][v]), 500), 0.0005, 0.25)
    w1 = fade(hp(pitch(kit("whooshes/whoosh-fast-soft"), 3), 300), 0.004, 0.2)
    w2 = sing(fade(hp(pitch(kit("whooshes/whoosh-fast-soft"), 6 + v), 350), 0.004, 0.2), D4, 0.82)
    boom = fade(lp(head(kit("booms-and-bass/boom-hit-soft"), 0.5), 260), 0.001, 0.3)
    t0 = 0.06
    dry = mix((gain(head(w1, 0.45), -4), 0.0), (gain(head(w2, 0.45), -7), 0.04),
              (gain(head(glass, 0.4), -9), t0), (gain(snap(40 + v, 1800), -7), t0),
              (gain(hp(fwoomp(0.5, 40 + v, 1.3), 200), -2), t0), (gain(crackle(0.6, 60, 50 + v), -12), t0 + 0.05),
              (gain(bell(D4, 0.95, 0.9, v), -8), t0), (gain(bell(A4, 0.8, 0.9, 3 + v), -12), t0 + 0.02),
              (gain(boom, -12), t0),
              (gain(fade(head(kit("shimmers/shimmer-medium-bright"), 0.8), 0.006, 0.4), -8), t0 + 0.03))
    return finish(court(dry, 0.16, 0.9), -1.0, 0.14)


def severe_thrust(v):
    """Éventail d'éclats (coup chargé) : l'air est aspiré, puis cinq éclats partent en montant la gamme."""
    suck = kit("reverse-whooshes/reverse-whoosh-short-" + ("soft" if v == 0 else "strong"))
    k = int(np.argmax(np.abs(suck)))
    suck = fade(suck[max(k - int(0.26 * SR), 0): k + int(0.01 * SR)], 0.08, 0.008)
    t0 = len(suck) / SR - 0.01
    layers = [(gain(suck, -7), 0.0), (gain(snap(70 + v, 2000), -6), t0),
              (gain(hp(fwoomp(0.28, 70 + v, 1.3), 240), -3), t0), (gain(bell(D5, 0.5, 1.0, v), -11), t0)]
    for i, semis in enumerate((0, 2, 3, 5, 7)):   # ré, mi, fa, sol, la
        z = fade(hp(pitch(kit("swishes-and-zips/zip-out-soft"), semis + v), 500), 0.002, 0.08)
        layers.append((gain(head(z, 0.2), -6 - i * 0.6), t0 + 0.012 + i * 0.03))
    layers.append((gain(fade(head(kit("shimmers/shimmer-short-sparkle"), 0.45), 0.005, 0.3), -8), t0 + 0.05))
    return finish(court(mix(*layers), 0.1, 0.6), -1.0, 0.1)


def severe_plunge(v, tail=1.0):
    """Frappe céleste (attaque aérienne) : le sort s'abat. Coup sourd et bref, flamme, cloche grave ré-la, braises."""
    boom = fade(lp(head(kit("booms-and-bass/boom-hit-medium"), 0.7), 380), 0.001, 0.4)
    dry = mix((gain(snap(110 + v, 1600), -7), 0.0), (gain(boom, -8), 0.0),
              (gain(hp(fwoomp(0.7, 110 + v, 1.2), 160), -1), 0.001), (gain(roar(0.8 * tail, 200, 1600, 8, 10 + v), -12), 0.02),
              (gain(bell(D3 * 2 ** (v * 0.0), 1.2 * tail, 0.8, v), -6), 0.0), (gain(bell(A3, 1.0 * tail, 0.8, 2 + v), -12), 0.02),
              (gain(crack(0.32, 30 + v), -11), 0.02),
              (gain(fade(head(kit("shimmers/shimmer-long-soft"), 1.0 * tail), 0.01, 0.5), -8), 0.05),
              (gain(crackle(0.9 * tail, 55, 120 + v), -11), 0.1))
    return finish(court(dry, 0.2, 0.9), -1.0, 0.18)


def severe_onde(_v):
    """Onde de l'attaque aérienne (son de secours) : la Frappe céleste, plus courte."""
    return severe_plunge(1, 0.6)


def severe_ult_windup(_v):
    """Couronne ardente, préparation (0,36 s) : le sort enfle. Montée aspirée, cloche à l'envers, scintillement."""
    r = kit("risers-and-fallers/riser-1s-soft")
    k = int(np.argmax(np.abs(r)))
    rise = fade(r[max(k - int(0.36 * SR), 0): k], 0.12, 0.006)
    return finish(mix((gain(rise, -3), 0.0), (gain(swell(bell(A4, 0.5, 1.0), 0.36), -11), 0.0),
                      (gain(swell(kit("shimmers/shimmer-short-soft"), 0.34), -11), 0.02),
                      (gain(sing(rev(flame_whoosh(0.3, 320, 1500, 500, seed=150)), D4, 0.85), -9), 0.05)), -3.0, 0.02)


def severe_ult_release(v):
    """Couronne ardente, déclenchement : la couronne s'ouvre. L'arpège ré-la-ré monte, la vague de feu chante et
    s'éloigne, pluie de scintillements. Le grave est bref."""
    boom = fade(lp(head(kit("booms-and-bass/boom-hit-strong"), 0.9), 340), 0.001, 0.5)
    layers = [(gain(boom, -7), 0.0), (gain(hp(fwoomp(0.9, 160 + v, 1.3), 150), -1), 0.0),
              (gain(roar(1.2, 200, 1800, 6, 20 + v), -8), 0.03),
              (gain(bell(D4, 1.5, 0.9, v), -8), 0.0), (gain(bell(A4, 1.3, 0.9, 1 + v), -11), 0.05),
              (gain(bell(D5, 1.1, 1.0, 2 + v), -13), 0.1)]
    for i, semis in enumerate((0, 3, 7)):   # la vague : trois souffles qui s'éloignent en montant
        w = fade(hp(pitch(kit("whooshes/whoosh-slow-soft"), semis + v), 260), 0.01, 0.3)
        w = sing(head(w, 0.7), [D4, F4, A4][i], 0.8)
        layers.append((gain(w, -8 - i), 0.04 + i * 0.08))
    layers.append((gain(fade(head(kit("shimmers/shimmer-long-bright"), 1.5), 0.01, 0.7), -6), 0.05))
    layers.append((gain(crackle(1.2, 60, 180 + v), -11), 0.1))
    return finish(court(mix(*layers), 0.24, 1.2), -1.0, 0.28)


# --- Compétence et ultime : sons tenus ----------------------------------------------------------------------------

def severe_braise(_v):
    """Sceau de braise (pose et pulsations) : une braise qui bat. Bouffée douce, cloche ré-fa, grésillement."""
    dry = mix((gain(hp(fwoomp(0.45, 200, 1.2), 180), -2), 0.0), (gain(bell(D4, 0.9, 0.8, 5), -9), 0.0),
              (gain(bell(F4, 0.7, 0.8, 6), -14), 0.03), (gain(sub(120, 60, 0.2), -14), 0.0),
              (gain(fade(head(kit("shimmers/shimmer-medium-soft"), 0.8), 0.01, 0.4), -9), 0.04),
              (gain(crackle(0.8, 50, 210), -11), 0.06))
    return finish(court(dry, 0.14, 0.8), -1.5, 0.15)


def severe_couronne(_v):
    """Couronne (zone qui s'embrase) : le cercle s'allume. Cloche qui enfle, accord ré-la tenu, flamme qui chante."""
    hold = sing(roar(1.5, 160, 1100, 5, 30), D3, 0.86)
    dry = mix((gain(swell(bell(D4, 0.5, 0.9), 0.3), -11), 0.0),
              (gain(hp(fwoomp(0.7, 220, 1.2), 170), -2), 0.28),
              (gain(bell(D4, 1.6, 0.85, 7), -8), 0.28), (gain(bell(A4, 1.4, 0.85, 8), -12), 0.32),
              (gain(fade(hold, 0.05, 0.8), -10), 0.3),
              (gain(fade(head(kit("shimmers/shimmer-long-soft"), 1.5), 0.01, 0.8), -8), 0.3),
              (gain(crackle(1.4, 50, 230), -11), 0.4))
    return finish(court(dry, 0.2, 1.1), -1.5, 0.3)


# --- Lévitation ---------------------------------------------------------------------------------------------------

def severe_envol(_v):
    """Elle s'élève : le velours se soulève, un souffle monte, un scintillement enfle."""
    up = fade(hp(pitch(kit("whooshes/whoosh-slow-soft"), 5), 350), 0.05, 0.25)
    return finish(mix((gain(velvet(1, 0.05, 0.45, -2), -4), 0.0), (gain(head(up, 0.55), -7), 0.02),
                      (gain(swell(kit("shimmers/shimmer-short-soft"), 0.4), -11), 0.05),
                      (gain(bell(A4, 0.45, 0.8, 9), -19), 0.38)), -2.0, 0.1)


def severe_pose(_v):
    """Elle se pose : le velours retombe, une note basse et douce."""
    return finish(mix((gain(velvet(2, 0.05, 0.36, -4), -3), 0.0), (gain(bell(D4, 0.4, 0.6, 10), -16), 0.05),
                      (gain(fade(head(kit("shimmers/shimmer-short-soft"), 0.3), 0.01, 0.2), -11), 0.06)), -2.0, 0.08)


def severe_glisse(_v):
    """Glissement (dash) : la robe file, un souffle vif, la flamme chante une note, scintillement."""
    air = fade(hp(pitch(kit("swishes-and-zips/swish-medium"), 2), 320), 0.004, 0.14)
    flame = sing(flame_whoosh(0.3, 420, 2000, 700, seed=240, early=0.5), D4, 0.86)
    return finish(mix((gain(velvet(3, 0.02, 0.3, 3), -5), 0.0), (gain(head(air, 0.32), -3), 0.0),
                      (gain(hp(flame, 300), -9), 0.0),
                      (gain(fade(head(kit("shimmers/shimmer-short-sparkle"), 0.28), 0.005, 0.2), -10), 0.05)), -2.0, 0.08)


def severe_outils(_v):
    """Elle lance ses éclats depuis les airs : trois traits qui montent ré-fa-la, tintement de verre."""
    layers = []
    for i, semis in enumerate((0, 3, 7)):
        z = fade(hp(pitch(kit("swishes-and-zips/zip-out-medium"), semis), 500), 0.002, 0.08)
        layers.append((gain(head(z, 0.2), -4 - i), i * 0.045))
    layers.append((gain(bell(D5, 0.28, 1.0, 11), -12), 0.0))
    layers.append((gain(fade(head(kit("shimmers/shimmer-short-sparkle"), 0.3), 0.004, 0.2), -9), 0.06))
    return finish(mix(*layers), -2.0, 0.08)


def severe_charge(_v):
    """Coup chargé prêt : deux cloches de verre qui montent (la, ré) et un scintillement — « le sort est armé »."""
    return finish(mix((gain(bell(A4, 0.3, 1.0, 12), -4), 0.0), (gain(bell(D5, 0.4, 1.0, 13), -3), 0.07),
                      (gain(fade(head(kit("shimmers/shimmer-short-sparkle"), 0.35), 0.005, 0.25), -11), 0.07)), -2.0, 0.1)


RECIPES = {
    "severe_swing": (severe_swing, 4),
    "severe_impact": (severe_impact, 4),
    "severe_coup": (severe_coup, 3),
    "severe_finisher": (severe_finisher, 3),
    "severe_thrust": (severe_thrust, 2),
    "severe_plunge": (severe_plunge, 2),
    "severe_onde": (severe_onde, 1),
    "severe_ult_windup": (severe_ult_windup, 1),
    "severe_ult_release": (severe_ult_release, 2),
    "severe_braise": (severe_braise, 1),
    "severe_couronne": (severe_couronne, 1),
    "severe_envol": (severe_envol, 1),
    "severe_pose": (severe_pose, 1),
    "severe_glisse": (severe_glisse, 1),
    "severe_outils": (severe_outils, 1),
    "severe_charge": (severe_charge, 1),
}


def main():
    global _kit_dir
    ap = argparse.ArgumentParser()
    ap.add_argument("--bank", required=True, help="archive WAV de l'Oculus Audio Pack 01")
    ap.add_argument("--kit", required=True, help="dossier du SFX Kit de Wyzowl (clone de github.com/wyzowl/sfx-kit)")
    ap.add_argument("--only", default="")
    args = ap.parse_args()
    ba._zip = zipfile.ZipFile(os.path.expanduser(args.bank))
    for n in ba._zip.namelist():
        ba._names[os.path.basename(n)] = n
    _kit_dir = os.path.expanduser(args.kit)
    only = [s for s in args.only.split(",") if s]
    for event, (fn, count) in RECIPES.items():
        if only and event not in only:
            continue
        for v in range(count):
            x = fn(v)
            name = "%s_%d.wav" % (event, v + 1)
            sf.write(os.path.join(OUT, name), x, SR, subtype="PCM_16")
            print("%-24s %.2f s  crête %.1f dB" % (name, len(x) / SR, 20 * np.log10(np.abs(x).max() + 1e-9)))


if __name__ == "__main__":
    main()
