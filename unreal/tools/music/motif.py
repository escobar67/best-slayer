"""Le motif de Best Slayer, « le Rallumage », et ses formes courtes.

Sept notes. Le monde s'éteint (une quarte vers le bas), une braise bouge (un demi-ton), l'étincelle prend (un saut de quinte),
puis la flamme se cherche autour de la tonique avant de tenir. En do mineur : do - sol - la bémol - mi bémol | ré - si - do.
Chaque forme raconte ce qui arrive à cette flamme :
  hub       le motif en mode majeur, lointain, un instrument après l'autre
  boss      quatre notes, et l'étincelle prend de travers (un triton) : la machine s'est allumée, pas pour toi
  phase     l'étincelle seule, qui monte d'un cran de trop
  ultime    braise, braise, étincelle : trois coups d'enclume en un quart de seconde
  victoire  le motif entier deux fois, une braise puis toute la forge ; la dernière note passe en majeur
  défaite   la pression tombe : la septième note ne vient jamais
  égalité   le motif et son miroir joués ensemble, un à chaque oreille ; ils se rejoignent, personne ne gagne
"""
import numpy as np

from banc import (RATE, Piste, band, cordes, coup, cuivres, enclume, felee, reverb, scie, souffle_grave, timbale, vapeur)

NOTES = (0, -5, -4, 3, 2, -1, 0)              # demi-tons autour de la tonique
TEMPS = (1.5, 0.5, 1.0, 2.0, 1.5, 0.5, 3.0)   # en temps
MAJEUR = (0, -5, -3, 4, 2, -1, 0)


def debuts(temps=TEMPS):
    return np.concatenate([[0.0], np.cumsum(temps)[:-1]])


def accorde(tonic, low):
    """Tonique (classe 0-11) à l'octave où elle tombe entre low et low + 11."""
    return low + (tonic - low) % 12


MAJEURS = (2,)      # seul thème en majeur : « Call to Battle » (arena_cour_b, ré majeur)


def etincelle(tonic):
    """Braise, braise, étincelle : les notes 2 à 4 du motif, dans le mode du thème."""
    return (-5, -3, 4) if tonic in MAJEURS else (-5, -4, 3)


def ultime(tonic):
    """0,11 s entre les coups ; tient 1,3 s ; aigu et sec : passe au-dessus du combat sans le couvrir."""
    p = Piste(1.9)
    root = accorde(tonic, 72)
    spark = etincelle(tonic)
    for i, (n, db) in enumerate(zip(spark, (-7, -5, 0))):
        at = 0.11 * i
        p.pose(enclume(root + n, 0.16 if i < 2 else 1.1, 2, i), at, db)
        p.pose(vapeur(root + n, 0.1 if i < 2 else 0.7, seed=i), at, db - 4)   # l'orgue porte la hauteur, l'enclume le choc
    p.pose(enclume(root + 12 + spark[2], 0.9, 0), 0.22, -9)
    p.pose(scie([(root + spark[2], 0.9)], 0.35), 0.24, -13)
    p.pose(vapeur(root - 12 + spark[2], 0.7), 0.2, -14)
    return reverb(p.samples, 0.22, 1.4, 0.9)[:int(1.9 * RATE)]


def boss(tonic, beat, last_beats):
    """Entrée : enclume, cuivres graves et pédale à l'unisson ; la quatrième note est un triton. Le thème du boss part dessus."""
    p = Piste(11 * beat + 2.0)
    root = accorde(tonic, 33)
    line, temps = (0, -5, -4, 6), (1.5, 0.5, 1.0, last_beats)
    for i, (n, d, at) in enumerate(zip(line, temps, debuts(temps))):
        at, length = at * beat, d * beat
        last = i == 3
        p.pose(enclume(root + 36 + n, 1.6 if last else length + 0.1, 2, i), at, -7 + 3 * last)
        p.pose(cuivres("tuba", root + n, length * 0.93), at, -4)
        p.pose(cuivres("trombone", root + 12 + n, length * 0.93), at, -4, -0.3)
        p.pose(cuivres("trombone", root + 7 + n - (1 if last else 0), length * 0.93), at, -13, 0.35)
        p.pose(vapeur(root + 24 + n, length, seed=i, falls=5.0 if last else 0.0), at, -3)
        p.pose(cordes("basses", max(root + n, 30), length), at, -5)
        p.pose(coup("caisse", i, 0.85), at, -4 + 2 * last)
        p.pose(coup("tambour", i, 0.7), at, -13 + 3 * last, 0.25)
    p.pose(coup("montee_longue", 0, 1.0, 5.0), max(3 * beat - 1.0, 0), -13)
    p.pose(coup("gong_fort", 0, 0.8, 5.0), 3 * beat, -8)
    p.pose(souffle_grave(root + 12 + 6, last_beats * 0.8 * beat), 3 * beat, -9)
    return reverb(p.samples, 0.3, 2.8, 0.7)


def phase(tonic, beat):
    """Changement de phase : cliquet qui s'emballe, puis l'étincelle : bémol 6, tierce, triton."""
    p = Piste(5 * beat + 2.2)
    root = accorde(tonic, 45)
    p.pose(coup("montee", 0, 1.0, 1.6), 0.0, -9)
    for i in range(6):   # le cliquet accélère jusqu'à la première note
        p.pose(coup("cliquet", i, 1.0 + 0.06 * i, 0.25), beat * (1 - 0.78 ** i) * 1.35, -16 + i, 0.5 - 0.2 * i)
    for i, (n, at, d) in enumerate(((-4, 1.0, 0.5), (3, 1.5, 0.5), (6, 2.0, 2.0))):
        at, length = at * beat, d * beat
        p.pose(enclume(root + 24 + n, 1.2 if i == 2 else length + 0.1, 2, i), at, -1 if i == 2 else -5)
        p.pose(cuivres("trombone", root + n, length * 0.9), at, -3 if i == 2 else -6, -0.3)
        p.pose(cuivres("cor", root + 12 + n - (12 if root + 12 + n > 62 else 0), length * 0.9), at, -7, 0.3)
        p.pose(vapeur(root + 12 + n, length, seed=i, falls=7.0 if i == 2 else 0.0), at, -3)
        p.pose(coup("caisse", i, 0.95), at, -5)
        p.pose(coup("tambour", i, 0.9), at, -12, 0.3)
    p.pose(coup("gong", 0, 0.9, 3.5), 2 * beat, -10)
    return reverb(p.samples, 0.26, 2.2, 0.75)


def finale(tonic, beat):
    """Dernière phase : l'étincelle dans le ton qui vient. Elle tient la dominante au lieu du triton : la barre suivante la résout."""
    p = Piste(6 * beat + 2.4)
    root = accorde(tonic, 45)
    p.pose(coup("montee", 0, 1.0, 1.55), 3 * beat - 1.55, -10)      # finie avant la bascule la plus proche
    for i, (n, at, d) in enumerate(((-4, 1.0, 0.5), (3, 1.5, 0.5), (7, 2.0, 1.5))):
        at, length = at * beat, d * beat
        p.pose(enclume(root + 24 + n, 1.2 if i == 2 else length + 0.1, 2, i), at, -1 if i == 2 else -5)
        p.pose(enclume(root + 36 + n, 0.5, 2, i), at + beat / 4, -8, 0.4)
        p.pose(cuivres("trombone", root + n, length * 0.92), at, -3 if i == 2 else -6, -0.3)
        p.pose(cuivres("tuba", root + n - 12, length * 0.92), at, -6)
        p.pose(vapeur(root + 12 + n, length, "Loud", seed=i), at, -3)
        p.pose(coup("caisse", i, 0.8), at, -4)
        p.pose(coup("tambour", i, 0.8), at, -11, 0.3)
    p.pose(coup("gong_fort", 0, 0.8, 2.0), 2 * beat, -14)
    return reverb(p.samples, 0.2, 1.4, 0.75)


def _choeur_de_forge(p, at, notes, length, db):
    """Accord tenu : cordes, orgue, cors ; notes de bas en haut."""
    for k, n in enumerate(notes):
        pan = (k / max(len(notes) - 1, 1) - 0.5) * 0.9
        voice = "celli" if n < 55 else ("altos" if n < 65 else "violons")
        p.pose(cordes(voice, n, length), at, db, -pan)
        if n < 64:
            p.pose(cuivres("cor", n, length * 0.94, 0.05), at, db - 5, pan)
        p.pose(vapeur(n + (12 if n < 48 else 0), length, "Loud" if db > -8 else "Quiet", k), at, db - 4, pan * 0.5)


def victoire(tonic=0, beat=0.60):
    p = Piste(33 * beat)
    low, mid = accorde(tonic, 36), accorde(tonic, 60)
    # Braise : cloche fêlée seule, scie au loin, souffle de la chaudière
    p.pose(souffle_grave(low, 9.5 * beat), 0, -14)
    for i, (n, d, at) in enumerate(zip(NOTES[:6], TEMPS, debuts())):
        p.pose(felee(mid + 12 + n, d * beat + 1.6), at * beat, -4)
    p.pose(scie([(mid + 12 + n, d * beat) for n, d in zip(NOTES[2:6], TEMPS[2:6])], 0.8), 2 * beat, -12, 0.3)
    p.pose(vapeur(low + 24, 5.5 * beat, "Quiet"), 2 * beat, -14)
    # La pression monte d'une mesure : cliquet, cymbale, timbale
    start = 9 * beat
    p.pose(coup("montee", 0, 1.0, 1.6), start - 1.45, -8)
    for i in range(4):
        p.pose(timbale(low + 7, i, i > 1), start - (4 - i) * beat / 4, -11 + 2 * i)
    # Forge : le motif entier, harmonisé i - VI - VI - VI | V - V - I majeur
    lead = [mid + 12 + n for n in NOTES]
    chords = ((0, 12, 19, 24, 27), (0, 12, 19, 24, 27), (-4, 8, 15, 20, 24), (-4, 8, 15, 20, 24),
              (-5, 7, 14, 19, 23), (-5, 7, 14, 19, 23), (0, 7, 16, 19, 24, 28, 31))
    temps = TEMPS[:6] + (8.0,)
    spans = ((0, 2.0, chords[0]), (2.0, 3.0, chords[2]), (5.0, 2.0, chords[4]), (7.0, 8.0, chords[6]))
    for at, d, chord in spans:
        _choeur_de_forge(p, start + at * beat, [low + c + (12 if c > 0 and low + c < 48 else 0) for c in chord], d * beat, -8.5)
        p.pose(cuivres("tuba", low + chord[0] - (12 if low + chord[0] > 45 else 0), d * beat * 0.95), start + at * beat, -8)
        p.pose(timbale(low + chord[0], int(at)), start + at * beat, -5)
        p.pose(coup("caisse", int(at), 0.9), start + at * beat, -6)
    for i, (n, d, at) in enumerate(zip(lead, temps, debuts(temps))):
        length = d * beat
        p.pose(enclume(n, min(length + 0.5, 2.5), 2, i), start + at * beat, -4)
        p.pose(cordes("violons", n, length), start + at * beat, -5, -0.25)
        p.pose(cuivres("cor", n - 12 if n - 12 <= 64 else n - 24, length * 0.95), start + at * beat, -5, 0.25)
        p.pose(cuivres("trombone", n - 24, length * 0.95), start + at * beat, -8, -0.1)
    end = start + 7 * beat
    p.pose(coup("gong", 1, 0.9, 6.0), end, -10)
    p.pose(coup("cymbale", 0, 1.0, 4.0), end, -11)
    p.pose(scie([(mid + 19, 2 * beat), (mid + 28, 5 * beat)], 1.5), end + beat, -12, 0.35)
    for i, n in enumerate((0, 7, 16, 24, 28)):   # la dernière note se rallume : arpège de cloches fêlées en majeur
        p.pose(felee(mid + 12 + (n if n < 17 else n - 12), 3.5), end + (1.0 + 0.5 * i) * beat, -13 + i, 0.5 - 0.25 * i)
    return reverb(p.samples, 0.32, 3.0, 0.7)


def defaite(tonic=0, beat=0.86):
    """La pression tombe : tout descend, et la septième note manque. Reste le souffle."""
    p = Piste(15 * beat)
    low, mid = accorde(tonic, 36), accorde(tonic, 60)
    starts = debuts()
    for i in range(6):
        d = TEMPS[i] * beat
        p.pose(felee(mid + NOTES[i], d + 2.0), starts[i] * beat, -5 - i * 0.8)
        p.pose(cordes("celli", mid - 12 + NOTES[i], d + 0.1), starts[i] * beat, -3 - i * 0.5, -0.2)
        p.pose(vapeur(mid + NOTES[i], d, "Quiet", i), starts[i] * beat, -7 - i * 0.6, 0.15)
    p.pose(cordes("basses", low, 2.0 * beat), 0, -11)
    p.pose(cordes("basses", low - 4, 3.0 * beat), 2 * beat, -14)
    p.pose(cordes("basses", low - 5, 3.2 * beat), 5 * beat, -13)
    p.pose(vapeur(low + 12, 2.0 * beat, "Quiet"), 0, -16)
    p.pose(vapeur(low + 8, 3.0 * beat, "Quiet", 1), 2 * beat, -17)
    for k, n in enumerate((7, 14, 23)):   # l'accord de dominante perd sa pression au lieu de se résoudre
        p.pose(vapeur(low + n, 5.2 * beat, "Loud", k, falls=4.0 + k), 5 * beat, -14 - k, 0.3 * (k - 1))
    p.pose(coup("caisse_douce", 0, 0.75), 0, -8)
    p.pose(coup("caisse_douce", 1, 0.75), 2 * beat, -9)
    p.pose(coup("caisse_douce", 0, 0.7), 5 * beat, -10)
    p.pose(souffle_grave(low + 7, 5.0 * beat, 1), 6.5 * beat, -13)
    p.pose(enclume(mid - 5, 2.0, 0), 11.2 * beat, -17)   # un dernier coup, sans force, sur la dominante
    return reverb(p.samples, 0.36, 3.4, 0.55)


def egalite(tonic=0, beat=0.62):
    """Le motif à gauche (cloche fêlée), son miroir à droite (scie) : même départ, même arrivée, jamais d'accord entre les deux."""
    p = Piste(17 * beat)
    low, mid = accorde(tonic, 36), accorde(tonic, 60)
    starts = debuts()
    for i, (n, d) in enumerate(zip(NOTES, TEMPS)):
        length = d * beat
        p.pose(felee(mid + 12 + n, length + 1.4), starts[i] * beat, -7, -0.7)
        p.pose(vapeur(mid + n, length, "Quiet", i), starts[i] * beat, -4, -0.8)
        p.pose(cordes("altos", mid + 12 - n, length), starts[i] * beat, -7, 0.8)
    p.pose(scie([(mid + 12 - n, d * beat) for n, d in zip(NOTES, TEMPS)], 1.6), 0, -7, 0.7)
    for at, d in ((0, 2.0), (2, 3.0), (5, 2.0), (7, 4.5)):   # tonique et quinte vides : ni majeur ni mineur
        p.pose(cordes("basses", low, d * beat), at * beat, -13)
        p.pose(cordes("celli", low + 7, d * beat), at * beat, -20)
    for at in (0, 2, 5, 7):
        p.pose(coup("caisse_douce", at, 0.85), at * beat, -8)
    p.pose(enclume(mid + 12, 2.5, 1, 0), 7 * beat, -7, -0.6)
    p.pose(enclume(mid + 12, 2.5, 1, 1), 7.5 * beat, -8, 0.6)   # deux coups égaux, un pour chacun
    p.pose(souffle_grave(low, 8 * beat), 3 * beat, -17)
    return reverb(p.samples, 0.32, 2.8, 0.65)


def hub(track):
    """Hub : la piste d'ambiance intacte, et par-dessus le motif, de loin en loin, là où elle joue déjà ses notes.

    Rend (chants, souffle, départs) : cinq passages au plus, un instrument différent à chaque fois."""
    from couches import salience
    seconds = len(track) / RATE
    marks = np.arange(0, seconds, 1.0)
    table, _ = salience(track, marks, per=1)
    starts = debuts()
    options = []
    for begin in np.arange(3.0, seconds - 12.0, 0.5):
        for tonic in (2, 9, 7):
            for notes in (MAJEUR, (0, -5, -3, 4, 2, -2, 0), (0, -5, -4, 3, 2, -2, 0)):
                values = np.array([table[min(int(begin + a + 0.3 * d), len(table) - 1)][(tonic + n) % 12] for n, a, d in zip(notes, starts, TEMPS)])
                if (values < 0.12).sum() <= 1 and values[[0, 3, 6]].min() > 0.2:
                    options.append((float((values * TEMPS).sum() / sum(TEMPS)) + 0.05 * (tonic == 2), begin, tonic, notes))
    options.sort(key=lambda o: -o[0])
    kept = []
    for o in options:
        if len(kept) < 5 and all(min(abs(o[1] - k[1]), seconds - abs(o[1] - k[1])) > 22 for k in kept):
            kept.append(o)
    kept.sort(key=lambda o: o[1])
    chant, breath = Piste(count=len(track), loop=True), Piste(count=len(track), loop=True)
    for turn, (_, begin, tonic, notes) in enumerate(kept):
        mid = accorde(tonic, 60)
        voice = turn % 4
        for i, (n, d, a) in enumerate(zip(notes, TEMPS, starts)):
            if voice in (0, 3):
                chant.pose(felee(mid + 12 + n, d + 2.2, 2), begin + a, -4, 0.35)
            if voice in (2, 3):
                chant.pose(vapeur(mid + n, d, "Quiet", i), begin + a, -8, -0.3)
                chant.pose(cordes("celli", mid - 12 + n, d), begin + a, -9, -0.1)
            if voice == 2:
                chant.pose(enclume(mid + n, 1.5, 0, i), begin + a, -13, 0.2)
        if voice in (1, 3):
            chant.pose(scie([(mid + 12 + n, d) for n, d in zip(notes, TEMPS)], 1.8, turn), begin, -6, -0.35)
        breath.pose(souffle_grave(accorde(tonic, 38), 9.0, turn), begin - 1.5, -6)
        breath.pose(coup("cliquet_long", turn, 0.6, 1.6), begin - 2.2, -20, 0.6)   # une machine se remonte avant de chanter
    return (reverb(chant.samples, 0.75, 4.2, 0.5, circular=True), reverb(breath.samples, 0.5, 3.0, 0.4, circular=True),
            [(round(b, 1), t, n) for _, b, t, n in kept])


# Contrôle : nom livré -> (tonique, notes, départs en s)
BOSS = {"contremaitre": (4, 113.0, 4.0), "grand_recycleur": (11, 84.0, 2.0), "mere_crachat": (0, 87.5, 2.0), "astrarique": (1, 94.0, 2.0)}
FINALES = {"contremaitre": 6, "grand_recycleur": 0, "mere_crachat": 9, "astrarique": 1}      # ton de la dernière phase
TONIQUES = (0, 1, 2, 4, 6, 9, 11)
LIVRES = {}
for _id, (_t, _bpm, _last) in BOSS.items():
    _b = 60.0 / _bpm
    LIVRES["ue_mus_boss_" + _id] = (_t, (0, -5, -4, 6), [0.0, 1.5 * _b, 2.0 * _b, 3.0 * _b])
    LIVRES["ue_mus_phase_" + _id] = (_t, (-4, 3, 6), [1.0 * _b, 1.5 * _b, 2.0 * _b])
    LIVRES["ue_mus_finale_" + _id] = (FINALES[_id], (-4, 3, 7), [1.0 * _b, 1.5 * _b, 2.0 * _b])
for _t in TONIQUES:
    LIVRES["ue_mus_ultime_{}".format(_t)] = (_t, etincelle(_t), [0.0, 0.11, 0.22])
LIVRES["bs_victoire"] = (0, NOTES[:6] + NOTES[:6] + (4,), list(debuts()[:6] * 0.60) + list(5.4 + debuts() * 0.60))
LIVRES["bs_defaite"] = (0, NOTES[:6], list(debuts()[:6] * 0.86))
LIVRES["bs_egalite"] = (0, NOTES, list(debuts() * 0.62))
