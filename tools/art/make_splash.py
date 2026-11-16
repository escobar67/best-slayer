# Image de démarrage (remplace l'écran gris « Godot ») : le logo validé centré sur le fond sombre du menu titre.
# Usage : python3 tools/art/make_splash.py assets/ui/astral/title.png assets/ui/splash/boot_splash.png
import sys
from PIL import Image

logo = Image.open(sys.argv[1]).convert("RGBA")
W, H = 1920, 1080
bg = Image.new("RGBA", (W, H), (18, 15, 23, 255))   # = main_menu.gd, Color(0.07, 0.06, 0.09)
w = int(W * 0.5)
h = int(logo.height * w / logo.width)
bg.alpha_composite(logo.resize((w, h), Image.LANCZOS), ((W - w) // 2, (H - h) // 2))
bg.convert("RGB").save(sys.argv[2])
