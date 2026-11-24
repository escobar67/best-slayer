"""Monte les sons d'attaque AAA de Brèche (2026-11-24) — un fichier par héros, sur le modèle de build_severe_sfx.py.

Identité NOBLE (Juan David : « un vrai protecteur », référence Galio ; « une vague d'énergie provoquée par ses
remparts volants ») : le poids des remparts de pierre qui volent (souffle grave d'une masse lancée, choc de pierre à
l'impact) et la VAGUE d'énergie qu'ils libèrent (souffle large qui s'éloigne, résonance de partiels voisins qui battent,
comme une pierre qui chante). Aucun métal (≠ Fantassin), aucun feu (≠ Sévère).
Synthèse maison seule : la banque Oculus n'était pas accessible depuis la session planifiée (dépôt source non
autorisé) ; les bruits de base (souffle, crépitement, claquement, grave) viennent de build_attack_sfx.py.

    python3 tools/audio/build_breche_sfx.py
    python3 tools/audio/build_breche_sfx.py --only breche_swing,breche_quake

Sortie : assets/audio/sfx/<événement>_<n>.wav (mono 48 kHz 16 bits). Déterministe (graines fixes).
Contrôle au spectre : python3 tools/audio/check_attack_sfx.py breche_
Dépendances : numpy, scipy, soundfile.
"""
import argparse, os, sys
import numpy as np
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, fade, gain, rev, mix, court, finish  # noqa: E402
from build_attack_sfx import bp, sub, crack, crackle, flame_whoosh, thud, snap  # noqa: E402


def resonance(dur=0.5, f0=880.0, f1=330.0, beat=5.5, seed=0, rise=False):
    """Résonance de la vague : trois partiels voisins qui battent et glissent (vers le grave, ou vers l'aigu si `rise`),
    voilés d'un souffle — la signature de Brèche."""
    r = np.random.default_rng(1500 + seed)
    n = int(dur * SR)
    t = np.arange(n) / SR
    k = t / dur
    f = (f1 + (f0 - f1) * k ** 0.7) if rise else (f1 + (f0 - f1) * np.exp(-k * 3.0))
    x = np.zeros(n, dtype="float32")
    for i, det in enumerate((1.0, 1.0 + beat / f0, 1.5 - beat / f0)):
        ph = 2 * np.pi * np.cumsum(f * det) / SR + r.random() * 6.28
        x += (np.sin(ph) / (1.0 + i * 0.8)).astype("float32")
    air = bp(r.standard_normal(n).astype("float32"), 1500, 6000) * 0.12
    env = (k ** 1.6) if rise else np.exp(-k * 2.2)
    return fade(((x * 0.6 + air) * env).astype("float32"), 0.01, dur * 0.25)


def mass_whoosh(dur=0.3, seed=0, lo=180.0, hi=950.0):
    """Souffle d'une masse lancée (rempart) ou d'une vague qui part : plus grave et plus large que celui d'une lame."""
    return flame_whoosh(dur, lo, hi, lo * 1.6, spin=0.0, seed=2000 + seed, early=0.6)


def wave_out(dur=0.5, seed=0, count=3, gap=0.06):
    """Vague d'énergie qui s'éloigne : souffles larges décalés, de plus en plus doux."""
    layers = []
    for i in range(count):
        layers.append((gain(mass_whoosh(dur, seed * 7 + i, 220 + i * 25, 1300 - i * 120), -2 - i * 2.0), i * gap))
    return mix(*layers)


def breche_swing(v):
    """Rempart lancé (combo) : souffle grave de la masse qui part, petite résonance qui la suit."""
    return finish(mix((gain(mass_whoosh(0.3, v, [190, 210, 175, 200][v], [900, 1050, 850, 980][v]), 0), 0.0),
                      (gain(resonance(0.32, [700, 760, 660, 720][v], 300, 6.0, v), -14), 0.03),
                      (gain(snap(30 + v, 2600), -20), 0.0)), -2.0)


def breche_impact(v):
    """Rempart qui touche : claquement de pierre, choc sourd, grave court, petite vague qui part."""
    return finish(mix((gain(snap(40 + v, [900, 1100, 800, 1000][v]), -5), 0.0),
                      (gain(thud(0.18, 40 + v), 0), 0.0),
                      (gain(crack(0.12, 50 + v), -10), 0.004),
                      (gain(sub(120, 55, 0.16), -13), 0.0),
                      (gain(mass_whoosh(0.24, 60 + v, 260, 1400), -9), 0.01),
                      (gain(resonance(0.3, 620, 260, 7.0, 10 + v), -13), 0.02)), -1.0, 0.06)


def breche_finisher(v):
    """Les deux remparts convergent (finisher) : deux souffles qui se rejoignent, la résonance monte."""
    a = mass_whoosh(0.34, 60 + v, 170, 850)
    b = mass_whoosh(0.34, 70 + v, 200, 1000)
    return finish(mix((gain(a, -1), 0.0), (gain(b, -2), 0.04),
                      (gain(resonance(0.36, 900, 420, 5.0, 20 + v, rise=True), -10), 0.0)), -1.5, 0.05)


def breche_quake(v):
    """Vague d'énergie (convergence, attaque en dash, Chute du rempart) : choc, puis la vague part en soufflant."""
    dry = mix((gain(snap(80 + v, 900), -6), 0.0), (gain(thud(0.3, 80 + v), 0), 0.0),
              (gain(sub(130, 38, 0.5, 2.0), -14), 0.0), (gain(wave_out(0.55, 10 + v), -2), 0.01),
              (gain(crackle(0.6, 40, 300 + v), -18), 0.1),
              (gain(resonance(0.7, 520, 180, 4.0, 30 + v), -9), 0.03))
    return finish(court(dry, 0.18, 0.9), -1.0, 0.15)


def breche_thrust(v):
    """Poussée des remparts (coup chargé) : l'air est aspiré, puis la vague part devant lui."""
    suck = rev(mass_whoosh(0.26, 100 + v, 220, 1100))
    t0 = len(suck) / SR - 0.02
    dry = mix((gain(fade(suck, 0.08, 0.01), -7), 0.0), (gain(snap(110 + v, 1000), -6), t0),
              (gain(thud(0.24, 110 + v), 0), t0), (gain(sub(140, 45, 0.3), -11), t0),
              (gain(wave_out(0.5, 20 + v), -2), t0 + 0.02),
              (gain(resonance(0.5, 700, 240, 5.0, 40 + v), -11), t0))
    return finish(court(dry, 0.14, 0.7), -1.0, 0.1)


def breche_guard(v):
    """Garde : le voile de lumière se dresse devant lui (résonance qui monte, choc net)."""
    dry = mix((gain(resonance(0.25, 300, 700, 6.5, 50 + v, rise=True), -3), 0.0),
              (gain(snap(140 + v, 1100), -8), 0.2), (gain(thud(0.16, 140 + v), -2), 0.2),
              (gain(resonance(0.45, 500, 760, 6.5, 55 + v), -11), 0.18))
    return finish(court(dry, 0.1, 0.6), -1.5, 0.08)


def breche_dash(v):
    """Bélier (dash) : la masse fonce (souffle grave court), un éclat de pierre sous ses pas."""
    return finish(mix((gain(mass_whoosh(0.24, 160 + v, [220, 240, 200][v], [1200, 1300, 1100][v]), 0), 0.0),
                      (gain(crack(0.12, 170 + v), -14), 0.0), (gain(snap(170 + v, 1500), -14), 0.0)), -2.5)


def breche_ult_windup(_v):
    """Citadelle, préparation : l'énergie se rassemble autour de lui, la résonance monte."""
    return finish(mix((gain(resonance(0.5, 260, 900, 4.0, 60, rise=True), -2), 0.0),
                      (gain(rev(mass_whoosh(0.45, 70, 200, 1100)), -6), 0.05)), -3.0, 0.02)


def breche_ult_release(v):
    """Citadelle, déclenchement : la grande vague déferle et s'éloigne, grande résonance."""
    layers = [(gain(snap(200 + v, 800), -5), 0.0), (gain(thud(0.4, 200 + v), 0), 0.0),
              (gain(sub(140, 30, 0.9, 2.4), -12), 0.0), (gain(wave_out(0.7, 40 + v, 4, 0.09), 0), 0.02),
              (gain(resonance(1.1, 600, 150, 3.5, 70 + v), -7), 0.02),
              (gain(crackle(1.0, 35, 400 + v), -18), 0.2)]
    return finish(court(mix(*layers), 0.22, 1.1), -1.0, 0.25)


RECIPES = {
    "breche_swing": (breche_swing, 4),
    "breche_impact": (breche_impact, 4),
    "breche_finisher": (breche_finisher, 3),
    "breche_quake": (breche_quake, 3),
    "breche_thrust": (breche_thrust, 2),
    "breche_guard": (breche_guard, 2),
    "breche_dash": (breche_dash, 3),
    "breche_ult_windup": (breche_ult_windup, 1),
    "breche_ult_release": (breche_ult_release, 2),
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", default="")
    args = ap.parse_args()
    only = [s for s in args.only.split(",") if s]
    for event, (fn, count) in RECIPES.items():
        if only and event not in only:
            continue
        for v in range(count):
            x = fn(v)
            name = "%s_%d.wav" % (event, v + 1)
            sf.write(os.path.join(OUT, name), x, SR, subtype="PCM_16")
            print("%-26s %.2f s  crête %.1f dB" % (name, len(x) / SR, 20 * np.log10(np.abs(x).max() + 1e-9)))


if __name__ == "__main__":
    main()
