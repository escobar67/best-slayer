"""Aperçu éclairé de maillages texturés, rendu par OpenGL hors écran (moderngl, EGL : pas de serveur graphique).

Sert à juger une tête ou une coiffure de héros sans lancer le jeu (preview_hair.py) : vrai tampon de profondeur,
textures filtrées, lumière principale, contre-jour et ombre douce, faces doubles. Repère du héros (glTF) : X vers sa
gauche, Y vers le haut, Z vers l'avant.
Dépendance : `python3 -m pip install --break-system-packages moderngl`.
"""
import cv2
import moderngl
import numpy as np

VERT = """
#version 330
uniform mat4 mvp;
in vec3 in_pos;
in vec3 in_nrm;
in vec2 in_uv;
out vec3 v_nrm;
out vec2 v_uv;
void main() {
    v_nrm = in_nrm;
    v_uv = in_uv;
    gl_Position = mvp * vec4(in_pos, 1.0);
}
"""

FRAG = """
#version 330
uniform sampler2D tex;
uniform vec3 to_cam;
uniform vec3 key;
uniform vec3 rim;
uniform float spec_power;
uniform float spec_amount;
in vec3 v_nrm;
in vec2 v_uv;
out vec4 color;
void main() {
    vec3 n = normalize(v_nrm);
    if (!gl_FrontFacing && dot(n, to_cam) < 0.0) n = -n;
    if (dot(n, to_cam) < 0.0) n = -n;
    vec3 albedo = texture(tex, v_uv).rgb;
    float lam = max(dot(n, key), 0.0);
    float wrap = max((dot(n, key) + 0.4) / 1.4, 0.0);
    vec3 h = normalize(key + to_cam);
    float spec = pow(max(dot(n, h), 0.0), spec_power) * spec_amount;
    float r = pow(max(dot(n, rim), 0.0), 3.0);
    vec3 lit = albedo * (0.30 + 0.55 * wrap + 0.35 * lam) + vec3(spec) + vec3(0.80, 0.78, 0.72) * r * 0.30;
    color = vec4(lit, 1.0);
}
"""


def _unit(v):
    return v / (np.linalg.norm(v) + 1e-12)


class Renderer:
    """Contexte réutilisable. layers = [(positions, normales, UV, triangles, texture BGR, réglages)]."""

    def __init__(self, size=520, samples=4):
        self.ctx = moderngl.create_standalone_context(backend="egl")
        self.size = size
        self.prog = self.ctx.program(vertex_shader=VERT, fragment_shader=FRAG)
        self.fbo = self.ctx.framebuffer(
            color_attachments=[self.ctx.renderbuffer((size, size), 4, samples=samples)],
            depth_attachment=self.ctx.depth_renderbuffer((size, size), samples=samples))
        self.out = self.ctx.simple_framebuffer((size, size))
        self.ctx.enable(moderngl.DEPTH_TEST)
        self._layers = []

    def load(self, layers):
        for vao, tex, _ in self._layers:
            vao.release()
            tex.release()
        self._layers = []
        for pos, nrm, uv, tris, image, opts in layers:
            data = np.hstack([pos[tris.reshape(-1)], nrm[tris.reshape(-1)], uv[tris.reshape(-1)]]).astype("f4")
            vbo = self.ctx.buffer(data.tobytes())
            vao = self.ctx.vertex_array(self.prog, [(vbo, "3f 3f 2f", "in_pos", "in_nrm", "in_uv")])
            rgb = np.ascontiguousarray(image[::-1, :, ::-1])     # ligne 0 en bas pour OpenGL
            tex = self.ctx.texture((rgb.shape[1], rgb.shape[0]), 3, rgb.tobytes())
            tex.build_mipmaps()
            tex.filter = (moderngl.LINEAR_MIPMAP_LINEAR, moderngl.LINEAR)
            tex.repeat_x = True
            tex.repeat_y = False
            self._layers.append((vao, tex, opts))

    def render(self, yaw_deg=0.0, pitch_deg=5.0, extent=0.32, center=(0, 0, 0), background=(46, 40, 40)):
        """Image BGR ; caméra orthographique à `yaw_deg` (0 : de face ; 90 : côté gauche du héros ; 180 : de dos)."""
        yaw, pitch = np.radians(yaw_deg), np.radians(pitch_deg)
        back = np.array([np.sin(yaw) * np.cos(pitch), np.sin(pitch), np.cos(yaw) * np.cos(pitch)])
        right = _unit(np.cross([0.0, 1.0, 0.0], back))
        up = np.cross(back, right)
        c = np.asarray(center, float)
        half = extent / 2
        view = np.eye(4)
        view[0, :3], view[1, :3], view[2, :3] = right, up, back
        view[:3, 3] = -view[:3, :3] @ c
        proj = np.diag([1 / half, 1 / half, -1 / 2.0, 1.0])
        mvp = (proj @ view).astype("f4")
        key = _unit(-0.45 * right + 0.65 * np.array([0, 1, 0]) + 0.6 * back)
        rim = _unit(0.55 * right + 0.35 * np.array([0, 1, 0]) - 0.75 * back)
        self.fbo.use()
        self.fbo.clear(*(np.array(background[::-1]) / 255.0), 1.0)
        self.prog["mvp"].write(mvp.T.tobytes())
        self.prog["to_cam"].value = tuple(back)
        self.prog["key"].value = tuple(key)
        self.prog["rim"].value = tuple(rim)
        for vao, tex, opts in self._layers:
            self.prog["spec_power"].value = opts.get("spec_power", 24.0)
            self.prog["spec_amount"].value = opts.get("spec", 0.12)
            tex.use(0)
            vao.render()
        self.ctx.copy_framebuffer(self.out, self.fbo)
        img = np.frombuffer(self.out.read(components=3), np.uint8).reshape(self.size, self.size, 3)
        return cv2.cvtColor(img[::-1], cv2.COLOR_RGB2BGR)
