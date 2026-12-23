#pragma once

#include "CoreMinimal.h"
#include "Arena/Radome/BSRadomeLayout.h"

/**
 * Poussière d'ambiance du Radôme (`arena_radome.json > look_<heure> > atmosphere`, comme `arena_atmosphere.gd`).
 *
 * Chaque grain est un carré dont les quatre sommets partagent le même point de naissance : la matière
 * (`build_radome.py > build_motes`) l'ouvre face à la caméra et le fait dériver d'après l'horloge. Aucun calcul par image côté
 * processeur, aucun hasard en jeu : le nuage de départ est toujours le même. Décor seulement, sans collision.
 *
 * Exemple : `FBSRadomeMoteMesh M; FBSRadomeDust::Build(Layout.Look.Atmosphere[0], 4.f, M);`
 */
struct BESTSLAYER_API FBSRadomeMoteMesh
{
	/** Quatre sommets confondus par grain (repère d'Unreal, cm). */
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	/** Coin du carré (0 ou 1). */
	TArray<FVector2D> Corner;
	/** Phase de vie (0 à 1), échelle (0,5 à 1,3). */
	TArray<FVector2D> PhaseScale;
	/** Vitesse x, y (repère de Godot, m/s). */
	TArray<FVector2D> VelocityXY;
	/** Vitesse z (m/s), amplitude signée du tourbillon (m). */
	TArray<FVector2D> VelocityZSwirl;

	int32 Num() const { return Vertices.Num() / 4; }
};

struct BESTSLAYER_API FBSRadomeDust
{
	/** Nombre de grains au plus par système : au-delà, le voile coûte sans rien ajouter. */
	static constexpr int32 MaxMotes = 4000;

	/** Sème les grains d'un système. AmountScale : densité propre à Unreal (`arena_render_radome.json > dust_amount_scale`). */
	static void Build(const FBSRadomeMotes& System, float AmountScale, FBSRadomeMoteMesh& Out);

	/** Position du grain (repère de Godot, m) à TimeS secondes : même calcul que la matière. */
	static FVector PositionAt(const FBSRadomeMotes& System, const FBSRadomeMoteMesh& Mesh, int32 Mote, double TimeS);

	/** Opacité (0 à 1) du grain à TimeS secondes : nulle à la naissance et à la mort, donc aucun saut visible. */
	static double FadeAt(const FBSRadomeMotes& System, const FBSRadomeMoteMesh& Mesh, int32 Mote, double TimeS);
};
