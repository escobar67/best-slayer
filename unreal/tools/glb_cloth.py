"""Os d'étoffe : ajoute aux GLB préparés les chaînes d'os des capes, robes et voiles, et refait leurs poids.

Les modèles Tripo n'ont que les os du corps : leurs étoffes étaient peintes sur le dos ou les hanches et suivaient comme
une coque. Ce script lit `unreal/BestSlayer/Data/etoffes.json > heroes > <id> > sheets` (les mêmes chaînes que la
simulation, `Hero/Control/BSHeroCloth`) et, pour le GLB donné :
- ajoute les os « <chaîne>_1 », « <chaîne>_2 »… À LA FIN de la liste d'os et de la fratrie de leur parent : aucun os du
  jeu ne change de nom, d'ordre ni de repos, aucun clip n'est touché ;
- reconnaît le tissu (couleur de la texture, zone, ou pièce séparée), lisse ce masque sur le maillage ;
- partage le poids de chaque point de tissu entre ses deux chaînes voisines et leurs deux os les plus proches, avec un
  fondu vers les poids d'origine à l'attache (épaules et corps gardés) ;
- libère les ponts : un triangle qui relie le tissu libre au corps (Tripo soude ce qui se touche) serait étiré à chaque
  pas ; il est retiré ou, avec `mend`, recousu au tissu en bandes d'un seul tenant : rien ne manque au repos ;
- essaie l'étoffe dans les poses de tous les clips, poussée aux bornes de sa simulation (glb_cloth_fit.py) : là où elle
  s'étire en rideau, les poids sont lissés ; un triangle qui s'étire encore est décousu avec ses voisins, par
  bandes qui prolongent le tissu : une seule couture sous le pli, pas de rideau, pas d'écailles, pas de trou au repos.
  Une miette que plus rien ne porte part ;
- refait, si la fiche le demande (`sleeve`), le bras que Tripo avait laissé vide sous la cape fermée.
Les points confondus (coutures d'UV) reçoivent les mêmes poids : pas de déchirure.

Python 3 + Pillow seulement (comme les autres étapes de prepare-models.ps1), pas de Blender sur le poste : passer par
Blender réécrirait les os, les clips et les matières ; ici tout le reste du fichier est recopié à l'octet près.
Repère d'etoffes.json : mètres au repos, x = gauche du héros, y = derrière lui, z = haut.
Usage : py unreal/tools/glb_cloth.py <id du modèle> <fichier.glb> (réécrit le fichier ; sans effet si déjà fait)
"""
import copy
import io
import json
import math
import os
import struct
import sys

from PIL import Image

import glb_cloth_fit as fit
from glb_rest_pose import USHORT, Glb, mat_from_node, mat_inverse_affine, mat_mul, read_any, transform
from glb_webp_to_png import read_glb

HERE = os.path.dirname(os.path.abspath(__file__))
SPEC = os.path.join(HERE, "..", "BestSlayer", "Data", "etoffes.json")


def smooth(low, high, x):
    t = min(max((x - low) / (high - low), 0.0), 1.0) if high != low else float(x >= high)
    return t * t * (3.0 - 2.0 * t)


def to_gltf(p):
    """etoffes.json (gauche, derrière, haut) → glTF (x, y haut, z devant)."""
    return [p[0], p[2], -p[1]]


def from_gltf(p):
    return [p[0], -p[2], p[1]]


def dist(a, b):
    return ((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2) ** 0.5


def hero_sheets(spec, hero):
    return (spec["heroes"].get(hero) or {}).get("sheets", [])


def bone_names(chain):
    """Os d'une chaîne : un par segment entre deux points."""
    return ["{}_{}".format(chain["name"], i + 1) for i in range(len(chain["points"]) - 1)]


def bounds(spec, hero):
    """Balancement le plus fort permis à l'étoffe (degrés) : arrière ou avant, et côté."""
    return spec["heroes"][hero].get("max_swing_deg", 70.0), spec["heroes"][hero].get("max_side_deg", 30.0)


def expected_bones(spec, hero):
    return [name for sheet in hero_sheets(spec, hero) for chain in sheet["chains"] for name in bone_names(chain)]


def neighbours(sheet):
    """Chaînes voisines : dans l'ordre, et la dernière avec la première si la nappe fait le tour (closed)."""
    count = len(sheet["chains"])
    return [(i, i + 1) for i in range(count - 1)] + ([(count - 1, 0)] if sheet.get("closed") else [])


def on_chain(points, p):
    """Point le plus proche d'une chaîne : (distance, abscisse en os depuis l'attache)."""
    best = (1e9, 0.0)
    last = len(points) - 2
    for i in range(last + 1):
        a, b = points[i], points[i + 1]
        ab = [b[k] - a[k] for k in range(3)]
        t = sum((p[k] - a[k]) * ab[k] for k in range(3)) / sum(c * c for c in ab)
        t = min(max(t, 0.0), 1.0)
        d = dist(p, [a[k] + ab[k] * t for k in range(3)])
        if d < best[0]:
            best = (d, i + t)
    return best


def off_axis(points, p):
    """Écart d'un point à une chaîne prolongée au-delà de l'ourlet : une pointe plus longue que ses os reste du tissu."""
    a, b = points[-2], points[-1]
    ab = [b[k] - a[k] for k in range(3)]
    t = max(sum((p[k] - a[k]) * ab[k] for k in range(3)) / sum(c * c for c in ab), 0.0)
    return min(on_chain(points, p)[0], dist(p, [a[k] + ab[k] * t for k in range(3)]))


class Cloth:
    def __init__(self, glb, sheets, base_image, sleeve=None, bounds=(70.0, 30.0)):
        self.bounds = bounds
        self.glb, self.sheets, self.image, self.sleeves = glb, sheets, base_image, sleeve
        self.nodes = glb.gltf["nodes"]
        self.skin = glb.gltf["skins"][0]
        self.parent = {c: i for i, n in enumerate(self.nodes) for c in n.get("children", [])}

    def world(self, i):
        m = mat_from_node(self.nodes[i])
        while i in self.parent:
            i = self.parent[i]
            m = mat_mul(mat_from_node(self.nodes[i]), m)
        return m

    def add_bones(self, mesh_world):
        """Os des chaînes, parents d'abord ; renvoie {nom : numéro dans la peau}."""
        joints = self.skin["joints"]
        by_name = {self.nodes[j]["name"]: j for j in joints}
        binds = self.glb.read(self.skin["inverseBindMatrices"])
        index = {}
        for sheet in self.sheets:
            for chain in sheet["chains"]:
                above = by_name[chain.get("parent", sheet.get("parent"))]
                for name, point in zip(bone_names(chain), chain["points"]):
                    local = transform(mat_inverse_affine(self.world(above)), to_gltf(point), 1.0)
                    self.nodes.append({"name": name, "translation": local})
                    new = len(self.nodes) - 1
                    self.nodes[above].setdefault("children", []).append(new)
                    self.parent[new] = above
                    index[name] = len(joints)
                    joints.append(new)
                    binds.append(mat_mul(mat_inverse_affine(self.world(new)), mesh_world))
                    above = new
        self.skin["inverseBindMatrices"] = self.glb.add(binds, "MAT4")
        return index

    def colour_match(self, rules, uv):
        """Une règle = liste de [r, v, b, min] : r × rouge + v × vert + b × bleu ≥ min, toutes vraies."""
        width, height = self.image.size
        rgb = self.image.getpixel((int((uv[0] % 1.0) * width) % width, int((uv[1] % 1.0) * height) % height))
        rgb = [c / 255.0 for c in rgb]
        return any(all(t[0] * rgb[0] + t[1] * rgb[1] + t[2] * rgb[2] >= t[3] for t in rule) for rule in rules)

    @staticmethod
    def inside(zone, p):
        return all(zone[0][k] <= p[k] <= zone[1][k] for k in range(3))

    def mask(self, sheet, points, near, uvs, copies, pieces):
        """Part de tissu (0 à 1) de chaque point soudé."""
        zones = sheet["zones"]
        if sheet.get("whole_pieces"):
            kept = [all(any(self.inside(z, points[i]) for z in zones) for i in piece) for piece in pieces]
            out = [0.0] * len(points)
            for piece, ok in zip(pieces, kept):
                for i in piece:
                    out[i] = 1.0 if ok else 0.0
            return out
        allowed = [any(self.inside(z, p) for z in zones) and not any(self.inside(z, p) for z in sheet.get("holes", []))
                   for p in points]
        seed = [0.0] * len(points)
        for i, ok in enumerate(allowed):
            if ok:
                hits = [self.colour_match(sheet["colours"], uvs[c]) for c in copies[i]]
                seed[i] = sum(hits) / len(hits)
        # Un point isolé (reflet, trou de texture) suit ses voisins ; le bord devient un fondu de quelques mailles
        for _ in range(sheet.get("mask_smooth", 5)):
            seed = [0.4 * v + 0.6 * sum(seed[j] for j in near[i]) / max(len(near[i]), 1) if allowed[i] or v > 0.0 else 0.0
                    for i, v in enumerate(seed)]
        low, high = sheet.get("mask_fade", [0.3, 0.6])
        out = [smooth(low, high, v) if ok else 0.0 for v, ok in zip(seed, allowed)]
        self.fill(out, allowed, near, pieces, sheet.get("islands", 400))
        return out

    @staticmethod
    def fill(mask, allowed, near, pieces, most):
        """Un îlot de corps cerné de tissu, ou un lambeau détaché, est du tissu : resté au corps, il se déchirerait."""
        for piece in pieces:
            if len(piece) < most:
                whole = sum(allowed[i] and mask[i] > 0.5 for i in piece) > 0.3 * len(piece)
                for i in piece:
                    mask[i] = 1.0 if whole else 0.0
        seen = [v > 0.5 for v in mask]
        for i in range(len(mask)):
            if seen[i] or not allowed[i]:
                continue
            seen[i], stack, island = True, [i], []
            while stack:
                k = stack.pop()
                island.append(k)
                for j in near[k]:
                    if not seen[j]:
                        seen[j] = True
                        stack.append(j)
            if len(island) < most and any(mask[j] > 0.5 for k in island for j in near[k]):
                for k in island:
                    mask[k] = 1.0

    def chain_weights(self, sheet, p):
        """(part libre 0-1, [(os, poids)], abscisse en os) d'un point de tissu pour une nappe."""
        chains = sheet["chains"]
        at = [on_chain(c["points"], p) for c in chains]
        pairs = [(at[i][0] + at[k][0], i, k) for i, k in neighbours(sheet)] or [(at[0][0], 0, 0)]
        _, i, k = min(pairs)
        if len(chains) == 1:
            sides = [(0, 1.0)]
            gap = off_axis(chains[0]["points"], p)
        else:
            a, b = at[i][0], at[k][0]
            share = smooth(0.0, 1.0, a / max(a + b, 1e-9))
            sides = [(i, 1.0 - share), (k, share)]
            gap = min(off_axis(chains[i]["points"], p), off_axis(chains[k]["points"], p))
        free, bones = 0.0, []
        for c, lateral in sides:
            names = bone_names(chains[c])
            s = at[c][1]
            start, end = chains[c].get("attach", sheet.get("attach", [0.0, 0.6]))
            free += lateral * smooth(start, end, s)
            # Chapeaux centrés au milieu des os : le pli s'arrondit au lieu de casser au joint
            u = min(max(s - 0.5, 0.0), len(names) - 1.0)
            up = min(int(u), len(names) - 1)
            f = smooth(0.0, 1.0, u - up)
            bones.append((names[up], lateral * (1.0 - f)))
            if f > 0.0:
                bones.append((names[min(up + 1, len(names) - 1)], lateral * f))
        low, high = sheet.get("reach", [0.16, 0.30])
        return free * (1.0 - smooth(low, high, gap)), bones, max(at[c][1] for c, _ in sides)

    def apply(self):
        users = [n for n in self.nodes if n.get("skin") == 0 and "mesh" in n]
        body = max(users, key=lambda n: self.glb.gltf["accessors"][self.glb.gltf["meshes"][n["mesh"]]["primitives"][0]
                                                                   ["attributes"]["POSITION"]]["count"])
        mesh_world = self.world(self.nodes.index(body))
        index = self.add_bones(mesh_world)
        prim = self.glb.gltf["meshes"][body["mesh"]]["primitives"][0]
        attrs = prim["attributes"]
        raw = self.glb.read(attrs["POSITION"])
        flat = [from_gltf(transform(mesh_world, v, 1.0)) for v in raw]
        uvs = self.glb.read(attrs["TEXCOORD_0"])
        joints = [[int(j) for j in v] for v in read_any(self.glb, attrs["JOINTS_0"])]
        weights = read_any(self.glb, attrs["WEIGHTS_0"])
        triangles = [int(v[0]) for v in read_any(self.glb, prim["indices"])]

        # Points soudés : les copies d'une couture d'UV partagent tout
        weld, copies, points = {}, [], []
        of = []
        for i, p in enumerate(flat):
            key = (round(p[0], 5), round(p[1], 5), round(p[2], 5))
            if key not in weld:
                weld[key] = len(points)
                points.append(p)
                copies.append([])
            of.append(weld[key])
            copies[weld[key]].append(i)
        near = [set() for _ in points]
        for t in range(0, len(triangles), 3):
            a, b, c = (of[triangles[t + k]] for k in range(3))
            near[a].update((b, c))
            near[b].update((a, c))
            near[c].update((a, b))
        near = [sorted(n - {i}) for i, n in enumerate(near)]
        pieces, seen = [], [False] * len(points)
        for i in range(len(points)):
            if not seen[i]:
                seen[i], stack, piece = True, [i], []
                while stack:
                    k = stack.pop()
                    piece.append(k)
                    for j in near[k]:
                        if not seen[j]:
                            seen[j] = True
                            stack.append(j)
                pieces.append(piece)

        free = [0.0] * len(points)
        final = [None] * len(points)
        owner = [-1] * len(points)
        depth = [0.0] * len(points)
        for number, sheet in enumerate(self.sheets):
            for i, m in enumerate(self.mask(sheet, points, near, uvs, copies, pieces)):
                if m <= 0.0:
                    continue
                part, bones, along = self.chain_weights(sheet, points[i])
                part *= m
                if part > free[i]:
                    free[i], final[i], owner[i], depth[i] = part, bones, number, along
        bridged = self.bridges(triangles, of, free, owner, depth)
        self.blend(points, of, bridged, free, final, owner)
        # Poids complets de chaque point soudé, corps et étoffe ; un point sans étoffe garde les siens à l'octet près
        whole = []
        for k in range(len(points)):
            total = {}
            for j, w in zip(joints[copies[k][0]], weights[copies[k][0]]):
                if w > 0.0:
                    total[j] = total.get(j, 0.0) + w * (1.0 - free[k])
            for name, w in (final[k] or {}).items():
                total[index[name]] = total.get(index[name], 0.0) + w * free[k]
            whole.append(self.four(total))
        first = len(self.skin["joints"]) - len(index)
        was = [[(j, w) for j, w in zip(joints[c[0]], weights[c[0]]) if w > 0.0] for c in copies]
        eased, torn = self.relax(bridged, of, [raw[c[0]] for c in copies], points, whole, was, first)
        out_j, out_w = [], []
        for i, (js, ws) in enumerate(zip(joints, weights)):
            k = of[i]
            if free[k] <= 0.0 and k not in eased:
                out_j.append(js)
                out_w.append(ws)
                continue
            out_j.append([j for j, _ in whole[k]] + [0] * (4 - len(whole[k])))
            out_w.append([w for _, w in whole[k]] + [0.0] * (4 - len(whole[k])))
        lone = self.crumbs(bridged, of, points)
        flakes = [tuple(bridged[n * 3:n * 3 + 3]) for n in sorted(torn - lone)]
        if self.sheets[0].get("mend"):
            left = {tuple(bridged[t:t + 3]) for t in range(0, len(bridged), 3)}
            flakes += [f for f in (tuple(triangles[t:t + 3]) for t in range(0, len(triangles), 3)) if f not in left]
        tight = [v for n in range(len(bridged) // 3) if n not in lone and n not in torn for v in bridged[n * 3:n * 3 + 3]]
        attrs["JOINTS_0"] = self.glb.add(out_j, "VEC4", component=USHORT)
        attrs["WEIGHTS_0"] = self.glb.add(out_w, "VEC4")
        hems = self.hem(flakes, of, [raw[c[0]] for c in copies], points, whole, was, first)
        self.unpick(prim, tight, hems, of)
        cloth = sum(1 for f in free if f > 0.5)
        made = self.sleeve(body, self.sleeves) if self.sleeves else 0
        return "{} os ajoutés, {} points de tissu sur {}, {} ponts vers le corps, {} triangles recousus en {} ourlets, {} de miettes, {} de manche".format(
            len(index), cloth, len(points), (len(triangles) - len(bridged)) // 3, len(flakes), len(hems), len(lone), made)

    @staticmethod
    def four(total):
        """Les quatre os les plus forts, somme 1."""
        best = sorted(((w, j) for j, w in total.items() if w > 1e-5), key=lambda x: (-x[0], x[1]))[:4]
        scale = sum(w for w, _ in best)
        return [(j, w / scale) for w, j in best]

    def rig(self):
        return fit.Rig(self.glb, [(bone_names(c), [to_gltf(p) for p in c["points"]]) for sheet in self.sheets for c in sheet["chains"]], *self.bounds)

    def relax(self, triangles, of, binds, points, whole, was, first):
        """Lisse les poids autour des triangles qui s'étireraient en rideau, puis rend les rangs de ceux qui restent. Ceux que le
        squelette du jeu étirait déjà autant (manches de Sévère, bras levés) ne sont pas de son ressort. Renvoie
        (points retouchés, rangs des triangles à découdre)."""
        faces = [tuple(of[v] for v in triangles[t:t + 3]) for t in range(0, len(triangles), 3)]
        world = [to_gltf(p) for p in points]
        poses = self.rig().poses()
        loose = [any(j >= first for j, _ in w) for w in whole]
        watched = [n for n, f in enumerate(faces) if any(loose[v] for v in f)]
        near = {}
        for f in faces:
            for a in f:
                near.setdefault(a, set()).update(f)
        # Seulement l'étoffe et son bord : lisser plus loin déformerait les manches et le corps
        own = {v for v in range(len(whole)) if loose[v]}
        own |= {j for v in own for j in near.get(v, ())}

        def torn(ranks, held=whole, strict=0.8):
            # Un peu plus sévère que le contrôle : la simulation plie aussi les chaînes l'une contre l'autre
            return {ranks[n] for n in fit.stretched([faces[n] for n in ranks], binds, world, held, poses, fit.RATIO * strict, fit.LONG_M * strict)}

        near_old, old = torn(watched, was, 0.7), torn(watched, was, 0.9)

        def worst(ranks):
            # Un triangle que le lissage a rendu à l'étoffe n'a plus l'excuse du squelette d'origine
            free = {n for n in near_old if draped(faces[n], whole, first)}
            return (torn(ranks) - (near_old - free)) | (torn(ranks, whole, 1.0) - (old - free))

        bad = worst(watched)
        best = (len(bad), bad, list(whole))
        for _ in range(self.sheets[0].get("relax", 8)):
            if not bad:
                break
            ring = {v for n in bad for v in faces[n]}
            for _ in range(2):
                ring |= {j for v in ring for j in near[v]}
            ring &= own
            if not ring:
                break
            for _ in range(4):
                after = {}
                for v in ring:
                    around = near[v] - {v}
                    mean = {j: 0.4 * w for j, w in whole[v]}
                    for o in around:
                        for j, w in whole[o]:
                            mean[j] = mean.get(j, 0.0) + 0.6 * w / len(around)
                    after[v] = self.four(mean)
                for v, w in after.items():
                    whole[v] = w
            bad = worst([n for n, f in enumerate(faces) if ring.intersection(f)]) | {n for n in bad if not ring.intersection(faces[n])}
            if len(bad) < best[0]:
                best = (len(bad), bad, list(whole))
        # Deux couches soudées : au bout d'un moment, lisser ne fait que déplacer le pli. Le meilleur essai est gardé
        whole[:] = best[2]
        return own, best[1]

    def hem(self, flakes, of, binds, points, whole, was, first):
        """Range les triangles à découdre par bandes d'un seul tenant : la bande garde les poids du tissu là où elle le touche
        et les prolonge de l'autre côté. Une seule couture, sous le pli, au lieu d'écailles qui partent chacune de leur côté.
        Au-dessus des attaches (doublure de l'épaulière), la bande reste au corps.
        Renvoie [(triangles, {point soudé : poids})]."""
        up = {}

        def root(i):
            while up.setdefault(i, i) != i:
                up[i] = up[up[i]]
                i = up[i]
            return i

        for f in flakes:
            up[root(of[f[1]])] = root(of[f[0]])
            up[root(of[f[2]])] = root(of[f[0]])
        bands = {}
        for f in flakes:
            bands.setdefault(root(of[f[0]]), []).append(f)
        world = [to_gltf(p) for p in points]
        poses = self.rig().poses() if flakes else []
        top_z = max(c["points"][0][2] for sheet in self.sheets for c in sheet["chains"])
        out = []
        for band in bands.values():
            faces = [tuple(of[v] for v in f) for f in band]
            near = {}
            for f in faces:
                for a in f:
                    near.setdefault(a, set()).update(v for v in f if v != a)
            tall = [points[v][2] for v in near]
            high = max(tall) > top_z + 0.01 and min(tall) > top_z - 0.2
            worn = {v: sum(w for j, w in whole[v] if j >= first) for v in near}
            top = max(worn.values())
            held = {v: self.four(dict(was[v])) if high else whole[v] for v in near}
            loose = set() if high else {v for v in near if worn[v] < 0.8 * top}
            # Du tissu vers le corps, de proche en proche
            order, seen = [], set(near) - loose
            while len(seen) < len(near):
                ring = [v for v in loose - seen if near[v] & seen]
                if not ring:
                    break
                for v in ring:
                    held[v] = self.mean([held[o] for o in near[v] & seen])
                seen |= set(ring)
                order += ring
            for _ in range(6):
                for v in order:
                    held[v] = self.mean([held[o] for o in near[v]] + [held[v]])
            for _ in range(12):
                bad = fit.stretched(faces, binds, world, held, poses, fit.RATIO * 0.8, fit.LONG_M * 0.8)
                if not bad:
                    break
                ring = {v for n in bad for v in faces[n]}
                ring |= {o for v in ring for o in near[v]}
                for _ in range(3):
                    held.update({v: self.mean([held[o] for o in near[v]] + [held[v]]) for v in ring})
            else:
                same = self.mean(list(held.values()))
                held = {v: same for v in held}
            out.append((band, held))
        return out

    def mean(self, many):
        """Moyenne de plusieurs jeux de poids."""
        total = {}
        for one in many:
            for j, w in one:
                total[j] = total.get(j, 0.0) + w / len(many)
        return self.four(total)

    def unpick(self, prim, triangles, hems, of):
        """Écrit les triangles ; chaque bande de `hem` a ses propres points, aux poids donnés."""
        attrs = prim["attributes"]
        spots, held, extra = [], [], []
        count = self.glb.gltf["accessors"][attrs["POSITION"]]["count"]
        for band, weights in hems:
            rank = {}
            for v in (v for f in band for v in f):
                if v not in rank:
                    rank[v] = count + len(spots)
                    spots.append(v)
                    held.append(weights[of[v]])
                extra.append(rank[v])
        if spots:
            for name in attrs:
                kind = self.glb.gltf["accessors"][attrs[name]]["type"]
                old = read_any(self.glb, attrs[name])
                if name == "JOINTS_0":
                    old = [[int(c) for c in v] for v in old]
                    fresh = [[j for j, _ in w] + [0] * (4 - len(w)) for w in held]
                elif name == "WEIGHTS_0":
                    fresh = [[p for _, p in w] + [0.0] * (4 - len(w)) for w in held]
                else:
                    fresh = [old[v] for v in spots]
                attrs[name] = self.glb.add([list(v) for v in old] + [list(v) for v in fresh], kind,
                                           **({"component": USHORT} if name == "JOINTS_0" else {"with_bounds": name == "POSITION"}))
        prim["indices"] = self.write_indices(triangles + extra)

    def crumbs(self, triangles, of, points):
        """Petites pièces du modèle que plus rien ne porte, là où la fiche demande de les chercher (`crumb_gap`)."""
        out = set()
        faces = [tuple(of[v] for v in triangles[t:t + 3]) for t in range(0, len(triangles), 3)]
        for sheet in self.sheets:
            if "crumb_gap" in sheet:
                out |= fit.crumbs(faces, points, sheet["crumb_gap"], sheet.get("crumb_faces", 60),
                                  lambda p, zones=sheet["zones"]: any(self.inside(z, p) for z in zones))
        return out

    def sleeve(self, body, rule):
        """Membre que Tripo n'a pas modelé parce que l'étoffe le cachait : copie en miroir de l'autre, posée os pour os.
        `from` et `to` : trois os (épaule, coude, main) ; until : part du second os couverte ; grow : épaisseur ; uv : point
        de la texture qui l'habille d'une étoffe unie."""
        prim = self.glb.gltf["meshes"][body["mesh"]]["primitives"][0]
        attrs = prim["attributes"]
        mesh_world = self.world(self.nodes.index(body))
        names = [self.nodes[j]["name"] for j in self.skin["joints"]]
        by_name = {self.nodes[j]["name"]: j for j in self.skin["joints"]}

        def frames(bones):
            """Un repère par segment : origine, long, devant, dehors."""
            at = [transform(self.world(by_name[b]), [0.0, 0.0, 0.0], 1.0) for b in bones]
            out = []
            for a, b in zip(at, at[1:]):
                size = dist(a, b)
                along = [(b[k] - a[k]) / size for k in range(3)]
                lean = along[2]
                ahead = [(1.0 if k == 2 else 0.0) - along[k] * lean for k in range(3)]
                norm = sum(c * c for c in ahead) ** 0.5
                ahead = [c / norm for c in ahead]
                out.append((a, along, ahead, [along[(k + 1) % 3] * ahead[(k + 2) % 3] - along[(k + 2) % 3] * ahead[(k + 1) % 3]
                                              for k in range(3)], size))
            return out

        source, target = frames(rule["from"]), frames(rule["to"])
        slots = [names.index(b) for b in rule["from"][:2]]
        points = [transform(mesh_world, v, 1.0) for v in self.glb.read(attrs["POSITION"])]
        normals = [transform(mesh_world, v, 0.0) for v in self.glb.read(attrs["NORMAL"])]
        joints, weights = read_any(self.glb, attrs["JOINTS_0"]), read_any(self.glb, attrs["WEIGHTS_0"])
        back = mat_inverse_affine(mesh_world)
        until, grow = rule.get("until", 0.25), rule.get("grow", 1.08)
        kept = {}
        for i, (js, ws) in enumerate(zip(joints, weights)):
            share = [sum(w for j, w in zip(js, ws) if int(j) == slot) for slot in slots]
            if sum(share) < 0.75:
                continue
            p, n, spot, face, low = points[i], normals[i], [0.0] * 3, [0.0] * 3, 0.0
            for (o, u, f, r, size), (o2, u2, f2, r2, size2), w in zip(source, target, share):
                w /= sum(share)
                d = [p[k] - o[k] for k in range(3)]
                along, front, side = (sum(d[k] * axis[k] for k in range(3)) for axis in (u, f, r))
                bend = [sum(n[k] * axis[k] for k in range(3)) for axis in (u, f, r)]
                for k in range(3):   # dehors change de signe : c'est l'autre côté du corps
                    spot[k] += w * (o2[k] + u2[k] * along * size2 / size + (f2[k] * front - r2[k] * side) * grow)
                    face[k] += w * (u2[k] * bend[0] + f2[k] * bend[1] - r2[k] * bend[2])
            o, u, _, _, size = source[1]
            low = sum((p[k] - o[k]) * u[k] for k in range(3)) / size
            if low <= until:
                size = sum(c * c for c in face) ** 0.5 or 1.0
                kept[i] = (spot, [c / size for c in face], [s / sum(share) for s in share])
        triangles = [int(v[0]) for v in read_any(self.glb, prim["indices"])]
        faces = [triangles[t:t + 3] for t in range(0, len(triangles), 3) if all(v in kept for v in triangles[t:t + 3])]
        used = sorted({v for f in faces for v in f})
        rank = {v: len(points) + i for i, v in enumerate(used)}
        slots = [names.index(b) for b in rule["to"][:2]]
        fresh = {"POSITION": [transform(back, kept[v][0], 1.0) for v in used],
                 "NORMAL": [transform(back, kept[v][1], 0.0) for v in used], "TANGENT": [],
                 "TEXCOORD_0": [rule["uv"]] * len(used), "JOINTS_0": [slots + [0, 0]] * len(used),
                 "WEIGHTS_0": [kept[v][2] + [0.0, 0.0] for v in used]}
        for n in fresh["NORMAL"]:
            side = [n[2], 0.0, -n[0]]
            size = sum(c * c for c in side) ** 0.5
            fresh["TANGENT"].append([c / size for c in side] + [1.0] if size > 1e-6 else [1.0, 0.0, 0.0, 1.0])
        for name in attrs:
            if name not in fresh:
                raise ValueError("attribut {} inconnu : manche non posée".format(name))
            kind = self.glb.gltf["accessors"][attrs[name]]["type"]
            old = [[int(c) for c in v] if name == "JOINTS_0" else list(v) for v in read_any(self.glb, attrs[name])]
            attrs[name] = self.glb.add(old + [list(v) for v in fresh[name]], kind,
                                       **({"component": USHORT} if name == "JOINTS_0" else {"with_bounds": name == "POSITION"}))
        # Le miroir retourne les faces
        prim["indices"] = self.write_indices(triangles + [rank[v] for f in faces for v in (f[0], f[2], f[1])])
        return len(faces)

    def bridges(self, triangles, of, free, owner, depth):
        """Retire les triangles soudés entre un tissu bien libre et le corps, ou entre deux nappes : ils s'étireraient au
        premier pas. Avec `mend`, `hem` les rend au tissu."""
        limit = self.sheets[0].get("bridge", 0.55)
        low = min(limit, self.sheets[0].get("bridge_low", 0.15 if limit <= 1.0 else limit))
        kept = []
        for t in range(0, len(triangles), 3):
            tri = [of[v] for v in triangles[t:t + 3]]
            parts = [free[v] for v in tri]
            sheets = {owner[v] for v in tri if free[v] > 0.3}
            # Le fondu vers le corps n'a de sens qu'à l'attache : plus bas, le moindre lien est un pont
            if max(parts) - min(parts) < (low if max(depth[v] for v in tri) > 1.0 else limit) and len(sheets) < 2:
                kept += triangles[t:t + 3]
        return self.without_crumbs(kept, of, self.cut_edges(triangles, kept, of))

    @staticmethod
    def cut_edges(triangles, kept, of):
        """Points touchés par une coupe."""
        left = {tuple(kept[t:t + 3]) for t in range(0, len(kept), 3)}
        return {of[v] for t in range(0, len(triangles), 3) if tuple(triangles[t:t + 3]) not in left for v in triangles[t:t + 3]}

    def without_crumbs(self, triangles, of, cut):
        """Une miette isolée par la coupe flotterait à côté du héros : elle est retirée."""
        most = self.sheets[0].get("crumb", 40)
        up = {}

        def root(i):
            while up.setdefault(i, i) != i:
                up[i] = up[up[i]]
                i = up[i]
            return i

        for t in range(0, len(triangles), 3):
            a, b, c = (root(of[v]) for v in triangles[t:t + 3])
            up[b] = a
            up[root(c)] = a
        size, touched = {}, set()
        for i in list(up):
            size[root(i)] = size.get(root(i), 0) + 1
            if i in cut:
                touched.add(root(i))
        out = []
        for t in range(0, len(triangles), 3):
            r = root(of[triangles[t]])
            if size[r] >= most or r not in touched:
                out += triangles[t:t + 3]
        return out

    @staticmethod
    def join(points, near, cloth, seam):
        """Deux morceaux de tissu qui se touchent sans être soudés (fissures du modèle) deviennent voisins : ils bougent ensemble."""
        if seam <= 0.0:
            return
        cells = {}
        for i in cloth:
            cells.setdefault(tuple(int(math.floor(c / seam)) for c in points[i]), []).append(i)
        for (x, y, z), here in cells.items():
            around = [j for a in (-1, 0, 1) for b in (-1, 0, 1) for c in (-1, 0, 1) for j in cells.get((x + a, y + b, z + c), ())]
            for i in here:
                near[i].update(j for j in around if j != i and math.dist(points[i], points[j]) < seam)

    def blend(self, points, of, triangles, free, final, owner):
        """Lisse les poids le long du tissu (jamais à travers une coupe) : aucun saut d'os d'un point au suivant."""
        near = [set() for _ in points]
        for t in range(0, len(triangles), 3):
            a, b, c = (of[triangles[t + k]] for k in range(3))
            near[a].update((b, c))
            near[b].update((a, c))
            near[c].update((a, b))
        for i, bones in enumerate(final):
            merged = {}
            for name, w in bones or []:
                merged[name] = merged.get(name, 0.0) + w
            final[i] = merged
        cloth = [i for i in range(len(points)) if final[i]]
        self.join(points, near, cloth, self.sheets[0].get("seam", 0.0))
        for _ in range(self.sheets[0].get("weight_smooth", 8)):
            after = {}
            for i in cloth:
                around = [j for j in near[i] if j != i and owner[j] == owner[i]]
                if not around:
                    continue
                mean = {}
                for j in around:
                    for name, w in final[j].items():
                        mean[name] = mean.get(name, 0.0) + w * 0.5 / len(around)
                for name, w in final[i].items():
                    mean[name] = mean.get(name, 0.0) + w * 0.5
                after[i] = (mean, 0.5 * free[i] + 0.5 * sum(free[j] for j in around) / len(around))
            for i, (bones, part) in after.items():
                final[i], free[i] = bones, part

    def write_indices(self, triangles):
        glb = self.glb
        while len(glb.bin) % 4:
            glb.bin.append(0)
        data = struct.pack("<%dI" % len(triangles), *triangles)
        glb.gltf["bufferViews"].append({"buffer": 0, "byteOffset": len(glb.bin), "byteLength": len(data), "target": 34963})
        glb.bin += data
        glb.gltf["accessors"].append({"bufferView": len(glb.gltf["bufferViews"]) - 1, "componentType": 5125,
                                      "count": len(triangles), "type": "SCALAR"})
        return len(glb.gltf["accessors"]) - 1


def base_image(glb):
    """Texture de couleur du corps (matière du plus grand maillage)."""
    g = glb.gltf
    prim = max((p for m in g["meshes"] for p in m["primitives"]), key=lambda p: g["accessors"][p["attributes"]["POSITION"]]["count"])
    tex = g["materials"][prim["material"]]["pbrMetallicRoughness"]["baseColorTexture"]["index"]
    view = g["bufferViews"][g["images"][g["textures"][tex]["source"]]["bufferView"]]
    start = view.get("byteOffset", 0)
    return Image.open(io.BytesIO(bytes(glb.bin[start:start + view["byteLength"]]))).convert("RGB").resize((1024, 1024), Image.LANCZOS)


def draped(face, weights, first, share=0.3):
    """Vrai si un coin du triangle tient pour de bon à l'étoffe (os à partir de `first`)."""
    return any(sum(w for j, w in weights[v] if j >= first) > share for v in face)


def loose_ends(spec, hero, glb, old=None, found=None):
    """Rideaux et miettes d'un modèle préparé (glb_cloth_fit.py). old : le même avant l'étoffe ; ce que son squelette étirait
    déjà n'est pas compté. Sans lui, seule l'étoffe bouge, sur un corps au repos. found : liste où ranger les triangles étirés
    (primitive, coins, poids des points, premier os d'étoffe)."""
    cloth = Cloth(glb, hero_sheets(spec, hero), None, None, bounds(spec, hero))
    first = len(cloth.skin["joints"]) - len(expected_bones(spec, hero))
    out = []
    # Toute pièce qui porte de l'étoffe : le corps, ou une cape modelée à part (fantassin_cape.py)
    for node in [n for n in cloth.nodes if n.get("skin") == 0 and "mesh" in n]:
        for rank, prim in enumerate(glb.gltf["meshes"][node["mesh"]]["primitives"]):
            joints = read_any(glb, prim["attributes"]["JOINTS_0"])
            weights = [[(int(j), w) for j, w in zip(js, ws) if w > 0.0] for js, ws in zip(joints, read_any(glb, prim["attributes"]["WEIGHTS_0"]))]
            if any(j >= first for held in weights for j, _ in held):
                out += loose_in(cloth, node, rank, weights, first, old, found)
    return out


def loose_in(cloth, node, rank, weights, first, old, found):
    glb = cloth.glb
    prim = glb.gltf["meshes"][node["mesh"]]["primitives"][rank]
    raw = glb.read(prim["attributes"]["POSITION"])
    world = cloth.world(cloth.nodes.index(node))
    points = [from_gltf(transform(world, v, 1.0)) for v in raw]
    triangles = [int(v[0]) for v in read_any(glb, prim["indices"])]
    weld = {}
    of = [weld.setdefault(tuple(round(c, 5) for c in p), i) for i, p in enumerate(points)]
    faces = [tuple(triangles[t:t + 3]) for t in range(0, len(triangles), 3)]
    faces = [f for f in faces if any(j >= first for v in f for j, _ in weights[v])]
    out = []
    poses = cloth.rig().poses(still=old is None)
    bad = fit.stretched(faces, raw, points, weights, poses)
    if old and bad:
        attrs = old.gltf["meshes"][node["mesh"]]["primitives"][rank]["attributes"]
        was = [[(int(j), w) for j, w in zip(js, ws) if w > 0.0] for js, ws in zip(read_any(old, attrs["JOINTS_0"]), read_any(old, attrs["WEIGHTS_0"]))]
        ranks = [n for n in sorted(bad) if all(v < len(was) for v in faces[n]) and not draped(faces[n], weights, first)]
        bad -= {ranks[n] for n in fit.stretched([faces[n] for n in ranks], raw, points, was, poses, fit.RATIO * 0.9, fit.LONG_M * 0.9)}
    if found is not None:
        found += [(prim, faces[n], weights, first) for n in sorted(bad)]
    if bad:
        out.append("{} triangles d'étoffe étirés de plus de {:.0f} fois et {:.0f} cm dans les poses du jeu".format(len(bad), fit.RATIO, fit.LONG_M * 100))
    lone = cloth.crumbs(triangles, of, points)
    if lone:
        out.append("{} triangles en miettes flottantes sous l'étoffe".format(len(lone)))
    return out


def problems(spec, hero, path, before=None):
    """Écarts d'un GLB préparé : os d'étoffe absents, mal placés dans la liste ou sans tissu ; before : même modèle avant
    glb_cloth.py (fichier ou Glb), dont os (noms, ordre, repos) et clips doivent être intacts."""
    entry = spec["heroes"].get(hero) or {}
    if not entry.get("enabled"):
        return []
    wanted = expected_bones(spec, hero)
    glb = Glb(*read_glb(path))
    joints = glb.gltf["skins"][0]["joints"]
    names = [glb.gltf["nodes"][j]["name"] for j in joints]
    missing = [n for n in wanted if n not in names]
    if missing:
        return ["étoffe activée (etoffes.json) mais {} os absent(s) du modèle : {}… ; glb_cloth.py n'est pas passé".format(
            len(missing), ", ".join(missing[:3]))]
    out = []
    if names[-len(wanted):] != wanted:
        out.append("os d'étoffe ailleurs qu'en fin de squelette : les os du jeu ont changé de rang")
    heavy = [0.0] * len(names)
    for prim in (p for m in glb.gltf["meshes"] for p in m["primitives"] if "JOINTS_0" in p["attributes"]):
        for js, ws in zip(read_any(glb, prim["attributes"]["JOINTS_0"]), read_any(glb, prim["attributes"]["WEIGHTS_0"])):
            if abs(sum(ws) - 1.0) > 0.01:
                out.append("poids d'un point ≠ 1")
                break
            for j, w in zip(js, ws):
                heavy[int(j)] += w
    empty = [n for n in wanted if heavy[names.index(n)] < 1.0]
    if empty:
        out.append("os sans tissu : " + ", ".join(empty))
    old = before if isinstance(before, Glb) or not before else Glb(*read_glb(before))
    out += loose_ends(spec, hero, glb, old)
    clips = {a.get("name", "") for a in glb.gltf.get("animations", [])}
    lost = [c for c in entry.get("whip_clips", []) if c not in clips]
    if lost:
        out.append("whip_clips absents du modèle : " + ", ".join(lost))
    if old:
        was = old.gltf["skins"][0]["joints"]
        same = all({k: v for k, v in old.gltf["nodes"][a].items() if k != "children"} ==
                   {k: v for k, v in glb.gltf["nodes"][b].items() if k != "children"} for a, b in zip(was, joints))
        if joints[:len(was)] != was or not same:
            out.append("os du jeu modifiés (nom, ordre ou repos)")
        if old.gltf.get("animations") != glb.gltf.get("animations") or glb.bin[:len(old.bin)] != old.bin:
            out.append("clips modifiés")
    return out


def resew(spec, hero, glb):
    """Modèle livré avec ses propres os d'étoffe : un point resté au corps entre deux points de cape tire un fil au premier
    geste. Il prend les poids du point de cape de son triangle. Renvoie le nombre de points recousus."""
    done = 0
    for _ in range(4):
        found = []
        loose_ends(spec, hero, glb, None, found)
        moved = {}
        for prim, face, weights, first in found:
            held = {v: sum(w for j, w in weights[v] if j >= first) for v in face}
            best = max(face, key=held.get)
            if held[best] > 0.5:
                moved.update({v: (prim, best) for v in face if held[v] < 0.5})
        if not moved:
            break
        for v, (prim, best) in moved.items():
            for kind in ("JOINTS_0", "WEIGHTS_0"):
                acc = glb.gltf["accessors"][prim["attributes"][kind]]
                view = glb.gltf["bufferViews"][acc["bufferView"]]
                size = 4 * {5121: 1, 5123: 2, 5126: 4}[acc["componentType"]]
                start, stride = view.get("byteOffset", 0) + acc.get("byteOffset", 0), view.get("byteStride", size)
                glb.bin[start + v * stride:start + v * stride + size] = glb.bin[start + best * stride:start + best * stride + size]
        done += len(moved)
    return done


def write_skin(glb, prim, v, kind, values):
    """Remplace les quatre os (JOINTS_0) ou les quatre poids (WEIGHTS_0) du point v, dans le format du fichier."""
    acc = glb.gltf["accessors"][prim["attributes"][kind]]
    view = glb.gltf["bufferViews"][acc["bufferView"]]
    code, top = {5121: ("B", 255), 5123: ("H", 65535), 5126: ("f", 0)}[acc["componentType"]]
    at = view.get("byteOffset", 0) + acc.get("byteOffset", 0) + v * view.get("byteStride", 4 * struct.calcsize(code))
    if kind == "WEIGHTS_0" and top:
        whole = [round(x * top) for x in values]
        whole[0] += top - sum(whole)
        values = whole
    struct.pack_into("<4" + code, glb.bin, at, *values)


def soften(spec, hero, glb, reach):
    """Modèle livré avec ses propres os d'étoffe : adoucit le passage d'un pan à l'autre. La part d'étoffe de chaque point
    est partagée comme la moyenne de ses voisins à moins de `reach` mètres au repos, même de l'autre côté d'une fente : deux
    bords voisins partent ensemble. La part du corps ne change pas. Renvoie le nombre de points adoucis."""
    mark = glb.gltf["asset"].setdefault("extras", {})
    if reach <= 0.0 or mark.get("cloth_soften") == reach:
        return 0
    cloth = Cloth(glb, hero_sheets(spec, hero), None, None, bounds(spec, hero))
    first = len(cloth.skin["joints"]) - len(expected_bones(spec, hero))
    done = 0
    for node in [n for n in cloth.nodes if n.get("skin") == 0 and "mesh" in n]:
        world = cloth.world(cloth.nodes.index(node))
        for prim in glb.gltf["meshes"][node["mesh"]]["primitives"]:
            points = [from_gltf(transform(world, v, 1.0)) for v in glb.read(prim["attributes"]["POSITION"])]
            skin = [[(int(j), w) for j, w in zip(js, ws) if w > 0.0] for js, ws in zip(
                read_any(glb, prim["attributes"]["JOINTS_0"]), read_any(glb, prim["attributes"]["WEIGHTS_0"]))]
            step = reach / 2.0
            cells = {}
            for v, held in enumerate(skin):
                own = [(j, w) for j, w in held if j >= first]
                if own:
                    cell = cells.setdefault(tuple(math.floor(c / step) for c in points[v]), [0, [0.0] * 3, {}])
                    cell[0] += 1
                    cell[1] = [a + b for a, b in zip(cell[1], points[v])]
                    for j, w in own:
                        cell[2][j] = cell[2].get(j, 0.0) + w
            # Un petit cube = un voisin, quel que soit son nombre de points : un ourlet dense ne tire pas tout à lui
            spots = {}
            for key, (count, total, held) in cells.items():
                whole = sum(held.values())
                spots[key] = ([c / count for c in total], {j: w / whole for j, w in held.items()})
            for v, held in enumerate(skin):
                share = sum(w for j, w in held if j >= first)
                if share <= 0.0:
                    continue
                key = tuple(math.floor(c / step) for c in points[v])
                mean = {}
                for n in ((key[0] + a, key[1] + b, key[2] + c) for a in range(-2, 3) for b in range(-2, 3) for c in range(-2, 3)):
                    if n in spots:
                        near = 1.0 - dist(points[v], spots[n][0]) / reach
                        for j, w in spots[n][1].items() if near > 0.0 else ():
                            mean[j] = mean.get(j, 0.0) + w * near
                whole = sum(mean.values())
                if whole <= 0.0:
                    continue
                mixed = [(j, w) for j, w in held if j < first] + [(j, w / whole * share) for j, w in mean.items()]
                mixed = sorted(mixed, key=lambda x: (-x[1], x[0]))[:4]
                kept = sum(w for _, w in mixed)
                mixed = [(j, w / kept) for j, w in mixed] + [(0, 0.0)] * (4 - len(mixed))
                write_skin(glb, prim, v, "JOINTS_0", [j for j, _ in mixed])
                write_skin(glb, prim, v, "WEIGHTS_0", [w for _, w in mixed])
                done += 1
    mark["cloth_soften"] = reach
    return done


def main(hero, path):
    with open(SPEC, encoding="utf-8") as f:
        spec = json.load(f)
    sheets = hero_sheets(spec, hero)
    if not sheets:
        return "aucune étoffe pour " + hero
    glb = Glb(*read_glb(path))
    names = {n.get("name") for n in glb.gltf["nodes"]}
    if set(expected_bones(spec, hero)) <= names:
        glb.bin = bytearray(glb.bin)
        soft = soften(spec, hero, glb, float(spec["heroes"][hero].get("soften", 0.0)))
        sewn = resew(spec, hero, glb)
        if soft or sewn:
            glb.write(path)
        wrong = problems(spec, hero, path)
        if wrong:
            raise ValueError(" ; ".join(wrong))
        return "os d'étoffe déjà présents, {} points adoucis, {} recousus".format(soft, sewn)
    if len(glb.gltf.get("skins", [])) != 1:
        raise ValueError("un seul squelette attendu")
    before = Glb(copy.deepcopy(glb.gltf), glb.bin)
    done = Cloth(glb, sheets, base_image(glb), spec["heroes"][hero].get("sleeve"), bounds(spec, hero)).apply()
    glb.write(path)
    wrong = problems(spec, hero, path, before)
    if wrong:
        raise ValueError(" ; ".join(wrong))
    return done


if __name__ == "__main__":
    print("{} : {}".format(sys.argv[2], main(sys.argv[1], sys.argv[2])))
