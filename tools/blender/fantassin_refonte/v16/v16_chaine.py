"""Fantassin v16 : chaîne complète (≈ 2 s hors rendus), depuis 16_modele.blend (objets v15 intacts).
Console MCP : import sys; sys.path.insert(0, r"C:\\Users\\escoj\\Documents\\best-slayer\\.scratch\\fantassin-v16\\s16"); import v16_chaine as V; V.tout()
Rendus : V.planches('c3') -> r16\\c3_corps.jpg, r16\\c3_buste.jpg (passer par K.bg si l'appel MCP risque d'expirer)."""
import v16pc as P16, v16_corps as C, v16_cheveux as H, v16_mesure as M, v16_planche as PL
def tout():
    r = C.tout(); r['cheveux'] = (H.raccourcir(), H.degager(), H.mesures())
    r['bras_cm_v15'] = M.sections('CORPS15'); r['bras_cm_v16'] = M.sections('CORPS16'); return r
def planches(pre='c3'):
    return PL.corps_entier(P16.R16 + '\\%s_corps.jpg' % pre)[0], PL.buste(P16.R16 + '\\%s_buste.jpg' % pre)
