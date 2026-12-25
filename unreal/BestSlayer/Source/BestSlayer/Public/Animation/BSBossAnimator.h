#pragma once

#include "CoreMinimal.h"
#include "Animation/BSAnimTypes.h"
#include "Animation/BSBossGesture.h"

/**
 * Animations d'un boss (portage de boss_model.gd > _process et _play) : clip choisi d'après l'état et l'attaque
 * (BSClipRules::BossClip), préparation jouée en sa durée exacte (pose maximale à la fin), entrée étirée sur
 * intro_time, attaque en boucle coupée par la récupération, coup reçu avec délai minimal (un combo ne fait pas
 * bégayer le boss), clip imposé par le script du boss (bond du Crapaud), signaux de son par clip et pas de marche.
 * Logique pure, testée dans le cloud (BestSlayer.Animation.Boss*). États : ordre de EBSBossState.
 *
 * Données : `unreal/BestSlayer/Data/animation.json > bosses` (fondu, seuils) et `assets/data/bosses.json > <id>`
 * (model > clip_alias, loops, step_interval ; intro_time). Un nouveau boss s'ajoute par données.
 */

/** Un clip du boss sous son nom de jeu (« idle », « windup_ram »…), alias résolus. */
struct BESTSLAYER_API FBSBossClipEntry
{
	FString Key;
	FBSAnimClip Clip;
	/** Geste propre par-dessus un morceau du clip (ripostes) ; invalide : aucun. */
	FBSBossGesture Gesture;
};

struct BESTSLAYER_API FBSBossAnimConfig
{
	FString BossId;
	TArray<FBSBossClipEntry> Clips;
	float Blend = 0.15f;
	float MoveThresholdMS = 0.4f;
	float HitCooldownS = 0.6f;
	float IntroTimeS = 2.f;
	/** Pas de marche (s entre deux pas à vitesse 1) ; 0 = aucun. */
	float StepIntervalS = 0.f;
	/** Temps pour rendre les os d'un geste au clip suivant (s). */
	float GestureReleaseS = 0.16f;

	/** Clip sous ce nom de jeu (nul s'il manque). */
	const FBSAnimClip* Find(const FString& Key) const;
	/** Ajoute (ou remplace) un clip ; bLoop d'après les boucles du boss. */
	void Set(const FString& Key, const FBSAnimClip& Clip);
	/** Geste propre de ce nom de jeu, sur le clip Clip ; faux (et rien ne change) si le clip manque. */
	bool SetGesture(const FString& Key, const FBSAnimClip& Clip, const FBSBossGesture& Gesture);
	const FBSBossGesture* FindGesture(const FString& Key) const;
};

struct BESTSLAYER_API FBSBossAnimInput
{
	float Dt = 0.f;
	int32 State = 0;
	/** Attaque en cours (bosses.json > attacks), vide sinon. */
	FString Attack;
	float GroundSpeedMS = 0.f;
	float MoveSpeedMS = 3.f;
	float Health = 0.f;
	/** Durée de la préparation en cours (s). */
	float WindupS = 0.5f;
	bool bClipFinished = false;
	/** Clip imposé par le script du boss (nom de jeu) et sa durée voulue (s) ; vide = aucun. */
	FString ForcedClip;
	float ForcedClipS = 0.f;
};

/** Signal pour le son : un clip démarre (« bos_<id>_<clip> », réplique pour intro et phase) ou un pas. */
struct BESTSLAYER_API FBSBossAnimCue
{
	enum class EKind : uint8 { ClipStarted, Step };
	EKind Kind = EKind::ClipStarted;
	/** Nom de jeu du clip ; vide pour un pas. */
	FString Clip;
	/** Événement sonore (bos_<id>_<clip>, bos_<id>_step). */
	FString SoundEvent;
	/** Vrai pour intro et phase : réplique du boss (boss_<clip>). */
	bool bVoice = false;
};

class BESTSLAYER_API FBSBossAnimator
{
public:
	FBSBossAnimator(const FBSBossAnimConfig& InConfig, float InHealth);

	/** Apparition : idle. */
	void OnSpawn();
	void OnDeath();
	/** Fin d'une mise en scène qui jouait ses propres clips : la garde repart, le boss ne reste pas sur sa dernière pose. */
	void OnStagingEnded();

	bool Tick(const FBSBossAnimInput& In, FBSClipCommand& Out);
	TArray<FBSClipCommand> ConsumeCommands();
	TArray<FBSBossAnimCue> ConsumeCues();

	/** Nom de jeu du clip en cours. */
	const FString& GetCurrent() const { return Current; }
	float GetHitLock() const { return HitLock; }
	/** Os tournés par le geste en cours, par-dessus le clip. */
	const TArray<FBSBossTurn>& GetTurns() const { return Gestures.GetTurns(); }
	float GetLiftM() const { return Gestures.GetLiftM(); }
	const TArray<FString>& GetFreeFeet() const { return Gestures.GetFreeFeet(); }

private:
	FBSBossAnimConfig Config;
	TSet<FString> Has;
	FString Current;
	int32 LastState = -1;
	FString LastAttack;
	float LastHealth = -1.f;
	float HitLock = 0.f;
	float StepLeft = 0.f;
	float Rate = 1.f;
	bool bDead = false;
	FBSBossGesturePlayer Gestures;
	TArray<FBSClipCommand> Pending;
	TArray<FBSBossAnimCue> Cues;

	/** _play de boss_model.gd ; faux si le clip manque. */
	bool Play(const FString& Key, float InRate, bool bRestart, FBSClipCommand& Out, float RiseS = -1.f);
	void Steps(float Dt);
};
