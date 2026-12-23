#pragma once

#include "CoreMinimal.h"

class AActor;
class UWorld;

/**
 * L'arène en place, quelle qu'elle soit : ce que les modes de jeu, les vagues et le son ont besoin d'en savoir, sans
 * connaître sa classe. Une nouvelle arène s'ajoute dans BSArenaStage::Describe et Spawn, nulle part ailleurs.
 */
struct BESTSLAYER_API FBSArenaStage
{
	TWeakObjectPtr<AActor> Actor;
	/** Clé de `arena_maps.json > maps` ; vide : pas d'arène. */
	FString MapId;
	/** Centre de l'arène, au sol : portes, bornes et points d'apparition sont relatifs à lui. */
	FVector Center = FVector::ZeroVector;
	FTransform HeroStart = FTransform::Identity;
	FTransform BossDoor = FTransform::Identity;

	/** Contre-lumière des personnages propre à l'arène (lux) ; négatif : valeur commune de presentation.json > character_fill. */
	float CharacterFillLux = -1.f;

	bool IsValid() const { return Actor.IsValid(); }
	/** Lux à poser : la valeur de l'arène si elle en donne une, sinon la valeur commune. */
	float ResolveCharacterFillLux(float CommonLux) const { return CharacterFillLux >= 0.f ? CharacterFillLux : CommonLux; }
};

namespace BSArenaStage
{
	/** Arènes que le jeu sait construire (« fonderie », « radome »). */
	BESTSLAYER_API const TArray<FString>& Known();
	/** Carte Unreal d'une arène (/Game/BestSlayer/Maps/L_Radome) ; vide si l'arène n'est pas connue. */
	BESTSLAYER_API FString LevelOf(const FString& MapId);
	/** Décrit Actor si c'est une arène ; faux sinon. */
	BESTSLAYER_API bool Describe(AActor* Actor, FBSArenaStage& Out);
	/**
	 * L'arène du niveau. WantedMap vide : celle qui est posée, sinon La Fonderie. WantedMap donnée et différente de celle
	 * du niveau : l'arène posée et sa porte de boss sont retirées, l'arène voulue est construite à l'origine.
	 */
	BESTSLAYER_API FBSArenaStage FindOrSpawn(UWorld& World, const FString& WantedMap = FString());
	/** Entrée du boss : l'acteur marqué « PorteBoss » du niveau, sinon un repère posé à la porte de l'arène. */
	BESTSLAYER_API AActor* FindOrSpawnBossDoor(UWorld& World, const FBSArenaStage& Stage);
	/** Contre-lumière des personnages, opposée à l'astre de l'arène (presentation.json > character_fill, lux de l'arène s'il y en a un). */
	BESTSLAYER_API void SpawnCharacterFill(UWorld& World, const FBSArenaStage& Stage);
}
