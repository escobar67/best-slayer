#pragma once

#include "CoreMinimal.h"
#include "Animation/BSAnimTypes.h"
#include "Animation/BSHeroAnimator.h"

/**
 * Animations de Sévère, Demain-9 et Brèche (portage de roster_animator.gd, chemin « kit » des modèles Tripo) : une pièce
 * du kit = un clip joué à vitesse 1, calé pour que son impact tombe au bon tick ; une priorité empêche un petit geste de
 * couper un grand. Logique pure, une instance par héros (BestSlayer.Animation.Roster*).
 *
 * Données : `presentation.json > models > <id> > hero_clips` et `assets/data/heroes/<id>.json > poses > kit`. Un héros
 * qui n'a pas une pièce laisse sa clé vide : la demande est alors ignorée.
 */
enum class EBSRosterAnim : uint8
{
	Idle, Run, Air, Jump, Land, RunStart, RunStop, GuardIdle, GuardRun,
	Attack1, Attack2, Attack3, PauseFinisher, Charge, ChargeRelease, JumpCancel, DashAttack, Plunge, PlungeLand,
	Dive, DiveBounce, DiveLand, Skill, SkillAlt, UltWindup, Ultimate, UltStep, Dash, Hit, HitHeavy, Death,
	Count
};

namespace BSRosterAnim
{
	/** Clé de données (« idle », « skill_alt »…). attack_1 à attack_3 se lisent dans le tableau « combo ». */
	BESTSLAYER_API const char* Key(EBSRosterAnim Anim);
}

/** Réglages d'un héros du roster. Valeurs par défaut : celles de roster_animator.gd. */
struct BESTSLAYER_API FBSRosterAnimConfig
{
	/** Clip et durée tenue (s) de chaque pièce, indexés par EBSRosterAnim ; clip invalide = pièce absente. */
	TArray<FBSAnimClip> Clips;
	TArray<float> Holds;

	float Blend = 0.09f;
	/** Avance (s) laissée à un effet immédiat avant l'impact du clip (poses > kit > lead_s). */
	float LeadS = 0.05f;
	/** Même avance pour le relâché de la charge ; négatif = LeadS. Longue, le bras levé s'abat avant de s'ouvrir. */
	float ReleaseLeadS = -1.f;
	/** Fondu de la pose de charge vers le relâché (s) ; négatif = Blend. */
	float ReleaseBlendS = -1.f;
	/** Sort aérien de Sévère : délai (s) entre le signal et l'impact du jeu ; négatif = plongeon joué du début. */
	float PlungeLeadS = -1.f;
	float MoveThresholdMS = 0.6f;
	/** Vitesse au sol (m/s) où la course se joue à 1 (PROFILES > stride), et bornes de sa cadence. */
	float RunSpeedRefMS = 6.5f;
	float RunRateMin = 0.55f;
	float RunRateMax = 1.65f;
	/** Vitesse verticale (m/s) à partir de laquelle un héros sans sol sous lui est en l'air. */
	float AirSpeedMS = 0.5f;

	float HeavyKnockback = 12.f;
	/** Coup reçu : pose de départ (s) et fondu. L'arrêt sur image fige cette pose : elle est déjà au plus fort du recul. */
	float HitFromS = 0.05f;
	float HitHeavyFromS = 0.08f;
	float HitBlend = 0.f;
	float LandMinFallSpeed = 4.f;
	float LandLockMovingS = 0.12f;
	bool bTailCancel = true;
	float FlinchDeg = 16.f;
	float FlinchRiseS = 0.05f;
	float FlinchDecayS = 0.3f;
	float SideShare = 0.8f;

	FBSRosterAnimConfig();
	const FBSAnimClip& Get(EBSRosterAnim Anim) const;
	FBSAnimClip& Edit(EBSRosterAnim Anim);
	float Hold(EBSRosterAnim Anim) const;
	void SetHold(EBSRosterAnim Anim, float Seconds);
};

/** Montée du corps de Demain-9 pendant son ultime (roster_animator.gd > _update_demain_hover). */
struct BESTSLAYER_API FBSRosterCastLift
{
	/** Hauteur tenue (m) et durée du retour au sol (s) : ultimate > hover_height, landing_time. */
	float HeightM = 0.f;
	float LandingS = 0.22f;

	/** WindupS = durée de la préparation. Rend la hauteur du corps (m). */
	float Tick(float Dt, bool bWindup, float WindupS, bool bTravelling, bool bDead);

private:
	float Elapsed = 0.f;
	float Current = 0.f;
};

class BESTSLAYER_API FBSRosterAnimator
{
public:
	explicit FBSRosterAnimator(const FBSRosterAnimConfig& InConfig) : Config(InConfig) {}

	/** Coup du combo (0..2) ; WindupS / TotalS = armement et durée du coup en jeu. bPause : Talon à retardement. */
	void OnSwing(int32 Step, bool bPause, float WindupS, float TotalS);
	/** Toute autre pièce du kit ; HoldS < 0 = durée des données (préparation d'ultime : sa durée réelle). */
	void OnMove(EBSRosterAnim Move, float HoldS = -1.f);
	/** Geste coupé côté jeu (charge lâchée trop tôt, coup annulé) : la locomotion reprend. bUltimate : coupe aussi l'ultime. */
	void OnReleased(bool bUltimate = false);
	/** Coup reçu : PushWorld = de l'attaquant vers le héros ; Knockback en m/s. */
	void OnHurt(const FVector& PushWorld, float Knockback);
	void OnDeath();
	void OnRespawn();

	/** Une image ; bGuard = garde levée (Brèche). Vrai si Out est à jouer. */
	bool Tick(const FBSHeroAnimInput& In, bool bGuard, FBSClipCommand& Out);
	/** Ordres produits par les événements ou par Tick : à vider avant et après Tick. */
	TArray<FBSClipCommand> ConsumeCommands();

	const FString& GetCurrent() const { return Current; }
	float GetLock() const { return Lock; }
	int32 GetPriority() const { return Priority; }
	/** Vrai si cette pièce est à l'écran et encore tenue. */
	bool IsHolding(EBSRosterAnim Move) const { return Lock > 0.f && Config.Get(Move).IsValid() && Current == Config.Get(Move).Clip; }
	const FBSHeroFlinch& GetFlinch() const { return Flinch; }
	const FBSRosterAnimConfig& GetConfig() const { return Config; }

private:
	FBSRosterAnimConfig Config;
	FString Current;
	int32 Priority = 0;
	float Lock = 0.f;
	/** Fin du clip au-delà de la durée tenue : effacée dès que le héros se déplace. */
	float Tail = 0.f;
	float MinVy = 0.f;
	bool bRunning = false;
	bool bDead = false;
	bool bWasOnFloor = true;
	FBSHeroFlinch Flinch;
	TArray<FBSClipCommand> Pending;

	/** Lance la pièce depuis From (s) ; faux si elle manque ou si un geste plus important est en cours. */
	bool Play(EBSRosterAnim Move, float HoldS, int32 InPriority, float From, float InBlend);
	/** Lance la pièce pour que son impact tombe LeadS après le signal. */
	bool Strike(EBSRosterAnim Move, float HoldS, int32 InPriority, float LeadS);
	void Land(float GroundSpeed);
	bool Loop(EBSRosterAnim Move, float Rate, float InBlend, bool bPlaying, FBSClipCommand& Out);
};
