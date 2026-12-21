#pragma once

#include "CoreMinimal.h"
#include "Audio/BSAudioTypes.h"

/**
 * Choix des sons (logique pure, testée dans le cloud) : portage des fonctions statiques de `src/core/audio_service.gd`.
 * Tout passe par les tables d'`audio.json`, si bien qu'un nouvel ennemi, boss ou héros s'ajoute par données
 * (enemy_telegraphs, boss_vocals, heroes/<id>.json > sfx…), sans code.
 *
 * Exemple : FBSAudioRules::TelegraphEvent(Cfg, TEXT("tank"))  // → "telegraph_tank"
 */

/** Nature de la cible d'un coup, pour les couches d'impact. */
enum class EBSImpactTarget : uint8
{
	Enemy,
	Boss,
	Hero
};

/** Clé de son d'une attaque du héros (`heroes/<id>.json > sfx`). */
enum class EBSHeroSwingKind : uint8
{
	Swing,
	Spin,
	Finisher,
	Thrust
};

/** Règle d'un terme de déclencheur (`audio_cues.json`). */
enum class EBSCueRule : uint8
{
	Event,
	HeroSfx,
	Telegraph,
	TelegraphOnly,
	Vocal,
	Death,
	Shot,
	ReadDodge
};

/** Un terme d'un déclencheur : un événement, ou une règle (@sfx:<Arg>|<Fallback>, @telegraph…). */
struct BESTSLAYER_API FBSCueTerm
{
	EBSCueRule Rule = EBSCueRule::Event;
	FString Arg;
	FString Fallback;
};

/** Table des déclencheurs, lue une fois (FBSAudioDataLoader::ParseCues) : rien n'est analysé au moment de jouer. */
struct BESTSLAYER_API FBSCueTable
{
	TArray<FString> Cues;
	TArray<TArray<FBSCueTerm>> Terms;

	/** Termes du déclencheur ; nullptr s'il n'est pas dans la table. */
	const TArray<FBSCueTerm>* Find(const FString& Cue) const;
};

/** Contexte d'un déclencheur (`unreal/BestSlayer/Data/audio_cues.json`) : qui le joue. */
struct BESTSLAYER_API FBSCueContext
{
	/** Type d'ennemi, id du boss ou du héros ("" : aucun). */
	FString Who;
	bool bBoss = false;
	/** Sons d'attaque du héros (`heroes/<id>.json > sfx`) ; nullptr : aucun. */
	const FBSStringTable* HeroSfx = nullptr;
	/** `hero_controller.json > read_dodge > sound`. */
	FString ReadDodgeSound = TEXT("esquive_lue");
};

struct BESTSLAYER_API FBSAudioRules
{
	/**
	 * Événements d'audio.json joués par le déclencheur Cue (table `audio_cues.json > cues`, règles @… décrites dans
	 * son `_doc`). Un déclencheur absent de la table qui porte le nom d'un événement joue cet événement. Out ne garde
	 * que des événements déclarés (un son pas encore produit est simplement absent).
	 *   ResolveCue(Cfg, Cues, TEXT("enemy.windup"), {Who = "tank"}, Out)   // → [telegraph_tank, enemy_tank_voc]
	 */
	static void ResolveCue(const FBSAudioConfig& Cfg, const FBSCueTable& Cues, const FString& Cue,
		const FBSCueContext& Ctx, TArray<FString>& Out);

	/** Mort d'un ennemi : la sienne (`enemy_deaths`), sinon `combat_events.killed`. */
	static FString DeathEvent(const FBSAudioConfig& Cfg, const FString& EnemyId);
	/** Vocalisation jouée avec la préparation (`enemy_vocals`) ; "" sans. */
	static FString VocalEvent(const FBSAudioConfig& Cfg, const FString& EnemyId);
	/** Préparation d'un type d'ennemi (`enemy_telegraphs`), sinon « telegraph ». */
	static FString TelegraphEvent(const FBSAudioConfig& Cfg, const FString& EnemyId);
	/** Préparation propre à un boss (`boss_telegraphs`), sinon « telegraph ». */
	static FString BossTelegraphEvent(const FBSAudioConfig& Cfg, const FString& BossId);
	/** Voix d'un boss (`boss_vocals`) ; "" sans. */
	static FString BossVocalEvent(const FBSAudioConfig& Cfg, const FString& BossId);
	/** Tir d'un ennemi à distance (`enemy_shots`) ; "" sans. */
	static FString ShotEvent(const FBSAudioConfig& Cfg, const FString& EnemyId);
	/** Couche élémentaire d'un type de dégâts (`damage_types` : feu, foudre, faille) ; "" sans. */
	static FString DamageTypeEvent(const FBSAudioConfig& Cfg, const FString& DamageType);

	/**
	 * Couches de l'impact sur une cible touchée (`enemy_impacts`, `boss_impacts`) : vide pour un héros touché, un coup
	 * sans dégâts, un coup doux (dégâts sur la durée) ou un coup qui ne vient pas d'un héros.
	 */
	static void ImpactLayers(const FBSAudioConfig& Cfg, EBSImpactTarget Target, const FString& TargetId, bool bSoft,
		bool bFromHero, int32 FinalDamage, TArray<FString>& Out);

	/** Réplique parlée (`voice_events`) : « <clé>_<id> » d'abord, puis la clé ; "" si rien n'est produit. */
	static FString VoiceEvent(const FBSAudioConfig& Cfg, const FString& Key, const FString& Who);
	/** R10 : au plus une réplique toutes les GapMs, jamais moins de GuardMs après un P1 (< 0 : jamais eu lieu). */
	static bool VoiceAllowed(int64 NowMs, int64 LastVoiceMs, int64 LastP1Ms, int64 GapMs, int64 GuardMs);

	/** Plancher d'atténuation de l'événement (`floor_db`) appliqué à DistanceDb. */
	static float DistanceFloorDb(float DistanceDb, const FBSSoundEventDef& Ev);
	/** Variation de hauteur de l'événement (`pitch_var`, sinon `pitch_variation`). */
	static float PitchVarOf(const FBSAudioConfig& Cfg, const FBSSoundEventDef& Ev);
	/** Compensation du bus (`buses`, dB). */
	static float BusTrimDb(const FBSAudioConfig& Cfg, const FString& Bus);
	/** Le son déclenche-t-il le ducking ? */
	static bool Ducks(EBSDuckRule Rule, bool bBossPresent);

	/** Son d'attaque d'un héros (`player.gd > _attack_sfx`) : Sfx[Key], sinon Fallback. */
	static FString HeroSfx(const FBSStringTable& Sfx, const FString& Key, const FString& Fallback = FString());
	/** Clé du souffle de la lame (`hero_hit_present.gd > show_sword_arc`) : thrust (percée), spin (moulinet), finisher, swing. */
	static EBSHeroSwingKind SwingKind(bool bThrust, bool bMoulinet, bool bFinisher, bool bDashAttack);
	static const TCHAR* SwingKey(EBSHeroSwingKind Kind);

	/**
	 * Volume final d'un son (dB) : volume de l'événement + compensation du bus + variation + atténuation (planchée)
	 * + ducking (P4 seulement). Hauteur finale : variation × transposition fixe.
	 */
	static float FinalVolumeDb(const FBSAudioConfig& Cfg, const FBSSoundEventDef& Ev, float VariationDb, float DistanceDb,
		float DuckDbNow);
	static float FinalPitch(const FBSSoundEventDef& Ev, float VariationPitch);
};
