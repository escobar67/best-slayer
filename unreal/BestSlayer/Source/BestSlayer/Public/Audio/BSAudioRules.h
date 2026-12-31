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
	ReadDodge,
	/** @voice:<Arg> : `voix_<Who>_<Arg>`, si les voix de héros sont allumées. */
	Voice,
	/** @who:<Arg> : `<Arg>_<Who>`. */
	Who,
	/** @strike : frappe du type d'ennemi (`enemy_strikes`). */
	Strike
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
	/** Boss dont le code joue lui-même ses sons d'animation et de choc (sinon doublon) : `boss_own_sounds`. */
	TArray<FString> BossOwnSounds;
	/** Clips d'animation de boss joués ailleurs (l'arrivée mise en scène joue l'intro) : `boss_clips_played_elsewhere`. */
	TArray<FString> BossClipsElsewhere;
	/** Clips sonorisés ici même pour un boss de `BossOwnSounds` (son code ne les joue pas) : `boss_clips_always_here`. */
	TArray<FString> BossClipsAlwaysHere;
	/** Ressentis d'onde de choc qui font leur fracas au départ de l'onde (`shockwave_feels_with_sound`). */
	TArray<FString> ShockwaveFeelsWithSound;
	/** Boucles de présence déjà jouées par une mise en scène (scies du Recycleur) : `presence_loops_played_elsewhere`. */
	TArray<FString> PresenceLoopsElsewhere;

	/** Termes du déclencheur ; nullptr s'il n'est pas dans la table. */
	const TArray<FBSCueTerm>* Find(const FString& Cue) const;
};

/** Contexte d'un déclencheur (`unreal/BestSlayer/Data/audio_cues.json`) : qui le joue. */
struct BESTSLAYER_API FBSCueContext
{
	/** Type d'ennemi, id du boss ou du héros ("" : aucun). */
	FString Who;
	bool bBoss = false;
	/** Attaque que prépare le boss (« hook », « pilon »…) ; "" : inconnue. */
	FString Attack;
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
	/**
	 * Préparation propre à un boss (`boss_telegraphs`), sinon « telegraph ». Quand le geste Attack a son propre son
	 * (`bos_<boss>_windup_<attaque>`), l'annonce commune se réduit à `telegraph_court_<boss>` et lui laisse la place ; une
	 * attaque nouvelle, encore sans son, garde l'annonce entière.
	 */
	static FString BossTelegraphEvent(const FBSAudioConfig& Cfg, const FString& BossId, const FString& Attack = FString());
	/** Frappe d'un type d'ennemi (`enemy_strikes`) ; "" : il a déjà la sienne ; type inconnu : « * ». */
	static FString StrikeEvent(const FBSAudioConfig& Cfg, const FString& EnemyId);
	/** Tic de mèche selon sa part brûlée (0..1) : trois paliers, de plus en plus aigus. */
	static const TCHAR* FuseCue(float Progress);
	/** Déclencheur d'un coup reçu : Share = part de la vie perdue ; négative : inconnue, taille moyenne. */
	static const TCHAR* HurtCue(const FBSAudioConfig& Cfg, float Share);
	/** Déclencheur d'une rareté (rang 0 commun … 5 unique) : quatre sons qui montent. */
	static const TCHAR* RarityCue(int32 Rank);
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
	/** L'arène s'entend-elle (ambiance, réverbération) ? Jamais au menu ; dans la partie, une fois le premier moment publié. */
	static bool ArenaSounds(bool bMenuWorld, bool bAwaitMatch, bool bMatchLive);
	/** Le son déclenche-t-il le ducking ? */
	static bool Ducks(EBSDuckRule Rule, bool bBossPresent);

	/** Son d'attaque d'un héros (`player.gd > _attack_sfx`) : Sfx[Key], sinon Fallback. */
	static FString HeroSfx(const FBSStringTable& Sfx, const FString& Key, const FString& Fallback = FString());
	/** Clé du souffle de la lame (`hero_hit_present.gd > show_sword_arc`) : thrust (percée), spin (moulinet), finisher, swing. */
	static EBSHeroSwingKind SwingKind(bool bThrust, bool bMoulinet, bool bFinisher, bool bDashAttack);
	static const TCHAR* SwingKey(EBSHeroSwingKind Kind);
	/** Hauteur du souffle du coup Step (0, 1, 2) ; la dernière au-delà, 1 sans réglage. */
	static float SwingPitch(const FBSAudioConfig& Cfg, int32 Step);

	/**
	 * Volume final d'un son (dB) : volume de l'événement + compensation du bus + variation + atténuation (planchée)
	 * + ducking (P4 seulement). Hauteur finale : variation × transposition fixe.
	 */
	static float FinalVolumeDb(const FBSAudioConfig& Cfg, const FBSSoundEventDef& Ev, float VariationDb, float DistanceDb,
		float DuckDbNow);
	static float FinalPitch(const FBSSoundEventDef& Ev, float VariationPitch);

	// --- Boss ---------------------------------------------------------------------------------------------------
	/** Le code du boss joue-t-il lui-même ses sons d'animation et de choc (`boss_own_sounds`) ? */
	static bool BossOwnsSounds(const FBSCueTable& Cues, const FString& BossId);
	/**
	 * Son d'un signal de l'animateur de boss (`boss_model.gd > _play`, `_steps`) à jouer ici : non si le boss joue
	 * ses propres sons ou si le clip est joué ailleurs (intro, par l'arrivée mise en scène).
	 */
	static bool BossAnimSoundHere(const FBSCueTable& Cues, const FString& BossId, const FString& Clip);
	/** Niveau d'une boucle de présence (dB) : repos + MovingDb × part de vitesse (0..1) (`boss_soundscape.gd > loop_db`). */
	static float PresenceLoopDb(const FBSPresenceLoop& Loop, float MoveShare);
	/** Hauteur d'une boucle qui suit les rouages : |rpm| / RpmRef, bornée ; 1 sinon (`loop_pitch`). */
	static float PresenceLoopPitch(const FBSPresenceLoop& Loop, float Rpm);
	/** Attente avant la voix au repos n° N : hachage déterministe dans [MinS, MaxS] (`vocal_delay`, pas de hasard de jeu). */
	static float PresenceVocalDelay(int32 N, float MinS, float MaxS);

	/**
	 * Battement de vie basse : LeftS est décompté de Dt ; vrai quand le cœur bat, et LeftS repart (1,15 s au seuil Ratio,
	 * 0,75 s tout près de la mort). Au-dessus du seuil, mort ou bActive faux : silence, et le premier battement est immédiat.
	 */
	static bool LowHealthBeat(float Life, float Ratio, bool bActive, float Dt, float& LeftS);

	// --- Moteur -------------------------------------------------------------------------------------------------
	/** Priorité moteur d'un son (plus haut = gardé) : P1 → 4 … P4 → 1, pour que le moteur coupe d'abord les P4. */
	static float EnginePriority(int32 Priority);
};

/** Réverbération Unreal (UReverbEffect) équivalente à l'AudioEffectReverb d'une carte (`arena_maps.json`). */
struct BESTSLAYER_API FBSReverbParams
{
	float DecayTime = 1.49f;
	float DecayHFRatio = 0.83f;
	float Diffusion = 1.f;
	float Density = 1.f;
	float GainHF = 0.89f;
	float ReflectionsDelay = 0.007f;
	float LateDelay = 0.011f;
	/** Volume de la réverbération (0..1, ActivateReverbEffect). */
	float Volume = 0.f;

	/**
	 * Correspondance approchée (Freeverb de Godot → réverbération du moteur) : room_size règle la durée (0,3 à 3 s),
	 * damping l'amortissement des aigus, spread la diffusion (hipass ignoré : pas de passe-haut), predelay la première
	 * réflexion, wet le volume (wet 0,2 = plein ; le doc d'arena_maps.json plafonne wet à 0,2).
	 */
	static FBSReverbParams From(const FBSArenaReverb& R);
};
