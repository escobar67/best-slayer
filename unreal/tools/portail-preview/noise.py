"""Planche de bruit des portails : R aléatoire, G la même décalée de (37, 17), pour lire un bruit 3D en une fois."""
import os
import numpy as np
from PIL import Image
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "BestSlayer", "Data", "matieres_effets", "portail_bruit.png")
r = np.random.default_rng(7).integers(0, 256, (256, 256), dtype=np.uint8)
g = np.roll(r, (-17, -37), (0, 1))
Image.fromarray(np.dstack([r, g, np.zeros_like(r)])).save(OUT, optimize=True)
