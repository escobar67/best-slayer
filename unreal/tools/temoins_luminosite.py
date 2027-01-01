"""Silhouettes des témoins de luminosité (options, onglet Écran) : les vrais modèles des quatre ennemis de base, de face, à la même échelle.
Usage, depuis la racine du dépôt : python3 unreal/tools/temoins_luminosite.py
Écrit Private/UI/Menus/BSMenuSilhouettes.h : des rectangles pleins, sans texture à importer."""
import json,struct,numpy as np
from PIL import Image,ImageDraw
def load(n):
    b=open(f"assets/models/enemies/enm_{n}_tripo_rig.glb","rb").read()
    L=struct.unpack("<I",b[12:16])[0]; j=json.loads(b[20:20+L]); B=b[28+L:]
    def acc(i):
        a=j['accessors'][i]; v=j['bufferViews'][a['bufferView']]
        T={5126:'f4',5125:'u4',5123:'u2',5121:'u1'}[a['componentType']]; k={'SCALAR':1,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
        o=v.get('byteOffset',0)+a.get('byteOffset',0); s=v.get('byteStride') or k*np.dtype(T).itemsize
        return np.ndarray((a['count'],k),dtype='<'+T,buffer=B,offset=o,strides=(s,np.dtype(T).itemsize)).copy()
    N=j['nodes']; par={c:i for i,x in enumerate(N) for c in x.get('children',[])}
    def loc(x):
        if 'matrix' in x: return np.array(x['matrix']).reshape(4,4).T
        t=x.get('translation',[0,0,0]);q=x.get('rotation',[0,0,0,1]);s=x.get('scale',[1,1,1]);a,b,c,d=q
        R=np.array([[1-2*(b*b+c*c),2*(a*b-c*d),2*(a*c+b*d)],[2*(a*b+c*d),1-2*(a*a+c*c),2*(b*c-a*d)],[2*(a*c-b*d),2*(b*c+a*d),1-2*(a*a+b*b)]])
        M=np.eye(4);M[:3,:3]=R*np.array(s);M[:3,3]=t;return M
    def glo(i): return (glo(par[i]) if i in par else np.eye(4))@loc(N[i])
    m=next(i for i,x in enumerate(N) if 'mesh' in x and 'skin' in x); sk=j['skins'][N[m]['skin']]
    ib=acc(sk['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1); J=np.array([glo(k)@ib[i] for i,k in enumerate(sk['joints'])])
    V=[];F=[];o=0
    for p in j['meshes'][N[m]['mesh']]['primitives']:
        A=p['attributes'];P=acc(A['POSITION']);P=np.c_[P,np.ones(len(P))];w=acc(A['WEIGHTS_0']).astype(float);w/=w.sum(1,keepdims=True);jj=acc(A['JOINTS_0'])
        V.append(np.einsum('nk,nkij,nj->ni',w,J[jj],P)[:,:3]);F.append(acc(p['indices']).reshape(-1,3)+o);o+=len(P)
    return np.vstack(V),np.vstack(F)
OUT = "unreal/BestSlayer/Source/BestSlayer/Private/UI/Menus/BSMenuSilhouettes.h"
ROWS = 106  # hauteur du plus grand, un rang par pixel en 1080p
FOES = [("petard", "Petard"), ("faucheur", "Faucheur"), ("tireur", "Tireur"), ("tank", "Tank")]
if __name__ == "__main__":
    bodies = [(name, *load(n)) for n, name in FOES]
    scale = ROWS / max(V[:, 1].max() - V[:, 1].min() for _, V, _ in bodies)
    out = ["// Généré par unreal/tools/temoins_luminosite.py depuis assets/models/enemies : ne pas modifier.", "#pragma once", "#include \"CoreMinimal.h\"",
           "namespace BSMenuSilhouettes", "{", f"/** Rangs du plus grand. X depuis l'axe, Y depuis les pieds, vers le haut. */", f"constexpr int32 Rows = {ROWS};", "struct FBar { int32 X0, X1, Y0, Y1; };"]
    K = 8
    for name, V, F in bodies:
        x = (V[:, 0] - (V[:, 0].max() + V[:, 0].min()) / 2) * scale; y = (V[:, 1] - V[:, 1].min()) * scale
        w = int(abs(x).max()) + 2; h = int(y.max()) + 1
        im = Image.new("L", (2 * w * K, h * K)); d = ImageDraw.Draw(im)
        for f in F: d.polygon([((x[k] + w) * K, y[k] * K) for k in f], fill=255)
        m = np.asarray(im.resize((2 * w, h), Image.BOX)) > 110
        live, bars = {}, []
        for r in range(h + 1):
            row = np.r_[False, m[r], False] if r < h else np.zeros(2 * w + 2, bool)
            e = np.flatnonzero(row[1:] != row[:-1]); runs = {(int(a), int(b)) for a, b in zip(e[::2], e[1::2])}
            for k in [k for k in live if k not in runs]: bars.append((k[0] - w, k[1] - w, live.pop(k), r))
            for k in runs: live.setdefault(k, r)
        print(name, len(bars), "rectangles")
        out.append(f"inline constexpr FBar {name}[] = {{" + ", ".join("{%d, %d, %d, %d}" % b for b in sorted(bars, key=lambda b: b[2])) + "};")
    open(OUT, "w", encoding="utf-8").write("\n".join(out + ["}", ""]))
