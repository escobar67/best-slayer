import cv2,numpy as np,json,math
S=4
m=(cv2.imread('/tmp/claude-0/r80/vit_mask.png',0)>127).astype(np.uint8)
cs,_=cv2.findContours(m,cv2.RETR_EXTERNAL,cv2.CHAIN_APPROX_NONE)
full=np.zeros_like(m); cv2.drawContours(full,[max(cs,key=cv2.contourArea)],-1,1,-1)
big=cv2.GaussianBlur(cv2.resize(full*255,None,fx=S,fy=S,interpolation=cv2.INTER_LINEAR),(0,0),6)>127
big=big.astype(np.uint8)
def poly(pts): 
    z=np.zeros_like(big); cv2.fillPoly(z,[np.int32(np.array(pts)*S)],1); return z
# Doublure de fer (vue 3 : sous le bloc de la gemme jusqu'au bout de la queue, côté creux)
L=[(305,300),(250,322),(195,357),(142,402),(102,456),(80,520),(82,580),(106,610)]
lining=big & poly(L+[(140,660),(430,660),(430,300)])
# Bloc de la gemme (face plate, vue 3)
G=[(258,98),(366,92),(370,302),(258,304)]
gemblock=big & poly(G)
stone=big & (1-lining) & (1-gemblock)
# Voussoirs : rayons depuis le centre de l'arc extérieur
def circ(p1,p2,p3):
    p1,p2,p3=map(np.array,(p1,p2,p3)); A=np.array([p2-p1,p3-p1])*2.0; b=np.array([p2@p2-p1@p1,p3@p3-p1@p1]); return np.linalg.solve(A,b)
c=circ((330,30),(55,300),(90,590))
rng=np.random.default_rng(7)
a0=math.atan2(30-c[1],330-c[0])%(2*math.pi); a1=math.atan2(610-c[1],120-c[0])%(2*math.pi)
angles=np.linspace(a0,a1,13)[1:-1]+rng.normal(0,0.012,11)
pieces=[]
labels=np.zeros(big.shape,np.int32)
yy,xx=np.mgrid[0:big.shape[0],0:big.shape[1]]
ang=np.arctan2(yy/S-c[1],xx/S-c[0])%(2*np.pi)
# angles vont de a0 (haut) à a1 (bas) ; secteur k
sect=np.digitize(ang,np.sort(angles)) if a0<a1 else None
def contours(mask):
    cs,_=cv2.findContours(mask.astype(np.uint8),cv2.RETR_EXTERNAL,cv2.CHAIN_APPROX_NONE)
    out=[]
    for cc in cs:
        if cv2.contourArea(cc)<S*S*30: continue
        ap=cv2.approxPolyDP(cc,0.8*S,True)[:,0,:]/S
        out.append(ap.round(2).tolist())
    return out
srt=np.sort(angles)
for k in range(len(srt)+1):
    lo=-9 if k==0 else srt[k-1]; hi=9 if k==len(srt) else srt[k]
    sec=stone & ((ang>=lo)&(ang<hi)).astype(np.uint8)
    for p in contours(sec): pieces.append({'kind':'stone','poly':p})
for p in contours(gemblock): pieces.append({'kind':'gemblock','poly':p})
for p in contours(lining): pieces.append({'kind':'lining','poly':p})
# Bandeau : bande de 30 px au-dessus de la doublure, du bord gauche au bloc de la gemme
off=[(x+6,y-30) for x,y in L[:6]][::-1]
band=big & poly([(x,y) for x,y in L[:6]][::-1] and (L[:6]+off[::-1][::-1]) ) if False else None
B=L[:6]
top=[(x+4,y-32) for x,y in B]
band=big & poly(B+top[::-1]) & (1-gemblock)
for p in contours(band): pieces.append({'kind':'ledge','poly':p})
outline=contours(big)[0]
arches=[{'c':(80,308),'w':30,'h':64,'tilt':-24},{'c':(128,268),'w':36,'h':72,'tilt':-18},{'c':(203,206),'w':44,'h':78,'tilt':-10}]
gem={'c':(312,198),'w':52,'h':118}
json.dump({'_doc':'Rempart v2 de Brèche, profil de la vue 3 du concept (pixels de forge_weapon_breche.cutout, y vers le bas ; hauteur 28..623 = 0,96 m)','outline':outline,'center':c.round(2).tolist(),'pieces':pieces,'arches':arches,'gem':gem},open('/tmp/claude-0/r80/rp/rempart_profile.json','w'),indent=0)
vis=cv2.imread('/tmp/claude-0/r80/vit_rgb.png')//2
col={'stone':(200,200,200),'gemblock':(0,200,255),'lining':(255,120,0),'ledge':(0,255,0)}
for p in pieces: cv2.polylines(vis,[np.int32(p['poly'])],True,col[p['kind']],1)
for a in arches: cv2.ellipse(vis,(a['c'],(a['w'],a['h']),a['tilt']),(0,0,255),1)
cv2.imwrite('/tmp/claude-0/r80/rp/pieces.png',vis)
print(len(pieces),[p['kind'] for p in pieces].count('stone'),'center',c)
# Bord creux de la doublure (côté héros) : points du contour de la doublure loin de la ligne L
d=json.load(open('/tmp/claude-0/r80/rp/rempart_profile.json'))
Lp=np.array(L,float)
def dseg(p):
    best=1e9
    for a,b in zip(Lp[:-1],Lp[1:]):
        t=np.clip(np.dot(p-a,b-a)/np.dot(b-a,b-a),0,1); best=min(best,np.linalg.norm(p-(a+t*(b-a))))
    return best
lin=[p for p in d['pieces'] if p['kind']=='lining'][0]['poly']
d['inner_edge']=[q for q in lin if dseg(np.array(q))>10]
json.dump(d,open('/tmp/claude-0/r80/rp/rempart_profile.json','w'))
print(len(d['inner_edge']))
