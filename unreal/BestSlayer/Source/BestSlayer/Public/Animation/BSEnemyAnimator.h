#pragma once

#include "CoreMinimal.h"
#include "Animation/BSAnimTypes.h"
#include "Animation/BSCrowdVariety.h"
#include "Animation/BSEnemyBodyFx.h"

/**
 * Animations d'un ennemi riggé (portage de enemy_animator.gd) : clip choisi d'après la phase d'IA, la vitesse et la
 * santé ; préparation calée sur sa durée (pose maximale à la fin du télégraphe), arrêt sur image quand son coup
 * touche le héros, retour au repos ralenti (geste lourd), poids des attaques (penché, accroupi, tremblement),
 * manière de frapper de l'instance, ressort du coup reçu, allure et départ de boucle propres à chaque ennemi.
 * Logique pure, testée dans le cloud (BestSlayer.Animation.Enemy*). Phases : ordre de EBSEnemyPhase
 * (BSClipRules::EEnemyPhase).
 *
 * Données : `unreal/BestSlayer/Data/animation.json > enemies` (fondu, seuils, clips) et `assets/data/feedback.json`
 * (crowd_variety, enemy_weight).
 */

/** Clips d'un modèle d'ennemi (enemy_animator.gd > CLIPS). */
enum class EBSEnemyAnim : uint8 { Idle, Move, AttackWindup, Attack, Hit, Death, Count };

namespace BSEnemyAnim
{
	BESTSLAYER_API const char* Key(EBSEnemyAnim Anim);
}

struct BESTSLAYER_API FBSEnemyAnimConfig
{
	TArray<FBSAnimClip> Clips;
	float Blend = 0.12f;
	float DeathBlend = 0.05f;
	float MoveThresholdMS = 0.35f;
	float MoveRateMin = 0.6f;
	float MoveRateMax = 1.6f;
	/** Décalage de départ de l'idle à l'apparition (s par unité d'identifiant, modulo 997). */
	float SpawnDesyncS = 0.37f;
	FBSCrowdVarietyConfig Variety;
	FBSAttackWeightConfig Weight;
	/** Bascule et recul au coup, mise en scène de la mort, variante d'aspect (feedback.json ; type de l'ennemi). */
	FBSEnemyBodyConfig Body;

	FBSEnemyAnimConfig();
	const FBSAnimClip& Get(EBSEnemyAnim Anim) const;
	FBSAnimClip& Edit(EBSEnemyAnim Anim);
};

struct BESTSLAYER_API FBSEnemyAnimInput
{
	float Dt = 0.f;
	int32 Phase = 0;
	/** Temps passé dans la phase (s). */
	float PhaseTime = 0.f;
	/** Durées de la préparation et de la récupération en cours (s). */
	float WindupTime = 0.5f;
	float RecoverTime = 0.6f;
	float GroundSpeedMS = 0.f;
	/** Vitesse de base de l'ennemi (move à vitesse 1). */
	float MoveSpeedMS = 3.f;
	/** Il fuit : allure de la marche au plus, au lieu de MoveRateMax si elle est plus haute. */
	float MoveRateRun = 0.f;
	float Health = 0.f;
	/** Dernier coup reçu : du frappeur vers l'ennemi, repère du modèle (−Z devant) ; nul = inconnu ; coup lourd. */
	FVector LastHitPushLocal = FVector::ZeroVector;
	bool bLastHitHeavy = false;
	bool bClipFinished = false;
};

/** Pose ajoutée au modèle (repère Godot du modèle) : angles en rad, décalage en m. Jamais à l'acteur. */
struct BESTSLAYER_API FBSEnemyPose
{
	/** Tangage : + = buste vers l'arrière. */
	float Pitch = 0.f;
	float Yaw = 0.f;
	/** Roulis : + = bascule vers la gauche. */
	float Roll = 0.f;
	FVector Offset = FVector::ZeroVector;
};

class BESTSLAYER_API FBSEnemyAnimator
{
public:
	FBSEnemyAnimator(const FBSEnemyAnimConfig& InConfig, int64 InInstanceId, float InHealth);

	/** Apparition : idle, départ désynchronisé des ennemis apparus ensemble. */
	void OnSpawn();
	/** Changement de phase d'IA (signal ai_phase_changed) ; WindupTime = durée de la préparation (s). */
	void OnPhaseChanged(int32 Phase, float WindupTime);
	/** Le coup de cet ennemi a touché le héros : le geste se fige un instant (enemy_weight > hit_hold_s). */
	void OnDealtHit();
	/** Mort : clip « death » (allure propre à l'instance), sauf sans dépouille (bPlayClip faux, voir LeavesCorpse). */
	void OnDeath(bool bPlayClip = true);

	/** Une image : ordre de lecture éventuel dans Out (vrai), pose à jour (GetPose). */
	bool Tick(const FBSEnemyAnimInput& In, FBSClipCommand& Out);
	TArray<FBSClipCommand> ConsumeCommands();

	const FBSEnemyPose& GetPose() const { return Pose; }
	const FString& GetCurrent() const { return Current; }
	float GetLock() const { return Lock; }
	bool IsHeld() const { return HoldLeft > 0.f; }
	const FBSStrikeStyle& GetStrikeStyle() const { return Style; }

	/** Vrai si la mort laisse une dépouille (le Pétard qui explose n'en laisse pas). */
	static bool LeavesCorpse(const FString& EnemyId, int32 LastLivePhase);
	int32 GetLastLivePhase() const { return LastLivePhase; }

private:
	FBSEnemyAnimConfig Config;
	int64 Id = 0;

	/** Le clip en cours boucle : un ordre qui ne change que sa vitesse doit le redire au lecteur. */
	bool CurrentLoops() const;

	FBSStrikeStyle Style;
	FString Current;
	EBSEnemyAnim CurrentAnim = EBSEnemyAnim::Idle;
	bool bHasAnim = false;
	float Lock = 0.f;
	float LastHealth = -1.f;
	int32 LastLivePhase = -1;
	bool bDead = false;
	float HoldLeft = 0.f;
	float Lean = 0.f;
	float Crouch = 0.f;
	float Clock = 0.f;
	float Yaw = 0.f;
	FVector2D Fl = FVector2D(0.0, 0.0);
	FVector2D FlV = FVector2D(0.0, 0.0);
	bool bFlSoft = false;
	FVector Step = FVector::ZeroVector;
	FBSEnemyPose Pose;
	TArray<FBSClipCommand> Pending;

	/** _play de Godot : vitesse × allure de l'instance ; même clip sans redémarrage → vitesse seule. */
	FBSClipCommand Make(EBSEnemyAnim Anim, float Rate, bool bRestart);
	void Flinch(const FBSEnemyAnimInput& In);
	void ApplyWeight(const FBSEnemyAnimInput& In);
};
