#pragma once

#include "CoreMinimal.h"
#include "Animation/BSAnimTypes.h"

/**
 * Animations du héros (portage de hero_animator.gd, chemin « kit » du modèle Tripo) : choisit le clip d'après les
 * événements du combat et l'état du corps (vitesse au sol, chute), sans rien décider du jeu. Logique pure, une
 * instance par héros, testée dans le cloud (BestSlayer.Animation.Hero*).
 *
 * Données : `unreal/BestSlayer/Data/animation.json > heroes > <id>` (table pièce du kit → clip, durées tenues :
 * KIT_CLIPS, KIT_HOLD de hero_animator.gd) et `assets/data/heroes/<id>.json > poses` (kit, rest, plunge). Un nouveau
 * héros s'ajoute par données : ses clips sous les mêmes clés.
 */

/** Pièces du kit et moments de la locomotion (clés de hero_animator.gd > KIT_CLIPS). */
enum class EBSHeroAnim : uint8
{
	Idle, Run, Air, Jump, Land, RunStart, RunStop,
	Attack1, Attack2, Attack3, Spin, Charge, ChargeRelease, Rising, DashAttack, Plunge, PlungeLand,
	Skill, Ultimate, Dash, Hit, HitHeavy, Death,
	Count
};

namespace BSHeroAnim
{
	/** Clé de données (« idle », « attack_1 », « plunge_land »…). */
	BESTSLAYER_API const char* Key(EBSHeroAnim Anim);
}

/** Variante d'attente jouée après quelques secondes d'immobilité (poses > rest > variants). */
struct BESTSLAYER_API FBSRestVariant
{
	FBSAnimClip Clip;
	float Weight = 1.f;
};

/** Réglages d'un héros. Les valeurs par défaut sont celles de hero_animator.gd. */
struct BESTSLAYER_API FBSHeroAnimConfig
{
	/** Clip de chaque pièce, indexé par EBSHeroAnim ; un clip invalide = pièce absente du modèle. */
	TArray<FBSAnimClip> Clips;

	/** Fondus (s) : BLEND, et ceux propres à certains gestes. */
	float Blend = 0.1f;
	/** Fondu minimal d'un coup : le fondu d'un coup vaut min(Blend, max(armement, ceci)). */
	float SwingBlendMinS = 0.02f;
	/** Tenue du clip de percée après sa fin côté jeu (s), pour que la course reprenne sans à-coup. */
	float DashAttackEndHoldS = 0.12f;
	float JumpBlend = 0.06f;
	float AirBlend = 0.15f;
	float LandBlend = 0.05f;
	float RunBlend = 0.08f;
	float ChargeBlend = 0.15f;
	/** Coup reçu : ni fondu ni élan. L'arrêt sur image du coup fige la première pose ; elle doit déjà montrer le corps qui recule. */
	float HitBlend = 0.f;
	float HitFromS = 0.05f;

	/** KIT_HOLD : durée tenue (s) des gestes sans impact ; la fin du clip s'efface si le héros se déplace. */
	float HoldSkill = 0.45f;
	float HoldUltimate = 0.56f;
	/** Ultime : dès cet instant (s), de retour au sol, le saut et le rappel des lames ont de nouveau leur geste ; 0 : à la fin de la tenue. */
	float UltimateLandedS = 0.f;
	float HoldDash = 0.22f;
	float HoldHit = 0.3f;
	float HoldHitHeavy = 0.5f;
	float HoldDefault = 0.4f;
	/** Parts du clip tenues : démarrage de course, arrêt, réception à l'arrêt. */
	float RunStartHold = 0.9f;
	float RunStopHold = 0.8f;
	float LandHoldStill = 0.6f;
	/** Coup reçu sans direction (dégâts doux) : force de la réaction du buste. */
	float SoftFlinchStrength = 0.6f;

	/** Seuil de mouvement au sol (m/s) et vitesse de course jouée à 1 (RUN_SPEED_REF). */
	float MoveThresholdMS = 0.6f;
	float RunSpeedRefMS = 7.f;

	/** poses > kit. */
	float HeavyKnockback = 12.f;
	float LandMinFallSpeed = 4.f;
	float LandLockMovingS = 0.12f;
	bool bTailCancel = true;
	float FlinchDeg = 16.f;
	float FlinchRiseS = 0.05f;
	float FlinchDecayS = 0.3f;
	float SideShare = 0.8f;

	/** poses > plunge. */
	float DiveBlendS = 0.07f;
	float PlantBlendS = 0.05f;
	float PlantHoldS = 0.36f;

	/** poses > rest. Pas de variante : l'idle seul. */
	float RestDelayMin = -1.f;
	float RestDelayMax = -1.f;
	float RestBlendInS = 0.25f;
	float RestBlendOutS = 0.4f;
	TArray<FBSRestVariant> RestVariants;

	/** Moulinet : tour complet du modèle (s) après un délai (hero_animator.gd > _spin_model). */
	float SpinDelayS = 0.12f;
	/** Avance du tour sur la frappe quand l'armement est plus long que SpinDelayS (s). */
	float SpinLeadS = 0.07f;
	float SpinTurnS = 0.3f;

	FBSHeroAnimConfig();
	const FBSAnimClip& Get(EBSHeroAnim Anim) const;
	FBSAnimClip& Edit(EBSHeroAnim Anim);
};

/** État du corps à chaque image. Vitesses en m/s, verticale positive vers le haut. */
struct BESTSLAYER_API FBSHeroAnimInput
{
	float Dt = 0.f;
	float GroundSpeedMS = 0.f;
	float VerticalSpeedMS = 0.f;
	bool bOnFloor = true;
	/** Clip en cours arrivé au bout (non bouclé) : « is_playing » faux de Godot. */
	bool bClipFinished = false;
	/** Temps (s) du clip en cours (reprise de la course au même instant de son cycle). */
	float ClipTime = 0.f;
	/** Gel sur coup en cours : la réaction du buste ne progresse pas. */
	bool bFrozen = false;
};

/**
 * Réaction au coup par-dessus le clip (hero_flinch.gd) : le buste penche à l'opposé de l'attaquant, monte en RiseS
 * puis revient en DecayS. Calcule un axe (monde) et un angle ; le lecteur l'applique aux os du buste.
 */
struct BESTSLAYER_API FBSHeroFlinch
{
	/** Part de l'angle au temps T (0 avant, 1 au sommet, 0 après Rise + Decay). */
	static float Envelope(float T, float Rise, float Decay);

	/** Push : sens où le coup pousse le héros (monde, horizontal) ; nul = coup de face, penche en arrière. */
	void Push(const FVector& PushWorld, float Strength);
	void Tick(float Dt, bool bFrozen, float Rise, float Decay);
	/** Angle total courant (rad). */
	float Amount(float MaxDeg, float Rise, float Decay) const;
	/**
	 * Axe de rotation (monde, unitaire) et angle (rad) du buste pour un héros qui regarde Forward (monde, horizontal),
	 * Up = haut du monde ; faux s'il n'y a rien à appliquer. Un coup de côté ne garde que SideShare de l'angle.
	 */
	bool AxisAngle(const FVector& Forward, const FVector& Up, float MaxDeg, float Rise, float Decay, float SideShare,
		FVector& OutAxis, float& OutAngle) const;
	bool IsActive() const { return T < BSAnimMath::Forever; }

	float T = BSAnimMath::Forever;
	FVector Dir = FVector::ZeroVector;
	float Strength = 0.f;
};

/** Ce que le présentateur doit faire en plus du clip : tour complet du modèle (moulinet). */
struct BESTSLAYER_API FBSHeroAnimCue
{
	bool bSpinModel = false;
	float SpinDelayS = 0.f;
	float SpinTurnS = 0.f;
};

class BESTSLAYER_API FBSHeroAnimator
{
public:
	explicit FBSHeroAnimator(const FBSHeroAnimConfig& InConfig, int64 InCosmeticSeed = 0);

	// --- Événements du jeu (hero_animator.gd : signaux du héros) --------------------------------------------------

	/** Coup du combo (Step 0..2) ; WindupS / TotalS = armement et durée du coup en jeu (phases / 60). */
	void OnSwing(int32 Step, bool bMoulinet, float WindupS, float TotalS);
	/** Attaque en dash (percée) : clip dédié calé sur l'impact, tenu HoldS. */
	void OnDashAttack(float WindupS, float HoldS);
	/** Fin de la percée côté jeu : le geste ne tient plus que DashAttackEndHoldS au plus. */
	void OnDashAttackEnd();
	void OnDash();
	void OnJump();
	void OnPlungeStart();
	void OnPlungeLand();
	void OnChargeStart();
	void OnChargeCancel();
	void OnChargeRelease(float WindupS, float TotalS);
	void OnRising(float WindupS, float TotalS);
	void OnSkill();
	/** Rappel de la lame : le lancer joué à l'envers, le bras tire vers lui. Jamais par-dessus un geste tenu. */
	void OnRecall();
	/** Lame rattrapée : le buste encaisse son poids. */
	void OnCatch(const FVector& PushWorld);
	void OnUltimate();
	/** Coup ou percée coupé avant sa fin : le geste ne tient plus. */
	void OnAttackCancelled();
	/** La vie a baissé (sans être nulle) : un coup de face suit, sauf si OnHurt donne sa direction. */
	void OnHealthDrop();
	/** Coup reçu : PushWorld = de l'attaquant vers le héros ; Knockback (m/s) ≥ HeavyKnockback = garde brisée. */
	void OnHurt(const FVector& PushWorld, float Knockback);
	void OnDeath();
	void OnRespawn();
	/** Séquence mise en scène (arrivée, victoire) : l'animateur ne choisit plus rien jusqu'à Resume. */
	void Suspend();
	void Resume();

	/** Une image : renvoie vrai si Out est à jouer. */
	bool Tick(const FBSHeroAnimInput& In, FBSClipCommand& Out);

	/** Ordres et signaux produits depuis le dernier appel, par les événements ou par Tick : à vider avant ET après Tick. */
	TArray<FBSClipCommand> ConsumeCommands();
	TArray<FBSHeroAnimCue> ConsumeCues();

	const FString& GetCurrent() const { return Current; }
	float GetLock() const { return Lock; }
	float GetTail() const { return Tail; }
	bool IsRunning() const { return bRunning; }
	const FBSHeroFlinch& GetFlinch() const { return Flinch; }
	const FBSHeroAnimConfig& GetConfig() const { return Config; }

private:
	FBSHeroAnimConfig Config;
	int64 Seed = 0;
	int64 Draws = 0;

	FString Current;
	FString Variant;
	FString LastVariant;
	float Lock = 0.f;
	float Tail = 0.f;
	float Still = 0.f;
	float Wait = BSAnimMath::Forever;
	float MinVy = 0.f;
	bool bRunning = false;
	bool bHitPending = false;
	bool bDead = false;
	bool bSuspended = false;
	bool bWasOnFloor = true;
	/** Vitesse au sol de la dernière image (réception : en course ou à l'arrêt). */
	float LastGroundSpeed = 0.f;
	FBSHeroFlinch Flinch;

	TArray<FBSClipCommand> Pending;
	TArray<FBSHeroAnimCue> Cues;

	float NextUnit();
	void Emit(const FBSAnimClip& Clip, float Rate, float Start, float Blend, bool bRestart);
	bool KitPlay(EBSHeroAnim Anim, float Hold, float From, float Blend);
	/** Ultime en cours, déjà retombé au sol : un autre geste peut le couper. */
	bool IsUltimateLanded() const;
	void KitAction(EBSHeroAnim Anim, float Hold);
	void KitSynced(EBSHeroAnim Anim, float WindupS, float TotalS);
	void OnLanded(float GroundSpeed);
	/** _play de Godot : même clip déjà joué → vitesse seule ; sinon départ avec fondu. */
	bool PlayLoop(const FBSAnimClip& Clip, float Rate, float Blend, bool bPlaying, FBSClipCommand& Out);
	bool Rest(const FBSHeroAnimInput& In, FBSClipCommand& Out);
	void ArmVariant();
	bool StartVariant(FBSClipCommand& Out);
};
