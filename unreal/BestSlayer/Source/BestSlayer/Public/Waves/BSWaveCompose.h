#pragma once

#include "CoreMinimal.h"
#include "Waves/BSNemesisPlan.h"
#include "Waves/BSWaveTables.h"

class FBSGameRng;

/** Un ennemi à faire apparaître. */
struct BESTSLAYER_API FBSWaveEntry
{
	FString TypeId;
	bool bElite = false;
	/** Affixe de l'Élite (rapide, blinde, incendiaire, instable) ; vide pour un ennemi normal. */
	FString Affix;
	/** Second affixe, à 3 héros ou plus ; vide sinon. */
	FString Affix2;
	/** Ton bourreau (FBSNemesisPlan) : une Élite comme une autre, qui tient une carte du joueur. */
	bool bNemesis = false;
	/** Type de l'ennemi ordinaire dont le bourreau a pris la place : il sort avec ce groupe-là, et les tirages de la graine ne bougent pas. */
	FString InPlaceOf;

	bool IsAlone() const { return bElite && InPlaceOf.IsEmpty(); }
	const FString& GroupType() const { return InPlaceOf.IsEmpty() ? TypeId : InPlaceOf; }
};

/**
 * Composition d'une vague (wave_composer.gd ; GDD Vagues & apparitions F1 à F3, F7, F8, R3 à R5, R12 ; GDD Multijoueur PVE
 * V4, V5). Logique pure, mêmes tirages que Godot : composition et mélange dans le flux « waves » ; nombre, type, affixe et
 * rang des Élites dans « spawns ». Vérifié contre des sorties du vrai Godot 4.7.2 (BSWaveGolden.h).
 */
namespace BSWaveCompose
{
	/** F1 et F1b : budget de la vague W avant multiplicateurs. Exemple (12 ; 1,3 ; 0,05 dès 6) : vague 8 → 21,3. */
	BESTSLAYER_API double Budget(int32 W, const FBSWaveTables& T);
	/** F7 : M(N) = 1 + k × (N − 1). */
	BESTSLAYER_API double CoopScale(int32 Heroes, const FBSWaveTables& T);
	/** H(N) = 1 + h × (N − 1), sur les PV. */
	BESTSLAYER_API double CoopHealth(int32 Heroes, const FBSWaveTables& T);
	/** R12 : PV × ce nombre (difficulté et coop comprises, Élite et Faille à part). */
	BESTSLAYER_API double HealthMultiplier(int32 W, const FBSWaveTables& T, int32 Heroes = 1);
	/** F8 : dégâts × ce nombre (difficulté comprise). */
	BESTSLAYER_API double DamageMultiplier(int32 W, const FBSWaveTables& T);
	/** F3 : espérance d'Élites, sans les Élites en plus des vagues spéciales. */
	BESTSLAYER_API double EliteExpectation(int32 W, int32 Heroes, const FBSWaveTables& T);
	/** ⌊E⌋ Élites, plus une avec la probabilité E − ⌊E⌋. Ne tire rien si E est entier. */
	BESTSLAYER_API int32 EliteCount(double E, FBSGameRng& Spawns);
	/** Probabilité d'un second affixe : 0 à 1 ou 2 héros. */
	BESTSLAYER_API double SecondAffixChance(int32 Heroes, const FBSWaveTables& T);

	/** R3 : type débloqué à la vague W (absent de la table : dès la vague 1). */
	BESTSLAYER_API bool IsUnlocked(const FString& TypeId, int32 W, const FBSWaveTables& T);
	BESTSLAYER_API TArray<FString> UnlockedTypes(int32 W, const FBSWaveTables& T);

	/** Tables d'une vague de Faille : budget et espérance d'Élites renforcés (rift_rules.gd > wave_cfg). */
	BESTSLAYER_API FBSWaveTables RiftTables(const FBSWaveTables& T);

	/** File d'apparition de la vague W. Special : identifiant d'une vague spéciale, ou vide. */
	BESTSLAYER_API TArray<FBSWaveEntry> Compose(int32 W, const FString& Special, int32 Heroes, const FBSWaveTables& T,
		FBSGameRng& Waves, FBSGameRng& Spawns);

	/** R5 : insère N Élites dans la file, après au moins 60 % des ennemis normaux (bFirst : en tête). */
	BESTSLAYER_API TArray<FBSWaveEntry> InsertElites(const TArray<FBSWaveEntry>& Queue, int32 N, int32 W, bool bFirst,
		const FBSWaveTables& T, FBSGameRng& Spawns, int32 Heroes = 1);

	/**
	 * Met le bourreau dans une vague déjà composée, sans rien tirer ni ajouter : il prend la place d'une Élite (et son affixe), à
	 * défaut celle d'un ennemi de son type, à défaut du premier venu. Pick : choix de l'affixe quand la place n'en avait pas.
	 * Faux si la vague est vide.
	 */
	BESTSLAYER_API bool PlaceNemesis(TArray<FBSWaveEntry>& Queue, const FString& TypeId, int32 Pick, const FBSWaveTables& T);
}
