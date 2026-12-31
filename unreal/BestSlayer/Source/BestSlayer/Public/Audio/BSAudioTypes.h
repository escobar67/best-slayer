#pragma once

#include "CoreMinimal.h"

/**
 * Sons et musique (GDD Sons & musique, ADR-0013) : réglages lus dans `assets/data/audio.json` du jeu Godot, sans moteur
 * audio. Portage de la lecture faite par `src/core/audio_service.gd` et `src/core/music_model.gd` (DEFAULTS).
 * Les valeurs par défaut ci-dessous sont celles du code Godot quand une clé manque ; le chargeur remplace tout ce que
 * le JSON donne. Tables « clé → texte » et « clé → liste » en tableaux simples (logique pure testée dans le cloud).
 */

/** Règle de ducking d'un événement (`audio.json > events.<id>.duck`) : true, "boss" (seulement si un boss est là), absent. */
enum class EBSDuckRule : uint8
{
	None,
	Always,
	BossOnly
};

/** Un événement sonore (`audio.json > events.<id>`). */
struct BESTSLAYER_API FBSSoundEventDef
{
	FString Id;
	/** Variantes (fichiers de `assets/audio/sfx/`), dans l'ordre du JSON. */
	TArray<FString> Files;
	/** Bus (Musique, Effets, Ambiance, Voix, Interface) ; vide = Master. */
	FString Bus;
	float VolumeDb = 0.f;
	/** 1 télégraphes et alertes, 2 coups reçus, 3 coups portés / compétences, 4 ambiance et gemmes (3 par défaut). */
	int32 Priority = 3;
	/** Transposition fixe (`pitch`). */
	float Pitch = 1.f;
	/** Variation de hauteur propre (`pitch_var`, ± fraction) ; < 0 = celle du fichier (`pitch_variation`). */
	float PitchVar = -1.f;
	/** Plancher d'atténuation (`floor_db`, dB ≤ 0) ; absent = aucun. */
	bool bHasFloorDb = false;
	float FloorDb = 0.f;
	/** Coupe courte (`length_s` puis fondu `fade_s`) ; 0 = fichier entier. */
	float LengthS = 0.f;
	float FadeS = 0.05f;
	/** Délai minimal entre deux lectures de cet événement (`min_interval_s`, ex. refus martelé) ; 0 = aucun. */
	float MinIntervalS = 0.f;
	EBSDuckRule Duck = EBSDuckRule::None;
	/** Son d'interface (`ui`) : jamais spatialisé. */
	bool bUi = false;
	/** Boucle (ambiances, `loop`, vrai par défaut pour une ambiance). */
	bool bLoop = true;
	/** Prise sous licence du dossier local seulement (`local_only`) : jamais livrée. */
	bool bLocalOnly = false;
	/** Bouche (`mouth`, propre à Unreal) : deux sons de la même bouche ne se superposent pas ; "" = aucune. */
	FString Mouth;
};

/** Table « clé → texte » (combat_events, enemy_telegraphs, boss_vocals…). */
struct BESTSLAYER_API FBSStringTable
{
	TArray<FString> Keys;
	TArray<FString> Values;

	void Set(const FString& Key, const FString& Value);
	/** Valeur de Key ; "" si absente. */
	FString Get(const FString& Key) const;
	bool Has(const FString& Key) const;
};

/** Table « clé → liste de textes » (enemy_impacts, boss_impacts, music > arena_themes). */
struct BESTSLAYER_API FBSStringListTable
{
	TArray<FString> Keys;
	TArray<TArray<FString>> Values;

	void Set(const FString& Key, const TArray<FString>& List);
	/** Liste de Key ; nullptr si absente. */
	const TArray<FString>* Find(const FString& Key) const;
};

/** Table « clé → nombre » (buses, music > theme_gain_db). */
struct BESTSLAYER_API FBSFloatTable
{
	TArray<FString> Keys;
	TArray<float> Values;

	void Set(const FString& Key, float Value);
	/** Valeur de Key ; Fallback si absente. */
	float Get(const FString& Key, float Fallback = 0.f) const;
	bool Has(const FString& Key) const;
};

/** Tempo d'un thème (`music > tempo.<thème>`) : bpm 0 = pas de calage sur la mesure. */
struct BESTSLAYER_API FBSTempo
{
	FString Theme;
	float Bpm = 120.f;
	int32 BeatsPerBar = 4;
};

/**
 * Couches des thèmes séparés (`audio_cues.json > audio_overlay > music_score`). Godot joue des pistes entières : ses seuils
 * n'avaient jamais été entendus. Ici les trois couches (fond, batterie et forge, voix) montent en continu avec le combat, à
 * partir d'un plancher de vague plus vif que la pause : pas de couche qui clignote autour d'un seuil.
 */
struct BESTSLAYER_API FBSMusicScore
{
	bool bOn = false;
	float Prep[3] = {1.f, 0.f, 0.f};
	float Break[3] = {1.f, 0.f, 0.f};
	/** Plancher d'une vague, puis intensités où batterie et brillance sont pleines. */
	float Wave[3] = {1.f, 0.f, 0.f};
	float FullAt[2] = {0.5f, 0.75f};
	float BossIntro[3] = {1.f, 0.f, 0.f};
	float BossFirst[3] = {1.f, 1.f, 0.f};
	/** « Foule pleine » : le plus d'ennemis vus à la fois dans la partie, jamais moins que ce nombre. */
	int32 CrowdFloor = 8;
	/** Intensité où le fond est plein (≤ 0 : le fond reste à Wave[0]). */
	float BaseFullAt = 0.f;
	/** Menus et hub, quand leur thème a des couches. */
	float Menu[3] = {0.8f, 0.f, 0.f};
	/** Un thème qui part de son premier temps monte en EnterFadeS : son attaque s'entend. ≤ 0 : layer_fade_s. */
	float EnterFadeS = 0.f;
	/** Coupures des moments forts (FBSMusicScenes) ; ≤ 0 : moments éteints. */
	float CutFadeS = 0.f;
	/** Durée du motif d'arrivée joué seul, par boss. */
	FBSFloatTable BossHoldS;
	/** Batterie coupée sous le motif d'une nouvelle phase. */
	float PhaseBreakS = 0.f;
	/** Tonique de chaque thème (0 = do … 11 = si) : les motifs courts sonnent dans son ton. */
	FBSFloatTable Tonic;
	/** Mêlée autour d'un boss : les voix (et la relève du pont) montent entre ces deux intensités ; second ≤ 0 : éteint. */
	float BossMelee[2] = {0.f, 0.f};
	/** Thème de boss → son thème de dernière phase, qui prend la suite sur la barre ; absent : le même thème, au plein. */
	FBSStringTable Finale;
};

/** Réglages de la musique (`audio.json > music`, défauts = `music_model.gd > DEFAULTS`). */
struct BESTSLAYER_API FBSMusicConfig
{
	/** Poids de F1 : ennemis vivants, PV manquants, avancée des vagues. */
	float Weights[3] = {0.5f, 0.3f, 0.2f};
	int32 WaveFull = 20;
	/** Seuils des couches : percussions, cuivres/chœurs. */
	float Thresholds[2] = {0.35f, 0.7f};
	float SmoothingS = 2.f;
	float LayerFadeS = 1.5f;
	float ThemeFadeS = 2.f;
	float MenuLayers[3] = {0.8f, 0.f, 0.f};
	float BreakLayers[3] = {1.f, 0.25f, 0.f};
	/** Thème de partie local (piste privée) ; vide = musique publiée adaptative. */
	FString MatchTheme;
	float BossIntroLayers[3] = {1.f, 0.f, 0.f};
	float BossFirstLayers[3] = {1.f, 1.f, 0.f};
	float BossLastLayers[3] = {1.f, 1.f, 1.f};
	float LowHealthRatio = 0.2f;
	float LowHealthDb = -27.f;
	FString BossLocalFallback = TEXT("combat_contremaitre");
	bool bBarSync = true;
	float Bpm = 120.f;
	int32 BeatsPerBar = 4;
	TArray<FBSTempo> Tempo;
	/** Fin de partie : victoire, défaite, égalité ("" = silence). */
	FString EndVictory = TEXT("victory");
	FString EndDefeat = TEXT("defeat");
	FString EndDraw;
	FBSFloatTable ThemeGainDb;
	/** Carte → thèmes de combat joués à tour de rôle. */
	FBSStringListTable ArenaThemes;
	int32 ArenaRotateWaves = 2;
	// Débordement (PvP)
	float PvpPressure = 0.6f;
	float PvpEnemyShare = 0.6f;
	float PvpBreach = 0.25f;
	float PvpHurt = 0.15f;
	float PvpSudden = 0.75f;
	float PvpCalmVolume = 0.55f;
	float PvpBossLayers[3] = {1.f, 1.f, 1.f};
	/** Partition propre à Unreal ; éteinte, les règles de Godot. */
	FBSMusicScore Score;
};

/** Boucle de présence d'un boss (`audio.json > boss_soundscape > <id> > loops`, `boss_soundscape.gd`). */
struct BESTSLAYER_API FBSPresenceLoop
{
	FString Event;
	/** Niveau au repos (dB) et ajout à pleine vitesse de marche. */
	float Db = -10.f;
	float MovingDb = 0.f;
	/** Hauteur qui suit la vitesse des rouages (`pitch_from = "rpm"`) : rpm / RpmRef, bornée. */
	bool bPitchFromRpm = false;
	float RpmRef = 600.f;
	float PitchMin = 0.8f;
	float PitchMax = 1.6f;
};

/** Présence sonore continue d'un boss : boucles collées à lui et voix au repos (`boss_soundscape.gd`). */
struct BESTSLAYER_API FBSBossPresence
{
	FString BossId;
	TArray<FBSPresenceLoop> Loops;
	/** Voix au repos (`boss_vocals`) toutes les [Min, Max] s ; absent = aucune. */
	bool bIdleVocal = false;
	float IdleVocalMinS = 6.f;
	float IdleVocalMaxS = 11.f;
};

/** Réverbération d'une carte sur les Effets (`arena_maps.json > maps.<id>.reverb`, champs d'AudioEffectReverb). */
struct BESTSLAYER_API FBSArenaReverb
{
	bool bOn = false;
	float RoomSize = 0.8f;
	float Damping = 0.5f;
	float Spread = 1.f;
	float Hipass = 0.f;
	float Wet = 0.5f;
	float PredelayMs = 150.f;
	float PredelayFeedback = 0.4f;
};

/** Traitement de la sortie (`default_bus_layout.tres`, bus Master) : compresseur puis limiteur. */
struct BESTSLAYER_API FBSMasterDynamics
{
	float CompThresholdDb = -12.f;
	float CompRatio = 3.f;
	/** Défauts d'AudioEffectCompressor (attack_us 20, release_ms 250) et d'AudioEffectHardLimiter (ceiling −0,3 dB). */
	float CompAttackMs = 0.02f;
	float CompReleaseMs = 250.f;
	/** Gain rendu après le compresseur (dB) : 0 chez Godot. */
	float CompGainDb = 0.f;
	float LimiterCeilingDb = -0.3f;
	float LimiterReleaseMs = 100.f;
};

// --- Propre à Unreal (`audio_cues.json > audio_overlay`) : sans ces clés, rien ne change ------------------------------------

/** Voix sans mots des héros (`voices`). */
struct BESTSLAYER_API FBSHeroVoiceRules
{
	bool bOn = false;
	/** Au-delà de ChainS sans frapper, l'enchaînement est fini ; un souffle ne vient que sur un coup enchaîné. */
	float ChainS = 1.3f;
	/** Écart entre deux souffles (s), tiré entre les deux : 10 à 15 par minute de combat, jamais en cadence. */
	float EffortMinS = 3.2f;
	float EffortMaxS = 6.4f;
};

/** Compétence prête (`ready`) : ce qui mérite d'être dit. */
struct BESTSLAYER_API FBSReadyRules
{
	/** Une recharge plus courte ne s'annonce pas (s). */
	float MinS = 0.f;
	/** Dernier coup plus récent que ça : le joueur enchaîne, on le dit plus bas (s). */
	float QuietS = 0.f;
	/** Dite à pleine voix il y a moins que ça : on le redit plus bas (s). */
	float GapS = 0.f;
	/** Ce que « plus bas » veut dire (dB). */
	float SoftDb = -8.f;
};

/** Musique étouffée quand la vie est basse (`low_life_filter`) ; Hz 0 : éteint. */
struct BESTSLAYER_API FBSLowLifeFilter
{
	float Hz = 0.f;
	/** Durée de la descente, et de la remontée (s). */
	float RampS = 0.5f;
	/** Part du creux devant les coups gardée quand la musique est étouffée : l'aigu où vivent les annonces est déjà libre. */
	float PushShare = 1.f;
	/** Baisse de la musique filtre fermé (dB, ≤ 0) : le grave du cœur passe devant le sien. */
	float MusicDb = 0.f;
};

/** Taille d'un coup reçu, en part de la vie (`hurt_levels`). */
struct BESTSLAYER_API FBSHurtLevels
{
	bool bOn = false;
	float Light = 0.07f;
	float Heavy = 0.2f;
};

/** Raté de peu (`near_miss`) : frappe esquivée à moins de Reach[type], tir qui passe à moins de ShotM. */
struct BESTSLAYER_API FBSNearMissRules
{
	bool bOn = false;
	/** Une frappe partie de plus loin ne me vise pas (m). */
	float StartM = 11.f;
	/** Délai laissé au coup pour toucher, une fois la frappe finie (s). */
	float WindowS = 0.1f;
	float ShotM = 1.6f;
	/** Type d'ennemi → au plus près, de centre à centre, sa frappe est « ratée de peu » (m) ; absent : jamais. */
	FBSFloatTable Reach;
};

/** Musique qui s'écarte devant les coups (`music_push`) : creux (dB) par priorité ou par événement, et son enveloppe. */
struct BESTSLAYER_API FBSMusicPushRules
{
	bool bOn = false;
	float P1Db = -6.f;
	float P2Db = -4.f;
	float AttackMs = 30.f;
	float HoldMs = 120.f;
	float ReleaseMs = 240.f;
	/** Creux que les combats peuvent coûter à la musique (dB·s, oubliés en BudgetS secondes) ; 0 : sans limite. */
	float BudgetDbS = 0.f;
	float BudgetS = 4.f;
	FBSFloatTable Events;
};

/** Les autres sons s'écartent devant une annonce proche (`fx_push`, B1) : creux (dB) par priorité ou par événement, et son enveloppe. */
struct BESTSLAYER_API FBSFxPushRules
{
	bool bOn = false;
	/** Une annonce d'ennemi n'écarte rien au-delà (m) ; un boss écarte toujours. */
	float NearM = 10.f;
	float P1Db = 0.f;
	float P2Db = 0.f;
	float P3Db = 0.f;
	float P4Db = 0.f;
	float AttackMs = 30.f;
	float HoldMs = 300.f;
	float ReleaseMs = 150.f;
	/** Claquement d'un son, jamais entamé (ms) : seule sa queue s'efface. */
	float PunchMs = 60.f;
	/** Secondes de creux entier que la mêlée peut prendre aux coups, oubliées en BudgetOverS secondes ; 0 : sans limite. */
	float BudgetS = 0.f;
	float BudgetOverS = 4.f;
	/** Un son du joueur ne s'écarte jamais plus que cela (dB), quel qu'il soit ; Events peut dire moins. */
	float MineDb = -60.f;
	/** Sons du monde les plus proches du héros, jamais baissés par la foule. */
	int32 CrowdNear = 0;
	/** De CrowdFrom à CrowdFull sons en cours, un son du bus Effets naît jusqu'à CrowdDb plus bas (moitié en P2) ; ni un événement d'Events, ni le joueur. */
	float CrowdDb = 0.f;
	float CrowdFrom = 0.f;
	float CrowdFull = 1.f;
	FBSFloatTable Events;
};

/** Qui parle au premier plan (`danger`, I3) : une attaque qui peut toucher le héros toujours, les autres selon leur distance. */
struct BESTSLAYER_API FBSDangerRules
{
	bool bOn = false;
	/** Annonces en cours à pleine voix, hors de portée du héros comprises ; au-delà, celles hors de portée baissent de OtherDb, sous OtherHz. */
	int32 FullCount = 3;
	float OtherDb = 0.f;
	float OtherHz = 0.f;
	/** Passe-bas (Hz) d'une annonce venue de derrière la caméra. */
	float BehindHz = 0.f;
	/** Ce que le joueur ne voit pas passe avant : sa distance compte pour cette part. */
	float UnseenShare = 1.f;
	/** Ennemi plus près d'un allié que de moi : autant de mètres en plus. */
	float MateM = 0.f;
	/** Une annonce occupe sa place ce temps-là (s). */
	float WindowS = 0.7f;
	/** Jusqu'où l'attaque annoncée peut toucher (m), par annonce. */
	FBSFloatTable Reach;
	/** Annonces dont le nom ne le dit pas. */
	TArray<FString> Also;
};

/** Compresseur du mode nuit (`night`) : écarts réduits, le faible remonté. */
struct BESTSLAYER_API FBSNightRules
{
	float CompThresholdDb = -18.f;
	float CompRatio = 4.f;
	float CompGainDb = 4.f;
};

/** Qui marche et comment (`bodies > walkers`). */
struct BESTSLAYER_API FBSWalkerDef
{
	FString Id;
	/** `pas_<sol>_<Weight>` ; vide : aucun pas (Sévère flotte), la tenue seule suit la distance. */
	FString Weight;
	/** Distance entre deux pas quand l'animation ne donne pas les pieds (m). */
	float StrideM = 1.9f;
	FString Gear;
	FString Rustle;
	FString Jump;
	FString Land;
	FString LandHard;
};

/** Fer pris dans le dallage d'une carte (`bodies > plates > <carte>`) : le pas change de matière là où l'œil la voit changer. */
struct BESTSLAYER_API FBSFloorPlates
{
	FString Map;
	/** Matière de ces plaques, et de ce qui dépasse du sol de plus de AboveM mètres (0 : rien). */
	FString Floor;
	float AboveM = 0.f;
	/** Une pièce du moule : centre, demi-longueur, demi-largeur (m, repère du sol d'Unreal), angle (°), évasement ; reflétée en y. */
	struct FPart { float X = 0.f, Y = 0.f, HalfX = 0.f, HalfY = 0.f, AngleDeg = 0.f, Round = 0.f, Flare = 0.f; };
	TArray<FPart> Mould;
	/** Grille de caniveau : centre et côtés (m), repère des fiches d'arène (x, z). */
	struct FGrate { float X = 0.f, Z = 0.f, SizeX = 0.f, SizeZ = 0.f; };
	TArray<FGrate> Grates;

	/** P : mètres depuis le centre de l'arène, axes d'Unreal (hauteur au-dessus du sol en Z). */
	bool Covers(const FVector& P) const;
};

/** Corps qui s'entendent (`bodies`). */
struct BESTSLAYER_API FBSBodyRules
{
	bool bOn = false;
	/** Vitesse de chute (m/s) d'une réception lourde ; vitesse à plat au-delà de laquelle on glisse (dash) sans poser le pied. */
	float HardLandMs = 11.f;
	float DashMs = 13.f;
	/** Ennemis dont on entend les pas, les plus proches seulement ; 0 : tous. SeenDb (≤ 0) : plus bas devant la caméra. */
	int32 FoesMax = 0;
	float SeenDb = 0.f;
	/** Carte → matière du sol. */
	FBSStringTable Floors;
	/** Fer posé dans la pierre de certaines cartes. */
	TArray<FBSFloorPlates> Plates;
	TArray<FBSWalkerDef> Walkers;

	/** Marcheur Id ; nullptr s'il ne s'entend pas. */
	const FBSWalkerDef* Find(const FString& Id) const;
};

/** Un point sonore d'un lieu (`places > maps > <carte>`). */
struct BESTSLAYER_API FBSPlacePoint
{
	FString Event;
	/** Repère des fiches d'arène (x, hauteur, z en m depuis le centre). */
	FVector At = FVector::ZeroVector;
	/** Événement rare entre MinS et MaxS secondes ; 0 : boucle qui tient sa place. */
	float MinS = 0.f;
	float MaxS = 0.f;

	bool IsRare() const { return MaxS > 0.f; }
};

/** Points sonores des lieux (`places`), et fond qui remonte quand le combat se tait. */
struct BESTSLAYER_API FBSPlaces
{
	float CalmLiftDb = 0.f;
	float CalmMusicDb = 0.f;
	float LiftS = 2.5f;
	/** Le plus que la distance retire à un son de lieu (dB) : une cloche à 70 m s'entend encore. */
	float FloorDb = -80.f;
	TArray<FString> Maps;
	TArray<TArray<FBSPlacePoint>> Points;

	/** Points de la carte ; nullptr si elle n'en a pas. */
	const TArray<FBSPlacePoint>* Find(const FString& MapId) const;
};

/** Réglages des sons (`audio.json`, défauts = ceux de `audio_service.gd` quand une clé manque). */
struct BESTSLAYER_API FBSAudioConfig
{
	int32 MaxVoices = 48;
	int32 MaxPerSound = 4;
	/** Variation de hauteur par défaut (± fraction). */
	float PitchVariation = 0.05f;
	/** Variation de volume (dB, appliquée à ± la moitié : `audio_voice_model.gd > variation`). */
	float VolumeVariationDb = 2.f;
	/** Compensation de mixage de chaque bus (dB), ajoutée au volume de chaque son qui y joue. */
	FBSFloatTable BusTrimDb;
	TArray<FBSSoundEventDef> Events;
	FBSStringTable CombatEvents;
	FBSStringTable DamageTypes;
	FBSStringTable EnemyTelegraphs;
	FBSStringListTable EnemyImpacts;
	FBSStringTable EnemyDeaths;
	FBSStringTable EnemyShots;
	FBSStringTable EnemyVocals;
	FBSStringTable BossTelegraphs;
	FBSStringTable BossVocals;
	FBSStringListTable BossImpacts;
	FBSStringTable VoiceEvents;
	float AmbienceFadeS = 2.5f;
	float VoiceMinGapS = 8.f;
	float VoiceTelegraphGuardS = 1.f;
	int32 DedupMs = 40;
	float DedupRadiusM = 1.5f;
	/** F2 : plein jusqu'à FullM, silence à SilentM, plancher des P1. */
	float SpatialFullM = 5.f;
	float SpatialSilentM = 40.f;
	float SpatialP1FloorDb = -18.f;
	float DuckDb = -4.f;
	float DuckHoldS = 1.f;
	FBSMusicConfig Music;
	/** Présence continue de chaque boss (`boss_soundscape`). */
	TArray<FBSBossPresence> Presence;
	FBSMasterDynamics Master;
	/** Frappe de chaque type d'ennemi (`enemy_strikes`) ; "" : son déjà joué par l'ennemi ; « * » : tout type absent. */
	FBSStringTable EnemyStrikes;
	FBSHeroVoiceRules HeroVoices;
	FBSReadyRules Ready;
	FBSLowLifeFilter LowLife;
	FBSHurtLevels Hurt;
	FBSNearMissRules NearMiss;
	FBSMusicPushRules MusicPush;
	FBSFxPushRules FxPush;
	FBSDangerRules Danger;
	FBSNightRules Night;
	/** Matière d'un héros sous les coups d'un autre (`hero_impacts`). */
	FBSStringListTable HeroImpacts;
	/** Hauteur du souffle de la lame, coup par coup du combo (`hero_swing_pitch`). */
	TArray<float> SwingPitch;
	FBSBodyRules Bodies;
	FBSPlaces Places;

	/** Présence d'un boss ; nullptr s'il n'en a pas. */
	const FBSBossPresence* FindPresence(const FString& BossId) const;
	/** Événement déclaré ; nullptr sinon. */
	const FBSSoundEventDef* FindEvent(const FString& Id) const;
	bool HasEvent(const FString& Id) const { return FindEvent(Id) != nullptr; }
};
