#pragma once

#include "Bosses/Astrarique/BSAstrariqueLogic.h"
#include "CoreMinimal.h"

/** Choc d'une attaque (feedback.json > boss_impacts > attacks > astrarique.<attaque>). */
struct BESTSLAYER_API FBSAstrariqueImpact
{
	float Trauma = 0.f;
	float RadiusM = 30.f;
	/** Événement d'audio.json. */
	FString Sound;
};

/**
 * Données de l'Astrarique que le lecteur commun (FBSGameDataLoader) n'aplatit pas : la liste d'anneaux des Orbites
 * (objets dans une liste), la couleur de la coque (texte) et ses chocs (feedback.json). Tout le reste passe par FBSBossData.
 */
struct BESTSLAYER_API FBSAstrariqueData
{
	TArray<FBSAstrariqueRing> Rings;
	/** Anneau ajouté en phase 2 (ring_phase2) ; Count 0 s'il manque. */
	FBSAstrariqueRing Phase2Ring;
	FLinearColor ShellColor = FLinearColor(0.2122f, 0.4508f, 0.4233f);
	TMap<FName, FBSAstrariqueImpact> Impacts;
	/** Part de secousse gardée au loin. */
	float ImpactMinShare = 0.15f;
	/** Son de la mort en éclats (model > shatter > sound). */
	FString ShatterSound;
	/** Second son du même instant : la Faille qui se referme (« sound_2 »). */
	FString ShatterSound2;

	/** Anneaux de la phase Phase (1 ou 2). */
	TArray<FBSAstrariqueRing> RingsOf(int32 Phase) const;
	/** Lit bosses.json et feedback.json dans DataDir ; faux (et OutErrors) si les anneaux manquent. */
	bool Load(const FString& DataDir, TArray<FString>& OutErrors);
};
