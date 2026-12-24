#pragma once

#include "CoreMinimal.h"
#include "Arena/BSArenaLayout.h"

/**
 * Pose du décor de la Fonderie à partir des modules modélisés dans Blender (unreal/tools/arena/fonderie/build_kit.py) :
 * arcades, machines, haut-fourneau, sol, forteresse, ciel. Logique pure et déterministe : mêmes données, même décor.
 * ABSArenaActor pose les StaticMesh ; l'aperçu du cloud (preview.py) pose les mêmes modules aux mêmes endroits.
 *
 * Un module est modélisé dans le repère d'un côté de la cour (x le long du mur, y vers le haut, z vers l'extérieur, m) ;
 * importé, son X d'Unreal suit x, son Y suit z.
 */
struct FBSFonderiePlacement
{
	const TCHAR* Module = TEXT("");
	/** Origine du module (cm). */
	FVector Location = FVector(0, 0, 0);
	float YawDeg = 0.f;
	/** Échelle dans le repère du maillage importé (X = x, Y = z, Z = y du module). */
	FVector Scale = FVector(1, 1, 1);
};

/** Rôle d'une lumière locale : l'acteur lui donne sa couleur et son énergie d'après les JSON. */
enum class EBSFonderieLight : uint8 { Brazier, Alcove, Door, DoorSill, BayFill, Focal, CourtFill };

struct FBSFonderieLight
{
	EBSFonderieLight Kind = EBSFonderieLight::Alcove;
	/** cm. */
	FVector Location = FVector(0, 0, 0);
	/** Côté de la cour (0 sud, 1 est, 2 nord, 3 ouest). */
	int32 Side = 0;
};

struct BESTSLAYER_API FBSFonderieKit
{
	TArray<FBSFonderiePlacement> Placements;
	TArray<FBSFonderieLight> Lights;

	/** Construit les poses et les lumières. bBackdrop : forteresse au loin. */
	static void Build(const FBSArenaLayout& Layout, bool bBackdrop, FBSFonderieKit& Out);

	/** Lumières de l'ancien décor, tant que le kit n'est pas importé : mêmes places qu'avant lui (`fonderie_decor.gd`). */
	static void FallbackLights(const FBSArenaLayout& Layout, TArray<FBSFonderieLight>& Out);

	/** Tous les modules que Build peut poser (nœuds de kit_fonderie.glb, StaticMesh SM_Fonderie_<module>). */
	static const TArray<const TCHAR*>& Modules();
	/** Dallage de la cour : « sol » (48 m) ou « sol_debordement » (80 m, PvP), chacun avec ses matières. */
	static const TCHAR* FloorOf(const FBSArenaLayout& Layout);
	/** Travée effondrée du mur ouest (deux de suite : la brèche) : ni machine, ni lampe, ni voûte. */
	static bool IsBreach(const FBSArenaLayout& Layout, int32 Side, int32 Bay);
	/** Ferrures attachées à un battant de la porte du boss (« PorteBattantG » ou « PorteBattantD »), vide pour le reste. */
	static FString DoorLeafOf(const FString& Module);
	/** Machine d'une travée : jamais deux pareilles côte à côte, ni face à face. */
	static const TCHAR* MachineOf(int32 Side, int32 Bay);
	/** Faux pour le ciel, les flammes, la vapeur, les particules et la forteresse (hors de portée des ombres). */
	static bool CastsShadow(const FString& Module);
	/** Vrai pour les modules animés ou translucides : ni Nanite, ni surface de Lumen. */
	static bool IsEffect(const FString& Module);
	/** Vrai pour ce qui luit de sa propre brume (ciel peint, forteresse au loin) : s'éteint avec la nuit. */
	static bool DimsAtNight(const FString& Module);
	/** Étiquette des composants à éteindre la nuit : leurs matières ont un paramètre « Nuit » (1 = jour). */
	static const TCHAR* NightTag() { return TEXT("LueurDeNuit"); }
};
