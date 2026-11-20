"""Repères du visage (MediaPipe Face Mesh, 478 points avec iris) : python3.12 detect.py <image> <sortie.json> [x0,y0,x1,y1]"""
import sys, json, numpy as np, cv2, mediapipe as mp
img = cv2.imread(sys.argv[1]); H0, W0 = img.shape[:2]; ox = oy = 0
if len(sys.argv) > 3:
    x0, y0, x1, y1 = map(int, sys.argv[3].split(",")); img = img[y0:y1, x0:x1]; ox, oy = x0, y0
h, w = img.shape[:2]; k = max(1.0, 640 / max(h, w)); big = cv2.resize(img, (int(w * k), int(h * k)), interpolation=cv2.INTER_LANCZOS4)
with mp.solutions.face_mesh.FaceMesh(static_image_mode=True, max_num_faces=1, refine_landmarks=True, min_detection_confidence=0.2) as fm:
    res = fm.process(cv2.cvtColor(big, cv2.COLOR_BGR2RGB))
if not res.multi_face_landmarks: print("aucun visage"); sys.exit(1)
L = res.multi_face_landmarks[0].landmark; bw, bh = big.shape[1], big.shape[0]
pts = [[ox + p.x * bw / k, oy + p.y * bh / k, p.z * bw / k] for p in L]
json.dump(pts, open(sys.argv[2], "w")); print(len(pts), "repères | yeux", np.round(pts[468][:2], 1), np.round(pts[473][:2], 1))
