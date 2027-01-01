#pragma once

#include "CoreMinimal.h"
#include "BSGameDataTypes.generated.h"

/**
 * Données d'équilibrage de Best Slayer, lues dans les JSON de `assets/data/` (les mêmes que le jeu Godot).
 * Les valeurs gardent les unités des JSON : mètres, secondes, degrés, ticks à 60 Hz.
 * La conversion vers les unités d'Unreal (centimètres) se fait à l'usage, avec BSUnits.
 */

/** Combo d'épée du héros (`heroes/<id>.json > attack`). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSHeroAttackData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Name;
	/** Dégâts des coups 1 à 3. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<float> ComboDamage;
	/** Recul des coups 1 à 3 (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<float> ComboKnockback;
	/** Portée du coup (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Range = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HalfAngleDeg = 0.f;
	/** Ticks de préparation, coup, récupération de chaque coup ordinaire. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<int32> PhaseTicks;
	/** Ticks de préparation, coup, récupération du finisher. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<int32> FinisherPhaseTicks;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ComboWindowTicks = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MoveFactor = 0.f;
	/** Pas en avant d'un coup ordinaire / du finisher (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float StepForward = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float FinisherStepForward = 0.f;
};

/** Attaque de dash (`dash_attack`). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSDashAttackData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Damage = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Knockback = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 StrikeTicks = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float StrikeSpeed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HitRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 RecoverTicks = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 WindowTicks = 0;
};

/** Estoc plongeant (`plunge`). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSPlungeData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Damage = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Knockback = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Radius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float FallSpeed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 WindupTicks = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 RecoverTicks = 0;
};

/** Compétence (`skill`). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSSkillData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Cooldown = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Damage = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Range = 0.f;
};

/** Un héros (`heroes/<id>.json`). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSHeroData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxHealth = 0.f;
	/** Vitesse de course (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MoveSpeed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Armor = 0.f;
	/** Recharge du dash (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DashCooldown = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSHeroAttackData Attack;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSDashAttackData DashAttack;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSPlungeData Plunge;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSSkillData Skill;
	/** Échelle du modèle visible (stature > scale ; hero_roster.gd > model_scale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float StatureScale = 1.f;
};

/**
 * Un type d'ennemi (`enemies.json > types > <id>`).
 * Les champs communs sont typés ; les champs propres à un type (mèche du Pétard, coup du Tank…)
 * restent dans Numbers, sous leur nom JSON.
 */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSEnemyData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Health = 0.f;
	/** Vitesse de marche (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Speed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Damage = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Armor = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float KnockbackResist = 0.f;
	/** Préparation de l'attaque (s) : durée du télégraphe. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Windup = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Recover = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName DamageType;
	/** Toutes les valeurs numériques du type, sous leur nom JSON (ex. "fuse", "slam_range"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Numbers;
	/** Résistances (`resist`) par type de dégât : 0,5 = moitié moins, −0,2 = faiblesse, 20 % de plus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Resist;
	/** Couleurs du type (valeurs « #RRGGBB » du JSON, ex. heal_color, molten_color), en linéaire. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FLinearColor> Colors;

	/** Résistance à un type de dégât ; vide = « physique » (damage_packet.gd). 0 si le type n'en a pas. */
	float GetResistance(FName Type) const
	{
		const float* Found = Resist.Find(Type.IsNone() ? FName(TEXT("physique")) : Type);
		return Found ? *Found : 0.f;
	}

	/** Valeur numérique par son nom JSON, ou Default si le type ne l'a pas. */
	float GetNumber(FName Key, float Default = 0.f) const
	{
		const float* Found = Numbers.Find(Key);
		return Found ? *Found : Default;
	}
};

/** Choix de cible par menace (`enemies.json > ai.targeting`, `elite.targeting`, `bosses.json > targeting`) : m et s. */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSTargetingData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ThreatBonus = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ThreatWindow = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SwitchMargin = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SwitchCooldown = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float GuardThreatBonus = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float GuardRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DamageThreatBonus = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DamageHalfLife = 3.f;
	/** Boss : la cible ne change pas pendant la préparation, puis pendant le coup (`lock_states`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bLockWindup = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bLockActive = false;
};

/** Couvert contre les coups de zone des monstres (`enemies.json > ai.area_cover`), en m. */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSAreaCoverData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bEnabled = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float OriginLift = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float TargetLift = 0.9f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MinDistance = 0.5f;
	/** Attaques de boss dont la zone annoncée est exacte : le décor ne les arrête pas. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FName> ExemptTags;
};

/** Réglages communs de l'IA des ennemis (`enemies.json` : min_telegraph, prep_jitter, ai). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSEnemyAIData
{
	GENERATED_BODY()

	/** Plancher de toute préparation d'attaque (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MinTelegraph = 0.f;
	/** Variation aléatoire des préparations (±, fraction). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PrepJitter = 0.f;
	/** Ticks (60 Hz) entre deux décisions d'attaque. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 DecisionInterval = 1;
	/** Recul effectif à partir duquel un coup interrompt une préparation (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float InterruptThreshold = 0.f;
	/** Durée de l'apparition (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SpawnTime = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float GravityMultiplier = 1.f;
	/** Distance de séparation entre ennemis (m) et gain du ressort. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SeparationDistance = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SeparationGain = 0.f;
	/** On cesse d'avancer vers un voisin à moins de SeparationDistance × cette valeur. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SeparationLookahead = 1.25f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSTargetingData Targeting;
	/** Même chose pour une Élite (`elite.targeting` par-dessus `ai.targeting`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSTargetingData EliteTargeting;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSAreaCoverData AreaCover;
	/** Ennemi tombé hors de l'arène : pieds sous OutOfArenaY (m, par rapport au sol) pendant OutOfArenaDelay (s) = mort. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float OutOfArenaY = -5.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float OutOfArenaDelay = 1.f;
	/** Centre de l'arène dans le repère du jeu Godot (x, z en m) ; sans héros, l'ennemi y rentre et s'arrête à HomeStopDistance (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector2D ArenaCenter = FVector2D::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HomeStopDistance = 1.f;
	/** Contournement des obstacles bas : ticks de mémoire après le dernier contact, hauteur maximale (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 SkirtMemoryTicks = 20;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SkirtMaxHeight = 1.6f;
	/** Projection contre le décor (`ai > wall_slam`) : reculs et vitesses en m/s, étourdissements en s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bWallSlam = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float WallSlamMinKnockback = 9.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float WallSlamMinSpeed = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float WallSlamMaxNormalZ = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float WallSlamStun = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float WallSlamEliteStun = 0.5f;
	/** Sursaut et jauge de rupture (`ai > hit_reaction`, `ai > poise`), sous « groupe.clé » ; vide : les ennemis n'encaissent pas. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Reactions;
	/** Étiquettes des coups finaux des héros (`ai > hit_reaction > heavy_tags`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FName> FinalHitTags;

	float GetReaction(FName Key, float Default = 0.f) const
	{
		const float* Found = Reactions.Find(Key);
		return Found ? *Found : Default;
	}
};

/** Une attaque de boss (`bosses.json > <id> > attacks > <attaque>`). Durées en s, distances en m. */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSBossAttackData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Weight = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Windup = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Recover = 0.f;
	/** Recharge (s) ; 0 = aucune. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Cooldown = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MinPhase = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MaxPhase = 99;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MinRange = 0.f;
	/** Portée max (m) ; négative = illimitée. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxRange = -1.f;
	/** Toutes les valeurs numériques de l'attaque, sous leur nom JSON (hits, radius, ring_end…). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Numbers;
	/** Couleurs de l'attaque (valeurs « #RRGGBB » du JSON, ex. molten_color), en linéaire. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FLinearColor> Colors;
	/** Textes de l'attaque hors couleurs (ex. hatch_type = « tireur »), sous leur nom JSON. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FString> Strings;
	// Objets imbriqués d'une attaque (ex. jet > beam, jet > reticle) aplatis en « <objet>.<clé> » : nombres à tous les
	// niveaux dans Numbers, couleurs et textes sur un niveau (« beam.wall_ray_height », « beam.color »). Listes de
	// nombres aplaties en « <clé>_<i> » (meltdown > waves → waves_0, waves_1, waves_2).

	float GetNumber(FName Key, float Default = 0.f) const
	{
		const float* Found = Numbers.Find(Key);
		return Found ? *Found : Default;
	}
};

/** Réglages communs des boss (`bosses.json` : min_telegraph, selection, stagger, phase_change). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSBossCommonData
{
	GENERATED_BODY()

	/** Plancher de toute préparation d'attaque de boss (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MinTelegraph = 0.f;
	/** Sélection : poids × RepeatWeightMult si c'était la dernière attaque, MaxRepeats fois de suite au plus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RepeatWeightMult = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MaxRepeats = 2;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RepositionTime = 0.f;
	/** Temps pour se relever après un étourdissement, sans avancer ni préparer de coup (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RiseTime = 0.f;
	/** Récupération × PhaseRecoverMult^(phase − 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PhaseRecoverMult = 1.f;
	/** Jauge de déséquilibre (stagger) : toutes les valeurs, sous leur nom JSON. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Stagger;
	/** Gains de la jauge par étiquette des kits (stagger > tag_gains). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> StaggerTagGains;
	/** Onde du changement de phase (push_radius m, push_speed m/s, push_time s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> PhaseChange;
	/** Joueur collé au boss (réglage Unreal `contact` : gap m, patience s, rear_deg, rear_reach m) ; vide = pas de riposte. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Contact;
	/** Coop (`coop`) : PV et seuil de déséquilibre × (1 + part × héros en plus). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float CoopHealthPerHero = 0.75f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float CoopStaggerPerHero = 0.5f;
	/** Réglages des ennemis, puis `targeting` de bosses.json par-dessus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSTargetingData Targeting;
	/** Pas (60 Hz) entre deux choix de cible, et couvert des zones : ceux des ennemis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 DecisionInterval = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSAreaCoverData AreaCover;
};

/** Un boss (`bosses.json > <id>`). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSBossData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Epithet;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Health = 0.f;
	/** Vitesse de marche (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Speed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DamageMult = 1.f;
	/** Seuils de phase en fraction des PV (phase2_at). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<float> PhaseThresholds;
	/** Durée du changement de phase (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PhaseTransition = 0.f;
	/** Ruée vers le héros au-delà de RushRange (m), vitesse × RushSpeedMult. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RushRange = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RushSpeedMult = 1.f;
	/** Échelle du modèle en jeu (model > scale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ModelScale = 1.f;
	/** Durée de l'entrée en scène, invulnérable (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float IntroTime = 2.f;
	/** Couleur du télégraphe du boss (model > telegraph), rouge si absente. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor TelegraphColor = FLinearColor::Red;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FBSBossAttackData> Attacks;
	/** Renforts de la phase 2 : nombre, type, distance (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Phase2Adds = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Phase2AddType;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Phase2AddDistance = 0.f;
	/**
	 * Boss final (bosses.json > <boss> > phase_timer, armor ; final_only) : phase suivante après PhaseTimerSeconds de
	 * combat actif par phase, et armure à paliers contre les rafales de dégâts. Appliqués seulement si la partie
	 * désigne ce boss comme final (partie_courte.json > boss_is_final).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bPhaseTimer = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PhaseTimerSeconds = 75.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bArmor = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ArmorWindowTicks = 300;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ArmorThresholdShare = 0.12f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ArmorMaxTier = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ArmorReductionPerTier = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ArmorCalmTicks = 180;
	/** Modèle côté Godot (`res://…`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString GodotModelPath;
	/** Le même modèle une fois importé dans Unreal (`/Game/…`), voir BSAssetPaths. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString UnrealModelPath;
	/**
	 * Valeurs numériques du boss hors attaques, sous leur nom JSON ; objets imbriqués aplatis à tous les niveaux en clés
	 * pointées (keep_min, hop_time, arrival.land_t, model.shatter.vanish.after_s). Listes de nombres en « <clé>_<i> »
	 * (model.rouages_vivants.spark_every_s_0).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Numbers;
	/** Accessoires du boss (props > cube, saw), chemins Unreal des modèles importés (`/Game/…`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FString> Props;

	float GetNumber(FName Key, float Default = 0.f) const
	{
		const float* Found = Numbers.Find(Key);
		return Found ? *Found : Default;
	}
	/** Entrée courte (réglage Unreal `arrival_short`) : ses instants remplacent ceux d'`arrival`, sa durée celle d'intro_time. Faux si elle n'est pas réglée. */
	bool UseShortArrival()
	{
		const float* Short = Numbers.Find(TEXT("arrival_short.intro_time"));
		if (!Short || *Short <= 0.f) { return false; }
		IntroTime = *Short;
		const FString Head = TEXT("arrival_short.");
		TMap<FName, float> Over;
		for (const TPair<FName, float>& N : Numbers)
		{
			const FString Key = N.Key.ToString();
			if (Key.StartsWith(Head)) { Over.Add(FName(*(FString(TEXT("arrival.")) + Key.Mid(Head.Len(), Key.Len() - Head.Len()))), N.Value); }
		}
		for (const TPair<FName, float>& N : Over) { Numbers.Add(N.Key, N.Value); }
		return true;
	}
};

/** Caméra à l'épaule (`hero_controller.json > camera`). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSCameraData
{
	GENERATED_BODY()

	/** Longueur du bras (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Distance = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PivotHeight = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PitchDeg = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ShoulderOffset = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ProbeRadius = 0.f;

	/** Combat de boss (`feedback.json > boss_fight_camera`) : la caméra recule et s'ouvre pour garder le boss dans le cadre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bBossFight = false;
	/** Recul du bras (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BossFightExtraDistance = 0.f;
	/** Ouverture du champ vertical (degrés). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BossFightFovAddDeg = 0.f;
	/** Distance héros-boss maximale (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BossFightRangeM = 45.f;
	/** Vitesse du lissage (/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BossFightK = 1.2f;
};

/** Ressenti des coups (`feedback.json`). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSFeedbackData
{
	GENERATED_BODY()

	/** Gel de l'image par type de coup (ms) : hit, heavy, crit, finisher, hurt… */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> HitstopMs;
	/** Intensité de secousse par type de coup (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Shake;
	/** Secousse d'un gros impact ennemi proche (`shake_near`) : X = trauma, Y = rayon (m) ; × (1 − distance / rayon)². */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FVector2D> ShakeNear;
	/** Couleur du télégraphe par type d'ennemi (`telegraph > colors`) : rouge corps à corps, orange feu… */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FLinearColor> TelegraphColors;
	/** Couleurs de l'orbe du Tireur (`enemy_orb`) : body_color (vert acide), core_color, reflected_color (or). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FLinearColor> OrbColors;
	/** Orbes qui portent une lumière en même temps (`readability.projectile_lights_max`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 OrbLightsMax = 8;
};

/** Vagues (`arena_waves.json`) : rythme, budget, montée, plafond de vivants, portes. */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSWaveData
{
	GENERATED_BODY()

	/** Toutes les valeurs numériques de premier niveau, sous leur nom JSON (prep_time, budget_base, group_interval…). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Numbers;
	/** Poids de tirage, vague de déblocage et part maximale du budget par type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> TypeWeights;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, int32> TypeUnlockWave;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> TypeMaxShare;
	/** Portes des vagues (gates : count, min_separation, spread, attempts, pick_hero_clearance, max_gap_deg…). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Gates;
	/** Points des portes (m, X/Z de Godot → X/Y d'Unreal), relatifs au centre de l'arène. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FVector2D> GatePoints;

	float GetNumber(FName Key, float Default = 0.f) const
	{
		const float* Found = Numbers.Find(Key);
		return Found ? *Found : Default;
	}
	float GetGate(FName Key, float Default = 0.f) const
	{
		const float* Found = Gates.Find(Key);
		return Found ? *Found : Default;
	}
};

/** Règles propres à la partie courte (`unreal/BestSlayer/Data/partie_courte.json`) : nombre de vagues, boss, types. */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSSliceRules
{
	GENERATED_BODY()

	/** Dernière vague avant le boss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 FinalWave = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Boss;
	/** Entrée du boss (s) tant que l'arrivée par la porte de forge n'est pas reprise ; < 0 = intro_time de bosses.json. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BossIntroTime = -1.f;
	/** Le boss de la tranche est le boss final : son minuteur de phase et son armure (final_only) s'appliquent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bBossIsFinal = false;
	/** Minuteur de phase du boss final autorisé (partie_courte.json > boss_phase_timer) ; éteint dans la partie courte. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bBossPhaseTimer = false;
	/** Vague de déblocage de chaque type de la partie courte (remplace type_unlock_wave, fait pour 8 vagues et plus). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, int32> TypeUnlockWave;
};

/** Tout ce que la partie courte lit dans les JSON. */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSGameData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FBSHeroData> Heroes;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FBSEnemyData> Enemies;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSEnemyAIData EnemyAI;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FBSBossData> Bosses;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSBossCommonData BossCommon;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSCameraData Camera;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSFeedbackData Feedback;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSWaveData Waves;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBSSliceRules Slice;
};

/** Conversion des unités des JSON (Godot) vers Unreal. */
namespace BSUnits
{
	/** 1 m (Godot) = 100 cm (Unreal). */
	constexpr float CmPerMeter = 100.f;
	/** Le gameplay de Best Slayer compte en ticks de 60 Hz. */
	constexpr float TicksPerSecond = 60.f;

	inline float Meters(float M) { return M * CmPerMeter; }
	inline float Ticks(int32 T) { return static_cast<float>(T) / TicksPerSecond; }
	/**
	 * Point au sol des JSON (Godot : [x, z] en m) → Unreal (cm). Même conversion que l'arène (BSArenaSpace::ToUnreal,
	 * fil de la Fonderie) : Unreal X = −Godot Z (le nord de Godot, haut-fourneau et porte de forge, est +X), Unreal Y = Godot X.
	 */
	inline FVector GodotXZToUE(double X, double Z) { return FVector(Meters(-Z), Meters(X), 0.f); }
}
