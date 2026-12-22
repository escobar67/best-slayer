#pragma once

#include "CoreMinimal.h"
#include "Animation/BSBossAnimator.h"
#include "Animation/BSEnemyAnimator.h"
#include "Animation/BSHeroAnimator.h"
#include "Animation/BSRosterAnimator.h"

struct FBSRosterClipTable;

/**
 * Lecture des réglages des animateurs (moteur seulement ; la logique, elle, est testée dans le cloud) :
 * `unreal/BestSlayer/Data/animation.json` (constantes de code du jeu Godot, recopiées) et les JSON du jeu dans
 * DataDir (`heroes/<id>.json > poses`, `feedback.json > crowd_variety / enemy_weight`, `bosses.json > <id>`).
 * Un clip est demandé par son nom d'asset au Resolver (durée, méta « impact ») : un clip absent du modèle reste
 * invalide, et l'animateur fait sans (comme `has_animation` dans Godot).
 */
namespace BSAnimationData
{
	/** Nom d'asset → clip (Length 0 = absent). */
	using FClipResolver = TFunction<FBSAnimClip(const FString& Asset)>;

	/** unreal/BestSlayer/Data/animation.json. */
	BESTSLAYER_API FString DefaultPath();

	BESTSLAYER_API bool LoadHero(const FString& AnimPath, const FString& DataDir, FName HeroId, const FClipResolver& Resolver,
		FBSHeroAnimConfig& Out, TArray<FString>& OutErrors);
	/** Os du buste penchés par la réaction au coup, et part de l'angle de chacun (animation.json > flinch_bones). */
	BESTSLAYER_API TArray<TPair<FName, float>> LoadHeroFlinchBones(const FString& AnimPath, FName HeroId);

	/** Sévère, Demain-9, Brèche : clips de presentation.json, réglages de heroes/<id>.json (poses > kit, levitation, ultimate). */
	BESTSLAYER_API bool LoadRoster(const FBSRosterClipTable& Table, const FString& DataDir, FName HeroId, const FClipResolver& Resolver,
		FBSRosterAnimConfig& Out, FBSRosterCastLift& OutLift, TArray<FString>& OutErrors);

	BESTSLAYER_API bool LoadEnemy(const FString& AnimPath, const FString& DataDir, FName EnemyId, const FClipResolver& Resolver,
		FBSEnemyAnimConfig& Out, TArray<FString>& OutErrors);

	/** Attacks = attaques du boss (bosses.json > <id> > attacks) : leurs clips windup_ / attack_ sont cherchés aussi. */
	BESTSLAYER_API bool LoadBoss(const FString& AnimPath, const FString& DataDir, FName BossId, const TArray<FName>& Attacks,
		const FClipResolver& Resolver, FBSBossAnimConfig& Out, TArray<FString>& OutErrors);
}
