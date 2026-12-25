"""Agrandit un fond d'écran deux fois, en local (rien ne sort de la machine) : 1920×1080 → 3840×2160.

  python3 unreal/tools/agrandir_fonds.py realesr-general-x4v3.pth accueil hub     (demande numpy, pillow, onnx, onnxruntime)

Poids : projet Real-ESRGAN (licence BSD-3), github.com/xinntao/Real-ESRGAN, version v0.2.5.0 ; ils ne partent pas avec le jeu.
Lit assets/ui/astral/bg_<nom>.jpg, écrit unreal/BestSlayer/Data/fonds/<nom>.jpg. L'original reste mêlé à 28 % : pas de détail inventé.
"""
import pickle
import sys
import zipfile
from pathlib import Path

import numpy as np
import onnxruntime as ort
from onnx import helper as h,numpy_helper as nh,TensorProto as T
from PIL import Image
REPO = Path(__file__).resolve().parents[2]
z=zipfile.ZipFile(sys.argv[1]); root=[n for n in z.namelist() if n.endswith('data.pkl')][0][:-8]
def rebuild(st,off,size,stride,*a):
    key,dt=st; d=np.frombuffer(z.read(root+'data/'+key),dt); return d[off:off+int(np.prod(size))].reshape(size)
class U(pickle.Unpickler):
    def find_class(s,m,n):
        if n=='_rebuild_tensor_v2': return rebuild
        if n=='OrderedDict': return type('OD',(dict,),{})
        if n=='FloatStorage': return np.float32
        if n=='HalfStorage': return np.float16
        raise Exception((m,n))
    def persistent_load(s,p): return (p[2],p[1])
d=U(z.open(root+'data.pkl')).load(); d=d.get('params_ema',d.get('params',d))
nodes=[];ini=[];cur='x'
ids=sorted({int(k.split('.')[1]) for k in d})
for i in ids:
    w=d[f'body.{i}.weight'].astype(np.float32)
    if w.ndim==4:
        ini+=[nh.from_array(w.copy(),f'w{i}'),nh.from_array(d[f'body.{i}.bias'].astype(np.float32).copy(),f'b{i}')]
        nodes.append(h.make_node('Conv',[cur,f'w{i}',f'b{i}'],[f'o{i}'],pads=[1]*4,kernel_shape=[3,3]))
    else:
        ini.append(nh.from_array(w.reshape(-1,1,1).copy(),f'w{i}')); nodes.append(h.make_node('PRelu',[cur,f'w{i}'],[f'o{i}']))
    cur=f'o{i}'
nodes.append(h.make_node('DepthToSpace',[cur],['ps'],blocksize=4,mode='CRD'))
ini.append(nh.from_array(np.array([1,1,4,4],np.float32),'sc'))
nodes+= [h.make_node('Resize',['x','','sc'],['up'],mode='nearest',coordinate_transformation_mode='asymmetric',nearest_mode='floor'),h.make_node('Add',['ps','up'],['y'])]
g=h.make_graph(nodes,'g',[h.make_tensor_value_info('x',T.FLOAT,[1,3,None,None])],[h.make_tensor_value_info('y',T.FLOAT,[1,3,None,None])],ini)
m=h.make_model(g,opset_imports=[h.make_opsetid('',16)]); m.ir_version=8
o=ort.SessionOptions(); o.intra_op_num_threads=2
S=ort.InferenceSession(m.SerializeToString(),o,providers=['CPUExecutionProvider'])
for name in sys.argv[2:]:
    im=Image.open(REPO/f'assets/ui/astral/bg_{name}.jpg').convert('RGB'); a=np.asarray(im,np.float32)/255; H,W=a.shape[:2]; out=np.zeros((H*2,W*2,3),np.float32)
    t=360;p=16
    for y in range(0,H,t):
        for x in range(0,W,t):
            y0,x0=max(y-p,0),max(x-p,0); c=a[y0:y+t+p,x0:x+t+p].transpose(2,0,1)[None]
            r=S.run(None,{'x':c})[0][0].transpose(1,2,0).clip(0,1); r=Image.fromarray((r*255+.5).astype('uint8')); r=np.asarray(r.resize((r.width//2,r.height//2),Image.BOX),np.float32)/255
            h2,w2=min(t,H-y)*2,min(t,W-x)*2; oy,ox=(y-y0)*2,(x-x0)*2
            out[y*2:y*2+h2,x*2:x*2+w2]=r[oy:oy+h2,ox:ox+w2]
    b=np.asarray(im.resize((W*2,H*2),Image.LANCZOS),np.float32)/255
    out=(.72*out+.28*b).clip(0,1)
    big = Image.fromarray((out*255+.5).astype('uint8'))
    big.save(REPO/f'unreal/BestSlayer/Data/fonds/{name}.jpg',quality=86,subsampling=0,optimize=True)
    # Sous 1440p le jeu lit celui-ci (BSMenuWidget.cpp, WantsLight)
    big.resize((1920,1080),Image.LANCZOS).save(REPO/f'unreal/BestSlayer/Data/fonds/1080/{name}.jpg',quality=90,subsampling=0,optimize=True)
