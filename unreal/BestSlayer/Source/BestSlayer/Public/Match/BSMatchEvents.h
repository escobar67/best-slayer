#pragma once

#include "CoreMinimal.h"
#include "Progression/BSItemCatalog.h"
#include "Progression/BSWallet.h"

class FBSFlatJson;
class FBSGameRng;
class FBSRngStreams;

/**
 * Événements aléatoires d'une partie (GDD Événements aléatoires, n° 15) et la Faille (même GDD, section « La Faille »),
 * portés de `event_rules.gd`, `event_director.gd`, `rift_rules.gd` et `rift_director.gd`. Logique pure : le monde et
 * l'économie passent par IBSMatchEventPorts, le hasard par les flux « events », « rift » et « merchant:<n> ».
 * Positions en mètres, X et Z de Godot, relatives au centre de l'arène.
 *
 * Phases d'un événement : aucun → posé (time_left) → conclu ou expiré → aucun. La Faille Instable a deux temps : portail
 * fermé, puis ouvert (coffres). Un boss ou la fin de partie retire tout (Clear). Ignorer un événement ne coûte rien.
 */

/** Un ennemi demandé par un événement. */
struct BESTSLAYER_API FBSAmbushEntry
{
	FString Type;
	bool bElite = false;
	FString Affix;
};

struct BESTSLAYER_API FBSEventHero
{
	int32 Slot = 1;
	bool bAlive = true;
	FVector2D Pos = FVector2D(0.0, 0.0);
};

enum class EBSMatchEventType : uint8
{
	None,
	Altar,
	Merchant,
	Convoy,
	Breach,
	Anomaly
};

/** Ce que les événements demandent au reste de la partie. */
class BESTSLAYER_API IBSMatchEventPorts
{
public:
	virtual ~IBSMatchEventPorts() = default;

	/** Sol libre à ce point (décor, bornes). */
	virtual bool IsFree(const FVector2D& Pos) const { return true; }
	virtual void Grant(int32 Slot, const TArray<FBSResourceAmount>& Gains) = 0;
	/** Motif d'un refus de dépense ; vide si le joueur peut payer. */
	virtual FString SpendRefusal(int32 Slot, const TArray<FBSResourceAmount>& Costs) const = 0;
	virtual bool Spend(int32 Slot, const TArray<FBSResourceAmount>& Costs) = 0;
	/** PV max actuels et de base du héros ; faux si le héros n'a pas de stats (pacte refusé). */
	virtual bool MaxHealthOf(int32 Slot, float& OutCurrent, float& OutBase) const = 0;
	/** Pose un modificateur de stat (couche « mult » ou « add ») sous une source nommée ; faux si la stat n'existe pas. */
	virtual bool AddModifier(int32 Slot, const FString& Stat, const FString& Layer, float Value, const FString& Source) = 0;
	virtual void RemoveModifiers(int32 Slot, const FString& Source) = 0;
	/** Ouvre une offre d'objets d'au moins MinRarity pour ce joueur. */
	virtual void OpenRewardOffer(int32 Slot, const FString& MinRarity) = 0;
	/** Objets de l'étal, tirés dans Rng (rareté minimale, jamais d'Unique). */
	virtual TArray<FBSItemDef> DrawMerchantItems(int32 Slot, const FString& MinRarity, int32 Count, FBSGameRng& Rng) = 0;
	/** Faux si le joueur ne peut plus porter cet objet (maximum atteint). */
	virtual bool GiveItem(int32 Slot, const FBSItemDef& Item) = 0;
	/** Ennemis achetés avec BudgetMult × le budget de la vague Wave (WaveComposer.compose, flux Rng). */
	virtual TArray<FBSAmbushEntry> ComposeDanger(int32 Wave, float BudgetMult, FBSGameRng& Rng) = 0;
	/** Gains de la source « chest », tirés pour ce joueur (non crédités). */
	virtual TArray<FBSResourceAmount> RollChest(int32 Wave, int32 Slot) = 0;
	virtual void SpawnAmbush(const TArray<FBSAmbushEntry>& Entries, const TArray<FVector2D>& Positions) = 0;
};

struct BESTSLAYER_API FBSEventCurse
{
	FString Id;
	FString Label;
	int32 Weight = 0;
	TArray<FBSItemStat> Stats;
};

struct BESTSLAYER_API FBSEventModifier
{
	FString Stat;
	FString Layer;
	float Value = 0.f;
};

/** Un événement de `events.json > events`. Seuls les champs de son type sont remplis. */
struct BESTSLAYER_API FBSEventDef
{
	FString Id;
	FString Label;
	FString Sub;
	EBSMatchEventType Type = EBSMatchEventType::None;
	int32 Weight = 0;
	int32 MinWave = 0;
	bool bSoloOnly = false;
	// Autel
	float SacrificeBase = 0.f;
	float SacrificeMax = 0.f;
	float HealthFloor = 0.f;
	// Marchand
	int32 OfferCount = 0;
	FString MinRarity;
	double DiscountMin = 0.0;
	double DiscountMax = 0.0;
	double CurseChance = 0.0;
	/** Prix de base par rang de rareté (commun à unique). */
	TArray<int32> BasePrice;
	TArray<FBSEventCurse> Curses;
	TArray<FString> Pitches;
	// Convoi
	/** Épave modélisée (chemin Godot res://…glb, events.json > model) ; vide : formes simples. */
	FString Model;
	float Seconds = 0.f;
	int32 LootGoldBase = 0;
	int32 LootGoldPerWave = 0;
	float EscortGoldMult = 0.f;
	float EscortDistance = 0.f;
	float EscortSpeed = 0.f;
	float EscortRadius = 0.f;
	int32 AmbushBase = 0;
	int32 AmbushPerWaves = 1;
	int32 AmbushMax = 0;
	double AmbushRingMin = 0.0;
	double AmbushRingMax = 0.0;
	struct FWeight { FString Id; int32 Weight = 0; };
	TArray<FWeight> AmbushTypes;
	// Faille Instable
	float LootSeconds = 0.f;
	int32 ChestsBase = 0;
	int32 ChestsPerWaves = 1;
	int32 ChestsMax = 0;
	double ChestRingMin = 0.0;
	double ChestRingMax = 0.0;
	float DangerBudgetMult = 0.f;
	double DangerRingMin = 0.0;
	double DangerRingMax = 0.0;
	// Anomalie
	TArray<FBSEventModifier> Modifiers;
};

/** Pose d'un point d'intérêt : anneau autour du centre, à distance des héros. */
struct BESTSLAYER_API FBSPoiPlacement
{
	double RingMin = 0.0;
	double RingMax = 0.0;
	double HeroDistance = 0.0;
	int32 Attempts = 0;
};

struct BESTSLAYER_API FBSEventsConfig
{
	TArray<FString> Modes;
	TArray<int32> Windows;
	float PoiSeconds = 0.f;
	float AnomalySeconds = 0.f;
	FBSPoiPlacement Placement;
	/** Triés par identifiant : l'ordre du JSON ne change pas le tirage. */
	TArray<FBSEventDef> Events;

	const FBSEventDef* Find(const FString& Id) const;
	/** Lit `events.json` aplati ; faux (erreurs nommées) si une donnée du type d'un événement manque. */
	bool Load(const FBSFlatJson& Json, TArray<FString>& OutErrors);
	/** Clés directes sous Prefix, triées (« events » → autel_pacte, convoi_ecrase…). */
	static TArray<FString> IdsIn(const FBSFlatJson& Json, const FString& Prefix);
};

/**
 * Modèles des repères propres à Unreal (Data/match_models.json), pour ce que events.json ne modélise pas : autel,
 * marchand (par identifiant d'événement) et coffre de la Faille Instable. Chemins écrits comme ceux de Godot
 * (res://assets/models/props/…glb) pour BSAssetPaths::PropMesh ; vide : le repère garde ses formes simples.
 */
struct BESTSLAYER_API FBSMatchModels
{
	/** Modèle d'un événement par son identifiant. */
	struct FEventModel { FString Id; FString Path; };
	TArray<FEventModel> Events;
	FString BreachChest;
	/** Porte des vagues. */
	FString Gate;

	/** Lit `events.<id>`, `breach_chest` et `gate` ; les clés inconnues ou numériques sont ignorées. */
	static FBSMatchModels Read(const FBSFlatJson& Json);
	/** Modèle d'un événement : celui de events.json d'abord (convoi), sinon celui de match_models.json. */
	FString ForEvent(const FBSEventDef& Def) const;
};

/** Article de l'étal du Marchand Louche. */
struct BESTSLAYER_API FBSMerchantEntry
{
	FBSItemDef Item;
	int32 Price = 0;
	double Discount = 0.0;
	/** Libellé de la malédiction, montré avant l'achat ; vide sans malédiction. */
	FString Curse;
	FString Pitch;
	bool bSold = false;
};

struct BESTSLAYER_API FBSMerchantStall
{
	int32 Slot = 0;
	TArray<FBSMerchantEntry> Entries;
};

namespace BSEventRules
{
	/** Une fenêtre s'ouvre-t-elle après cette vague, dans ce mode (R1) ? */
	BESTSLAYER_API bool IsWindow(int32 Wave, const FBSEventsConfig& Cfg, const FString& Mode);
	/** Tire un événement débloqué (poids) ; nullptr si aucun. */
	BESTSLAYER_API const FBSEventDef* Draw(const FBSEventsConfig& Cfg, int32 Wave, bool bSolo, FBSGameRng& Rng);
	/** F2 : part des PV max sacrifiée au pacte n° PactsDone + 1. Exemple : 10 %, 20 %, puis 30 % au plus. */
	BESTSLAYER_API float PactCost(int32 PactsDone, const FBSEventDef& Altar);
	/** Les PV max après sacrifice restent-ils au moins à health_floor × PV max de base ? */
	BESTSLAYER_API bool PactAllowed(float CurrentMax, float BaseMax, float Cost, const FBSEventDef& Altar);
	/** « event:<id> » ou « event:<id>:<n> ». */
	BESTSLAYER_API FString Source(const FString& Id, int32 Index = -1);
	/** F1 : prix = base de la rareté × (1 − remise), arrondi, au moins 1. */
	BESTSLAYER_API int32 MerchantPrice(const FString& Rarity, double Discount, const FBSEventDef& Merchant);
	/** Étal : remise, malédiction et boniment de chaque objet, dans l'ordre fourni. */
	BESTSLAYER_API TArray<FBSMerchantEntry> MerchantStock(const TArray<FBSItemDef>& Items, const FBSEventDef& Merchant, FBSGameRng& Rng);
	/** Or du pillage. Exemple : vague 3 → 32. */
	BESTSLAYER_API int32 ConvoyLootGold(int32 Wave, const FBSEventDef& Convoy);
	BESTSLAYER_API int32 ConvoyEscortGold(int32 Wave, const FBSEventDef& Convoy);
	/** Exemple : vague 3 → 3 embusqués ; vague 18 → 6. */
	BESTSLAYER_API int32 ConvoyAmbushCount(int32 Wave, const FBSEventDef& Convoy);
	/** F3 : exemple : vague 3 → 3 coffres ; vague 10 → 5 ; 8 au plus. */
	BESTSLAYER_API int32 BreachChestCount(int32 Wave, const FBSEventDef& Breach);
	/** Place d'un point d'intérêt : premier essai libre et loin des héros, sinon le premier tiré. */
	BESTSLAYER_API FVector2D PlacePoi(const FBSPoiPlacement& P, const TArray<FBSEventHero>& Heroes, const IBSMatchEventPorts& Ports, FBSGameRng& Rng);
	/** Place Index sur Count dans un anneau autour de Center, réparti en secteurs, sol libre si possible. */
	BESTSLAYER_API FVector2D PlaceInRing(const FVector2D& Center, int32 Index, int32 Count, double RingMin, double RingMax,
		int32 Attempts, const IBSMatchEventPorts& Ports, FBSGameRng& Rng);
}

/** Coffre de la Faille Instable, ramassé au contact. */
struct BESTSLAYER_API FBSBreachChest
{
	int32 Id = 0;
	FVector2D Pos = FVector2D(0.0, 0.0);
};

/** Fait à montrer (bannière, son, étal) : lu par la présentation. */
struct BESTSLAYER_API FBSEventNotice
{
	/** started, ended, pact, merchant, bought, looted, escorted, opened, chest, rift_open, rift_accepted, rift_wave, rift_reward. */
	FString What;
	FString Id;
	FString Label;
	FString Sub;
	/** Motif de fin (« boss », « expired », « looted »…). */
	FString Why;
	int32 Slot = 0;
	int32 Gold = 0;
};

/** Pactes conclus par un joueur pendant la partie. */
struct BESTSLAYER_API FBSPactCount
{
	int32 Slot = 0;
	int32 Count = 0;
};

/** Directeur des événements : une fenêtre à la fois, conduite par la partie. */
class BESTSLAYER_API FBSEventDirector
{
public:
	void Setup(const FBSEventsConfig& InConfig, const FString& InMode, bool bInSolo, FBSRngStreams* InRng, IBSMatchEventPorts* InPorts);

	/** Fin de vague : ouvre peut-être un événement ; renvoie son identifiant (vide sinon). */
	FString OnWaveCleared(int32 Wave, bool bBossNext, const TArray<FBSEventHero>& Heroes);
	/** Démarre l'événement Id (tirage déjà fait, ou test). */
	bool StartEvent(const FString& Id, int32 Wave, const TArray<FBSEventHero>& Heroes);
	/** Retire l'événement en cours. */
	void Clear(const FString& Why);
	void Tick(float Dt, const TArray<FBSEventHero>& Heroes);

	/**
	 * [Interagir] au contact du point d'intérêt : pacte, étal, pillage ou ouverture, selon l'événement. Renvoie le motif
	 * d'un refus, vide si c'est fait. Le contact lui-même est vérifié par le moteur.
	 */
	FString Interact(const FBSEventHero& Hero);
	/** Achat dans l'étal de ce joueur ; motif d'un refus, vide si acheté. */
	FString Buy(const FBSEventHero& Hero, int32 Index);
	/** Coffre touché : gains crédités (vide si refusé). */
	TArray<FBSResourceAmount> OpenChest(int32 ChestId, const FBSEventHero& Hero);
	/** Invite au contact, sans la touche (« −10 % PV max : objet épique ») ; vide si rien à faire. */
	FString Prompt(const FBSEventHero& Hero) const;
	/** L'invite propose une action : faux pour une simple information (PV max trop bas, coffres restants). */
	bool PromptActs(const FBSEventHero& Hero) const;

	bool IsActive() const { return Def.Type != EBSMatchEventType::None; }
	const FBSEventDef& Active() const { return Def; }
	/** Événements de la partie (events.json), pour charger leurs modèles avant qu'ils apparaissent. */
	const FBSEventsConfig& GetConfig() const { return Config; }
	bool HasPoi() const { return IsActive() && Def.Type != EBSMatchEventType::Anomaly; }
	FVector2D PoiPos() const { return Poi; }
	/** Destination du convoi. */
	FVector2D ConvoyTarget() const { return ConvoyTo; }
	/** Part du trajet du convoi déjà faite ; −1 sans convoi. */
	float EscortShare() const { return Def.Type == EBSMatchEventType::Convoy ? FMath::Clamp(ConvoyProgress / FMath::Max(Def.EscortDistance, 0.001f), 0.f, 1.f) : -1.f; }
	/** Le convoi avance : quelqu'un reste assez près. */
	bool IsEscorted() const { return bEscortNear; }
	float TimeLeft() const { return Left; }
	bool IsBreachOpen() const { return bBreachOpen; }
	const TArray<FBSBreachChest>& Chests() const { return BreachChests; }
	const FBSMerchantStall* StallOf(int32 Slot) const;
	int32 PactsOf(int32 Slot) const;
	/** Pactes conclus par joueur : seuls gardés à la suspension. */
	const TArray<FBSPactCount>& Pacts() const { return PactCounts; }
	/** Reprise : repose les modificateurs des pactes déjà conclus. */
	void RestorePacts(const TArray<FBSPactCount>& Saved);

	TArray<FBSEventNotice> TakeNotices();

private:
	FString Pact(const FBSEventHero& Hero);
	FString Loot(const FBSEventHero& Hero);
	FString OpenBreach(const FBSEventHero& Hero);
	void ApplyPact(int32 Slot, int32 Index);
	/** Avance le convoi ; vrai s'il vient d'arriver (et de payer). */
	bool AdvanceConvoy(float Dt, const TArray<FBSEventHero>& Heroes);
	void ApplyAnomaly(const TArray<FBSEventHero>& Heroes);
	FBSEventNotice& Notify(const FString& What);

	FBSEventsConfig Config;
	FString Mode;
	bool bSolo = true;
	FBSRngStreams* Rng = nullptr;
	IBSMatchEventPorts* Ports = nullptr;

	FBSEventDef Def;
	float Left = 0.f;
	int32 EventWave = 0;
	FVector2D Poi = FVector2D(0.0, 0.0);
	FVector2D ConvoyFrom = FVector2D(0.0, 0.0);
	FVector2D ConvoyTo = FVector2D(0.0, 0.0);
	float ConvoyProgress = 0.f;
	bool bEscortNear = false;
	bool bBreachOpen = false;
	int32 NextChestId = 1;
	TArray<FBSBreachChest> BreachChests;
	TArray<FBSMerchantStall> Stalls;
	TArray<int32> AnomalySlots;
	TArray<FBSPactCount> PactCounts;
	TArray<FBSEventNotice> Notices;
};

/** Réglages de la Faille (`arena_waves.json > rift`). */
struct BESTSLAYER_API FBSRiftConfig
{
	TArray<FString> Modes;
	int32 FromWave = 0;
	double OpenChance = 0.0;
	int32 Pity = 0;
	int32 MaxPerMatch = 0;
	float DecisionTime = 0.f;
	float BudgetMult = 1.f;
	float HealthMult = 1.f;
	float DamageMult = 1.f;
	float EliteBonus = 0.f;
	TArray<FBSResourceAmount> Reward;
	FString RewardMinRarity;
	FString Label;
	FString Sub;
	FString WaveLabel;
	FString WaveSub;

	bool Load(const FBSFlatJson& ArenaWaves, TArray<FString>& OutErrors);
};

/** Compteurs gardés à la suspension. */
struct BESTSLAYER_API FBSRiftCounters
{
	int32 Opened = 0;
	/** Pauses éligibles de suite sans Faille. */
	int32 Dry = 0;
	int32 LastWave = -10;
};

namespace BSRiftRules
{
	BESTSLAYER_API bool Eligible(const FBSRiftConfig& Cfg, const FString& Mode, int32 Wave, bool bBossNext, bool bBusy, const FBSRiftCounters& State);
	/** R-F1 : tirage ; garantie après Pity pauses éligibles sans Faille. Le flux n'avance que si la pause est éligible. */
	BESTSLAYER_API bool ShouldOpen(const FBSRiftConfig& Cfg, const FString& Mode, int32 Wave, bool bBossNext, bool bBusy,
		FBSRiftCounters& State, FBSGameRng& Rng);
}

/**
 * La Faille : pause → portail (12 s au moins pour décider) → [Interagir] l'accepte → la vague suivante est renforcée →
 * or, poussière et offre rare ou mieux à chaque héros vivant.
 */
class BESTSLAYER_API FBSRiftDirector
{
public:
	void Setup(const FBSRiftConfig& InConfig, const FBSPoiPlacement& InPlacement, const FString& InMode, FBSRngStreams* InRng, IBSMatchEventPorts* InPorts);

	/** Mutateur : chance d'ouverture et nombre par partie ; 0 garde ceux des données. */
	void Tune(double Chance, int32 Most)
	{
		if (Chance > 0.0) { Config.OpenChance = Chance; }
		if (Most > 0) { Config.MaxPerMatch = Most; }
	}

	/** Début de pause ; bBusy : un point d'intérêt d'événement est déjà posé. Vrai si un portail s'ouvre. */
	bool OnBreakStarted(int32 Wave, bool bBossNext, bool bBusy, const TArray<FBSEventHero>& Heroes);
	/** Un héros entre : motif d'un refus, vide si la Faille est acceptée. */
	FString Interact(const FBSEventHero& Hero);
	/** Début de vague : vrai si c'est une vague de Faille. */
	bool OnWaveStarting();
	/** Fin de vague : récompense les héros vivants si c'était une vague de Faille ; renvoie le nombre de payés. */
	int32 OnWaveCleared(const TArray<FBSEventHero>& Heroes);
	/** Boss ou fin de partie : tout est retiré. */
	void Clear();

	bool IsPortalOpen() const { return bPortal && !bAccepted; }
	bool IsAccepted() const { return bAccepted; }
	bool IsWaveActive() const { return bWaveActive; }
	FVector2D PortalPos() const { return Portal; }
	/** Durée de la pause : au moins decision_time tant que le portail attend. */
	float BreakTime(float Base) const { return IsPortalOpen() ? FMath::Max(Base, Config.DecisionTime) : Base; }
	const FBSRiftConfig& GetConfig() const { return Config; }
	FString Prompt() const;

	const FBSRiftCounters& Counters() const { return State; }
	void RestoreCounters(const FBSRiftCounters& Saved) { State = Saved; }

	TArray<FBSEventNotice> TakeNotices();

private:
	FBSRiftConfig Config;
	FBSPoiPlacement Placement;
	FString Mode;
	FBSRngStreams* Rng = nullptr;
	IBSMatchEventPorts* Ports = nullptr;
	FBSRiftCounters State;
	bool bPortal = false;
	bool bAccepted = false;
	bool bWaveActive = false;
	FVector2D Portal = FVector2D(0.0, 0.0);
	TArray<FBSEventNotice> Notices;
};
