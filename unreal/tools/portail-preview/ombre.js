// Rend portail.hlsl sur des captures, sans Unreal : node ombre.js <travail.json>. Voir ombre.py.
const fs = require('fs'), path = require('path'), { chromium } = require('playwright');
const job = JSON.parse(fs.readFileSync(process.argv[2]));
const GLSL = `#version 300 es
precision highp float; precision highp int;
#define float2 vec2
#define float3 vec3
#define float4 vec4
#define lerp mix
#define frac fract
#define atan2(y, x) atan(y, x)
#define saturate(x) clamp(x, 0.0, 1.0)
#define TEX(t, uv) textureLod(t, uv, 0.0)
#define TEXL(t, uv, n) textureLod(t, uv, n)
uniform sampler2D Bruit, Arene, Fond;
uniform vec2 Taille; uniform float Tps, Focale, Tangage, Haut; uniform vec4 A, B, C; uniform vec3 Teinte; uniform float Calme;
const float Pixel = 1.0 / 777.0; uniform vec2 Vu; float Grain;
out vec4 Sortie;
`;
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] });
  const page = await b.newPage();
  const url = f => 'data:image/' + (f.endsWith('png') ? 'png' : 'jpeg') + ';base64,' + fs.readFileSync(f).toString('base64');
  const lib = fs.readFileSync(path.join(__dirname, 'portail.hlsl'), 'utf8');
  await page.evaluate(() => {
    const c = document.createElement('canvas'), g = c.getContext('webgl2'); window.g = g;
    g.getExtension('EXT_color_buffer_float'); g.getExtension('OES_texture_float_linear');
    window.tex = async (src, unit, linear) => { const i = new Image(); i.src = src; await i.decode(); const t = g.createTexture(); g.activeTexture(g.TEXTURE0 + unit); g.bindTexture(g.TEXTURE_2D, t);
      g.pixelStorei(g.UNPACK_COLORSPACE_CONVERSION_WEBGL, g.NONE);
      g.texImage2D(g.TEXTURE_2D, 0, g.RGBA8, g.RGBA, g.UNSIGNED_BYTE, i); for (const k of [g.TEXTURE_MIN_FILTER, g.TEXTURE_MAG_FILTER]) g.texParameteri(g.TEXTURE_2D, k, g.LINEAR);
      if (unit) { g.generateMipmap(g.TEXTURE_2D); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR_MIPMAP_LINEAR); }
      if (unit) for (const k of [g.TEXTURE_WRAP_S, g.TEXTURE_WRAP_T]) g.texParameteri(g.TEXTURE_2D, k, g.CLAMP_TO_EDGE); };
    window.prog = (fsrc) => { const p = g.createProgram(); for (const [k, s] of [[g.VERTEX_SHADER, '#version 300 es\nvoid main(){vec2 v=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(v*2.-1.,0,1);}'], [g.FRAGMENT_SHADER, fsrc]]) { const h = g.createShader(k); g.shaderSource(h, s); g.compileShader(h); if (!g.getShaderParameter(h, g.COMPILE_STATUS)) throw new Error(g.getShaderInfoLog(h)); g.attachShader(p, h); } g.linkProgram(p); if (!g.getProgramParameter(p, g.LINK_STATUS)) throw new Error(g.getProgramInfoLog(p)); return p; };
  });
  const progs = {};
  await page.evaluate(s => window.tex(s, 0), url(job.bruit));
  for (const v of job.vues) {
    const t0 = Date.now();
    if (!progs[v.scene]) { progs[v.scene] = 1; await page.evaluate(([n, s]) => { (window.P ||= {})[n] = window.prog(s); }, [v.scene, GLSL + lib + job.grain + job.scenes[v.scene]]); }
    await page.evaluate(s => window.tex(s, 1), url(v.arene || job.bruit));
    const fond = v.fond ? fs.readFileSync(v.fond).toString('base64') : null;
    const [x, y, w, h] = v.zone;
    const out = await page.evaluate(async ({ v, fond, x, y, w, h }) => {
      const g = window.g, p = window.P[v.scene]; g.useProgram(p);
      g.activeTexture(g.TEXTURE2); const ft = g.createTexture(); g.bindTexture(g.TEXTURE_2D, ft);
      const fb = new Float32Array(await (await fetch('data:application/octet-stream;base64,' + fond)).arrayBuffer());
      g.texImage2D(g.TEXTURE_2D, 0, g.RGB32F, v.taille[0], v.taille[1], 0, g.RGB, g.FLOAT, fb); for (const k of [g.TEXTURE_MIN_FILTER, g.TEXTURE_MAG_FILTER]) g.texParameteri(g.TEXTURE_2D, k, g.NEAREST);
      const o = g.createTexture(); g.activeTexture(g.TEXTURE3); g.bindTexture(g.TEXTURE_2D, o); g.texImage2D(g.TEXTURE_2D, 0, g.RGBA32F, w, h, 0, g.RGBA, g.FLOAT, null);
      const f = g.createFramebuffer(); g.bindFramebuffer(g.FRAMEBUFFER, f); g.framebufferTexture2D(g.FRAMEBUFFER, g.COLOR_ATTACHMENT0, g.TEXTURE_2D, o, 0); g.viewport(0, 0, w, h);
      const L = n => g.getUniformLocation(p, n);
      g.uniform1i(L('Bruit'), 0); g.uniform1i(L('Arene'), 1); g.uniform1i(L('Fond'), 2); g.uniform2f(L('Taille'), ...v.taille);
      g.uniform1f(L('Tps'), v.t); g.uniform1f(L('Focale'), v.focale); g.uniform1f(L('Tangage'), v.tangage || 0); g.uniform1f(L('Haut'), v.haut || 0); g.uniform1f(L('Calme'), v.calme || 0); g.uniform2f(L('Vu'), ...(v.vu || [0, 1]));
      for (const k of ['A', 'B', 'C']) if (v[k]) g.uniform4f(L(k), ...v[k]); g.uniform3f(L('Teinte'), ...v.teinte);
      g.uniform2f(L('Coin'), x, y);
      // par bandes : le rendu logiciel rend la main entre deux
      g.enable(g.SCISSOR_TEST); for (let s = 0; s < h; s += 64) { g.scissor(0, s, w, 64); g.drawArrays(g.TRIANGLES, 0, 3); g.finish(); } g.disable(g.SCISSOR_TEST);
      const px = new Float32Array(w * h * 4); g.readPixels(0, 0, w, h, g.RGBA, g.FLOAT, px); g.deleteTexture(o); g.deleteTexture(ft); g.deleteFramebuffer(f);
      const u = new Uint8Array(px.buffer); let s = ''; for (let i = 0; i < u.length; i += 32768) s += String.fromCharCode.apply(null, u.subarray(i, i + 32768)); return btoa(s);
    }, { v, fond, x, y, w, h });
    fs.writeFileSync(v.sortie, Buffer.from(out, 'base64'));
    console.log(path.basename(v.sortie), (Date.now() - t0) + ' ms');
  }
  await b.close();
})().catch(e => { console.error(String(e).slice(0, 3000)); process.exit(1); });
