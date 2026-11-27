"""Fantassin v20 (cloud) : décalque des ARMES -> ajoute `armes` à v20_trace.json.
Épée : lame (silhouette coupée avant la garde), plaques de pierre (masque gris), laiton (garde, bague, pommeau) ; lames dorsales :
les 4 lames courbes (silhouette hors du disque central et du laiton), centre de la croix, axes des deux manches.
    python3 v20_trace_armes.py
"""
import os, json, numpy as np, cv2
HERE = os.path.dirname(os.path.abspath(__file__)); REPO = os.path.abspath(os.path.join(HERE, '../../../..'))
PL = cv2.imread(os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-26/planche_equipement.png'))
import v20_trace as TR

def cont(m, eps=0.8, aire=80):
    cs, _ = cv2.findContours(m.astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    return [cv2.approxPolyDP(c, eps, True)[:, 0, :].tolist() for c in cs if cv2.contourArea(c) >= aire]
def main():
    T = json.load(open(os.path.join(HERE, 'v20_trace.json'))); out = {}
    x0, y0, x1, y1 = TR.CROPS['epee']; c = PL[y0:y1, x0:x1]; m = TR.masque(c); R = TR.regions(c)
    X = np.arange(m.shape[1])[None, :] + x0
    lame = m.astype(bool) & (X < 790); lame = cv2.morphologyEx(lame.astype(np.uint8), cv2.MORPH_OPEN, np.ones((3, 3), np.uint8))
    pierre = (R['pierre'] & m.astype(bool) & (X < 800)).astype(np.uint8); pierre = cv2.morphologyEx(pierre, cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8))
    pierre = cv2.morphologyEx(pierre, cv2.MORPH_OPEN, np.ones((5, 5), np.uint8))
    lait = (R['laiton'] & m.astype(bool)).astype(np.uint8); lait = cv2.morphologyEx(lait, cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8))
    sh = lambda L: [[[p[0] + x0, p[1] + y0] for p in q] for q in L]
    out['epee'] = dict(lame=sh(cont(lame, 0.8, 500)), pierre=sh(cont(pierre, 3.0, 300)), laiton=sh(cont(lait, 1.0, 60)))
    x0, y0, x1, y1 = TR.CROPS['lames']; c = PL[y0:y1, x0:x1]; m = TR.masque(c).astype(bool); R = TR.regions(c)
    yy, xx = np.mgrid[0:m.shape[0], 0:m.shape[1]]; cx, cy = 1440 - x0, 212 - y0; d = np.hypot(xx - cx, yy - cy)
    bl = m & (d > 112) & ~cv2.dilate(R['laiton'].astype(np.uint8), np.ones((5, 5), np.uint8)).astype(bool)
    bl = cv2.morphologyEx(bl.astype(np.uint8), cv2.MORPH_OPEN, np.ones((3, 3), np.uint8))
    lames = sorted(cont(bl, 0.8, 800), key=lambda q: (np.mean([p[1] for p in q]) > cy, np.mean([p[0] for p in q])))
    lait = (R['laiton'] & m).astype(np.uint8)
    out['lames'] = dict(centre=[1440, 212], lames=sh(lames) if False else [[[p[0] + x0, p[1] + y0] for p in q] for q in lames],
                        laiton=[[[p[0] + x0, p[1] + y0] for p in q] for q in cont(lait, 1.0, 40)])
    T['armes'] = out; json.dump(T, open(os.path.join(HERE, 'v20_trace.json'), 'w'), ensure_ascii=False)
    print({k: {kk: [len(q) for q in vv] if isinstance(vv, list) and vv and isinstance(vv[0], list) else vv for kk, vv in v.items()} for k, v in out.items()})
    o = PL.copy()
    for k, v in out.items():
        for kk, vv in v.items():
            if kk == 'centre': continue
            for q in vv: cv2.polylines(o, [np.array(q, np.int32)], True, (0, 255, 0) if kk in ('lame', 'lames') else (0, 200, 255) if kk == 'laiton' else (255, 0, 255), 1)
    cv2.imwrite('/tmp/v20/armes_trace.png', np.vstack([o[60:320, 20:1110], np.hstack([o[30:375, 1110:1770], np.zeros((345, 430, 3), np.uint8)])]))
if __name__ == '__main__': main()
