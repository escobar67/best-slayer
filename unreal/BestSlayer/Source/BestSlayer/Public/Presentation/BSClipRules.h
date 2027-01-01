#pragma once

#include "CoreMinimal.h"

/**
 * Choix du clip joué par un modèle d'après l'état public de son acteur (logique pure, testée dans le cloud).
 * Reprise de enemy_animator.gd > clip_for et boss_model.gd > clip_for : la présentation lit l'état, ne décide rien.
 * Les états sont passés en entier, dans l'ordre de EBSEnemyPhase et EBSBossState (static_assert dans
 * BSModelPresenter.cpp).
 */
namespace BSClipRules
{
	/** Ordre de EBSEnemyPhase. */
	enum EEnemyPhase : int32 { EnemySpawn, EnemyMove, EnemyWindup, EnemyActive, EnemyRecover, EnemyStunned, EnemyDead };
	/** Ordre de EBSBossState. */
	enum EBossState : int32 { BossIntro, BossChoose, BossWindup, BossActive, BossRecover, BossTransition, BossStunned, BossReposition, BossDead };

	/**
	 * Clip d'un ennemi (enemy_animator.gd > clip_for). Playing : clip en cours s'il joue encore, vide sinon.
	 * L'attaque va au bout pendant la récupération ; le coup reçu va au bout pendant l'étourdissement.
	 */
	BESTSLAYER_API FString EnemyClip(int32 Phase, float SpeedMS, float MoveThresholdMS, const FString& Playing);

	/** Un coup reçu joue « hit » seulement hors préparation et coup (le télégraphe reste lisible). */
	BESTSLAYER_API bool EnemyHitAllowed(int32 Phase);

	/**
	 * Clip d'un boss (boss_model.gd > clip_for). Has : clips du modèle (alias compris) ; vide si aucun clip ne
	 * convient (pas même « idle ») : l'appelant ne change alors rien. Comme Godot, un boss lent au choix ou au
	 * repositionnement (et un état inconnu) demande « idle » tel quel : l'appelant ne joue rien s'il manque.
	 */
	BESTSLAYER_API FString BossClip(int32 State, const FString& Attack, float SpeedMS, float MoveThresholdMS,
		const TSet<FString>& Has, const FString& Playing, bool bAttackDone);

	/** Un coup reçu joue « hit » sur le boss seulement quand il ne prépare ni ne frappe, hors entrée et mort. */
	BESTSLAYER_API bool BossHitAllowed(int32 State);

	/** Vitesse de lecture du cycle de course (hero_animator.gd : RUN_SPEED_REF à vitesse 1, bornée 0,6 – 1,6). */
	BESTSLAYER_API float RunRate(float SpeedMS, float RunSpeedRefMS);

	/**
	 * Avance un clip de Step secondes. Un clip simple s'arrête à sa dernière image et Over compte le temps passé depuis : un geste
	 * écrit continue dessus. Un pas nul (arrêt sur coup) ne change rien : ni le clip ni son geste ne reculent.
	 */
	BESTSLAYER_API void Advance(float& Time, float& Over, float Step, float Length, bool bLoop);

	/** Poids du clip entrant pendant un fondu de BlendS secondes, Elapsed après son départ (0 → 1). */
	BESTSLAYER_API float BlendAlpha(float Elapsed, float BlendS);

	/** Axe d'une rotation vue dans un miroir posé en travers du corps (Side : gauche-droite, unitaire). */
	BESTSLAYER_API FVector MirrorAxis(const FVector& Axis, const FVector& Side);
	/** Os du bras d'en face (mixamorig_LeftHand → mixamorig_RightHand) ; vide si ce n'est pas un os de bras. */
	BESTSLAYER_API FString OtherArmBone(const FString& Bone);

	/** Clips gardés sous le clip en cours ; au-delà, le plus ancien (presque recouvert) est lâché. */
	inline constexpr int32 MaxFadeLayers = 6;

	/** Un clip de la pile : son fondu vers les clips qui sont dessous. */
	struct FFadeLayer
	{
		float Elapsed = 0.f;
		float BlendS = 0.f;
		float Alpha = 1.f;
	};

	/** Pose un clip sur la pile, avec un fondu de BlendS s. Rend le nombre de clips du dessous à lâcher (0 ou 1). */
	BESTSLAYER_API int32 PushFade(TArray<FFadeLayer>& Layers, float BlendS);
	/** Avance tous les fondus, même interrompus. Rend le nombre de clips du dessous à lâcher : recouverts, ils ne se voient plus. */
	BESTSLAYER_API int32 AdvanceFades(TArray<FFadeLayer>& Layers, float Dt);
}
