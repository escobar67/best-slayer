"""Registre des recettes : @son("evenement", prises, écart de niveau en dB). Une recette reçoit un Geste et rend une onde."""
RECETTES = {}


def son(nom, prises=4, niveau=0.0, stereo=False):
    def garde(f):
        assert nom not in RECETTES, nom
        RECETTES[nom] = (f, prises, niveau, stereo)
        return f
    return garde
