#pragma once

#include "CoreMinimal.h"
#include "Match/BSMatchEvents.h"
#include "Match/BSMatchRules.h"
#include "Match/BSMatchState.h"
#include "Match/BSMatchTwist.h"
#include "Progression/BSGameRng.h"
#include "Waves/BSWaveFlow.h"

struct FBSRunSave;

/**
 * Une partie complète en logique pure : l'état (FBSMatchState), les vagues (FBSWaveFlow, dossier Waves/), les événements,
 * la Faille et le choix des boss, joués dans l'ordre du jeu Godot (match_server.gd, wave_manager.gd). Le moteur
 * (ABSMatchDirector) relève le monde, appelle Tick une fois par 1/60 s, puis joue ce que la partie produit.
 *
 * Ordre d'un pas : horloge, vies et limite de temps → vagues → suites des vagues (récompenses, événement, Faille, boss) →
 * événement en cours. Même graine et mêmes faits du monde : même partie.
 *
 *   FBSMatchRun Run;
 *   Run.Begin(Setup, Host, Errors);
 *   Run.Tick(World);
 *   for (const FBSWaveEvent& E : Run.TakeWaveEvents()) { … }
 *   for (const FBSMatchBossOrder& B : Run.TakeBossOrders()) { … }
 */

/** Ce que la partie choisit au lancement. */
struct BESTSLAYER_API FBSMatchChoice
{
	/** Vides : valeurs par défaut des données. */
	FString Mode;
	FString Difficulty;
	/** Carte : « fonderie », « radome »… */
	FString Map;
	/** Boss final imposé (« -BSBoss= ») ; vide : celui du mode. */
	FString FinalBoss;
	EBSTeamMode Team = EBSTeamMode::Solo;
	uint64 Seed = 1;
	/** Ennemis que le jeu sait faire apparaître. */
	TArray<FString> EnemyTypes;
};

/** Fichiers de données aplatis d'une partie. */
struct BESTSLAYER_API FBSMatchFiles
{
	FBSFlatJson ArenaWaves;
	FBSFlatJson ArenaMaps;
	FBSFlatJson Enemies;
	FBSFlatJson Events;
	FBSFlatJson Bosses;
};

/** Économie et héros, vus par la partie. Les événements passent par la même interface. */
class BESTSLAYER_API IBSMatchHost
{
public:
	virtual ~IBSMatchHost() = default;

	virtual void Grant(int32 Slot, const TArray<FBSResourceAmount>& Gains) = 0;
	virtual FString SpendRefusal(int32 Slot, const TArray<FBSResourceAmount>& Costs) const = 0;
	virtual bool Spend(int32 Slot, const TArray<FBSResourceAmount>& Costs) = 0;
	virtual bool MaxHealthOf(int32 Slot, float& OutCurrent, float& OutBase) const = 0;
	virtual bool AddModifier(int32 Slot, const FString& Stat, const FString& Layer, float Value, const FString& Source) = 0;
	virtual void RemoveModifiers(int32 Slot, const FString& Source) = 0;
	/** Offre d'objets d'au moins MinRarity (vide : tirage normal). */
	virtual void OpenRewardOffer(int32 Slot, const FString& MinRarity) = 0;
	virtual TArray<FBSItemDef> DrawMerchantItems(int32 Slot, const FString& MinRarity, int32 Count, FBSGameRng& Rng) = 0;
	/** Faux si le joueur ne peut plus porter cet objet (maximum atteint). */
	virtual bool GiveItem(int32 Slot, const FBSItemDef& Item) = 0;
	virtual TArray<FBSResourceAmount> RollChest(int32 Wave, int32 Slot) = 0;
	/** Fin de vague du mode « tranche » : prime des vagues courtes (`currencies.json > sources.short_wave`). */
	virtual void RewardWave(int32 Wave) = 0;
	/** Butin d'un boss de mi-parcours ; l'offre épique passe par OpenRewardOffer. */
	virtual void RewardMidBoss(int32 Wave) = 0;
	/** Chaque joueur présent vient de recevoir l'offre d'un boss vaincu (jamais celle d'un autel, d'un convoi ou d'une Faille). */
	virtual void NoteBossReward(const FString& MinRarity) {}
	/** Vague finie ou boss vaincu : le butin au sol vient aux héros. */
	virtual void CollectLoot() = 0;
};

/** État du monde pour un pas. */
struct BESTSLAYER_API FBSMatchWorldInput
{
	TArray<FBSMatchHero> Heroes;
	/** Regard au sol de chaque héros de Heroes (même ordre) ; facultatif. */
	TArray<FVector2D> Facings;
	/** Ennemis vivants, boss compris ; ennemis de la vague en cours. */
	int32 AliveTotal = 0;
	int32 AliveInWave = 0;
	TArray<FVector2D> Hazards;
	/** Un joueur a une offre, la forge ou l'étal ouvert. */
	bool bPlayersBusy = false;
	/** Doit vivre jusqu'au pas suivant : les interactions s'en servent entre deux pas. */
	const IBSWaveGround* Ground = nullptr;
	double XpTier = 1.0;
};

/** Boss à faire apparaître. */
struct BESTSLAYER_API FBSMatchBossOrder
{
	FString Id;
	bool bFinal = false;
	/** PV voulus (créneau de mi-parcours) ; 0 : PV propres du boss. */
	float Health = 0.f;
	/** Multiplie ses PV, ceux du créneau comme les siens (mutateur Double Boss). */
	float HealthMult = 1.f;
	/** Jumeau d'un combat à plusieurs boss : il entre avec le premier, mais sans la porte ni la caméra. */
	bool bTwin = false;
	float DamageMult = 1.f;
	/** Difficulté : patience au contact et enchaînements (BSBossRiposte). */
	float PatienceMult = 1.f;
	float RiposteCooldownMult = 1.f;
	float RecoverMult = 1.f;
	float HitCapShare = 0.f;
	bool bChains = false;
	/** XP × cette valeur : rang du boss de mi-parcours (1, 2…), 1 pour le boss final. */
	int32 XpScale = 1;
	/** Point au sol (repère Godot, m), si le boss n'arrive pas par une porte. */
	FVector2D At = FVector2D(0.0, 0.0);
	int32 AISeed = 0;
};

class BESTSLAYER_API FBSMatchRun : private IBSMatchEventPorts
{
public:
	static constexpr double StepSeconds = 1.0 / 60.0;
	/** Contact d'un point d'intérêt ou d'un portail (event_poi.gd), et d'un coffre (breach_chest.gd), en mètres. */
	static constexpr double PoiRadius = 2.2;
	static constexpr double ChestRadius = 1.1;
	/** Emplacement du joueur d'une partie solo. */
	static constexpr int32 SoloSlot = 1;

	FBSMatchRun() = default;
	// Les directeurs gardent l'adresse des flux et de la partie
	FBSMatchRun(const FBSMatchRun&) = delete;
	FBSMatchRun& operator=(const FBSMatchRun&) = delete;

	/** Lance une partie ; faux (erreurs nommées) si une donnée manque : la partie ne démarre pas à moitié réglée. */
	bool Begin(const FBSMatchFiles& Files, const FBSMatchChoice& InChoice, IBSMatchHost& InHost, TArray<FString>& OutErrors);
	/**
	 * Suspension possible (wave_manager.gd > can_suspend) : solo, entre deux vagues, aucun boss, héros debout. Un
	 * événement ou une Faille en cours ne la bloque pas, mais n'est pas gardé.
	 */
	bool CanSuspend() const { return SuspendBar() == EBSSuspendBar::None; }
	/** Ce qui l'empêche ; l'hôte y ajoute ce qu'il est seul à voir (héros à terre, cartes à l'écran). */
	EBSSuspendBar SuspendBar() const;
	/** Part de la partie : graine, réglages, flux, vagues, compteurs, pactes, Faille. */
	void FillSave(FBSRunSave& Out) const;
	/**
	 * Reprise, juste après un Begin fait avec les mêmes réglages : pause qui suivait la vague, tirages suivants
	 * identiques. Repose les pactes par l'hôte : le héros doit déjà avoir ses stats.
	 */
	void Resume(const FBSRunSave& Save);
	/** Vitesse de jeu du moment ; la plus lente marque le record de temps. */
	void NotePace(double Now) { SlowestPace = FMath::Clamp(Now, 0.1, SlowestPace); }
	double GetSlowestPace() const { return SlowestPace; }
	bool IsStarted() const { return Host != nullptr; }
	/** Mutateur Double Boss (`mutators.json > hooks`) : boss par combat, et part des PV de chacun. À poser après Begin. */
	void SetBossRules(int32 Count, float HealthMult);
	/** Mutateurs qui touchent vagues, boss et vies : juste après Begin, avant une reprise et le premier pas. */
	void SetTwist(const FBSMatchTwist& InTwist);
	const FBSMatchTwist& GetTwist() const { return Twist; }
	/** « Ton bourreau » : après SetTwist, qui relance les vagues, et avant Resume, qui rend celui de la sauvegarde. */
	void SetNemesis(const FBSNemesisPlan& Plan) { Flow.SetNemesis(Plan); }
	/** Il est tué ; faux si c'était déjà fait. */
	bool AvengeNemesis() { return Flow.AvengeNemesis(); }
	/** Boss de mi-parcours déjà venus. */
	const TArray<FString>& GetUsedMidBosses() const { return UsedMidBosses; }
	/** Boss encore debout dans le combat en cours. */
	int32 GetBossesUp() const { return BossesUp; }

	/** Avance d'un pas de 1/60 s. */
	void Tick(const FBSMatchWorldInput& World);

	// --- Faits du monde ---------------------------------------------------------------------------------------------
	void NoteHeroDied(int32 Slot, const FVector2D& Pos);
	void NoteHeroHurt(int32 Slot, int32 Damage, bool bSoft) { State.NoteHeroHurt(Slot, Damage, bSoft); }
	void NoteDamageDealt(int32 Slot, int32 Damage) { State.NoteDamageDealt(Slot, Damage); }
	void NoteEnemyKilled(int32 Slot) { State.NoteKill(Slot); }
	/**
	 * Un boss est vaincu. Le dernier debout : victoire (final), ou butin, offre épique à chaque héros, puis pause. S'il en
	 * reste (Double Boss), une simple élimination et le combat continue.
	 */
	void NoteBossKilled(int32 Slot);
	/** Le boss demandé n'existe pas : défaite « boss_missing » (final) ; à mi-parcours, la partie continue. Sans effet s'il en reste un autre. */
	void NoteBossMissing();
	void NoteBossPhase() { State.LockRevives(); }
	/** Renfort demandé par le boss, placé et annoncé par les vagues. */
	void AddBossAdd(const FString& TypeId, const FVector2D& Point);
	/** Épreuve « La relève » : un ennemi abattu pendant une vague (jamais un Élite) est remplacé une fois sur N, là où il est tombé. */
	void Relay(const FString& TypeId, const FVector2D& Point);
	/** Épreuve « Derniers mots » : vrai si l'ennemi abattu à l'instant (jamais un Élite) doit laisser un éclat ; un sur N. */
	bool LastWord();
	/** Épreuve « Garde rapprochée » : des Élites sortent de part et d'autre du boss ; bPhase : il en rappelle en changeant de phase. */
	void CallGuard(const FVector2D& BossAt, bool bPhase);
	void SetOfferOpen(bool bOpen) { State.SetOfferOpen(bOpen); }
	void Abandon();
	/**
	 * Ennemis sortis de l'arène depuis trop longtemps : ceux à replacer, avec leur nouveau point (FBSWaveFlow). À appeler
	 * avant Tick, une fois par pas, avec tous les ennemis vivants hors boss.
	 */
	TArray<FBSWaveTracked> RecoverEscaped(double Dt, const TArray<FBSWaveTracked>& Enemies) { return Flow.RecoverEscaped(Dt, Enemies, Input); }

	// --- Interactions -----------------------------------------------------------------------------------------------
	/** [Interagir] : point d'intérêt ou portail au contact du héros. Motif d'un refus, vide si c'est fait. */
	FString Interact(int32 Slot);
	/** Invite à montrer à ce héros, vide hors de portée. */
	FString Prompt(int32 Slot) const;
	/** L'invite du moment attend [Interagir] ; faux si elle ne fait qu'informer. */
	bool PromptActs(int32 Slot) const;
	/** [Interagir] sert ici même : une invite est affichée et elle attend la touche. Faux : la touche appelle le Forgeron. */
	bool IsInteractTaken(int32 Slot) const;
	FString BuyFromMerchant(int32 Slot, int32 Index);

	// --- Sorties, dans l'ordre --------------------------------------------------------------------------------------
	TArray<FBSMatchEvent> TakeMatchEvents() { return State.TakeEvents(); }
	TArray<FBSWaveEvent> TakeWaveEvents();
	TArray<FBSMatchBossOrder> TakeBossOrders();
	/** Bannières et sons des événements et de la Faille. */
	TArray<FBSEventNotice> TakeNotices();

	// --- Lecture ----------------------------------------------------------------------------------------------------
	const FBSMatchState& GetState() const { return State; }
	const FBSWaveFlow& GetFlow() const { return Flow; }
	/** Avancée de la partie en minutes : l’horloge, ou le numéro de vague pour qui va vite (E2, modes.<m>.wave_minutes). */
	double ProgressMinutes() const { return BSMatchRules::ProgressMinutes(State.PaceClock(), Flow.GetWave(), State.GetConfig().Mode); }
	const FBSEventDirector& GetEvents() const { return Events; }
	const FBSRiftDirector& GetRift() const { return Rift; }
	const FBSMatchChoice& GetChoice() const { return Choice; }
	FBSRngStreams& GetRng() { return Rng; }
	/** Boss final de la partie, connu dès le lancement. */
	const FString& GetFinalBoss() const { return FinalBoss; }
	/** Points de réapparition et point sûr (indice de Candidates, −1 sans candidat). */
	FVector2D SafePoint(int32 Slot, const TArray<FVector2D>& Enemies, const TArray<FVector2D>& Hazards, const IBSWaveGround* Ground) const;

private:
	// IBSMatchEventPorts : les événements parlent à la partie, qui relaie à l'hôte ou aux vagues
	virtual bool IsFree(const FVector2D& Pos) const override;
	virtual void Grant(int32 Slot, const TArray<FBSResourceAmount>& Gains) override { Host->Grant(Slot, Gains); }
	virtual FString SpendRefusal(int32 Slot, const TArray<FBSResourceAmount>& Costs) const override { return Host->SpendRefusal(Slot, Costs); }
	virtual bool Spend(int32 Slot, const TArray<FBSResourceAmount>& Costs) override { return Host->Spend(Slot, Costs); }
	virtual bool MaxHealthOf(int32 Slot, float& OutCurrent, float& OutBase) const override { return Host->MaxHealthOf(Slot, OutCurrent, OutBase); }
	virtual bool AddModifier(int32 Slot, const FString& Stat, const FString& Layer, float Value, const FString& Source) override
	{
		return Host->AddModifier(Slot, Stat, Layer, Value, Source);
	}
	virtual void RemoveModifiers(int32 Slot, const FString& Source) override { Host->RemoveModifiers(Slot, Source); }
	virtual void OpenRewardOffer(int32 Slot, const FString& MinRarity) override { Host->OpenRewardOffer(Slot, MinRarity); }
	virtual TArray<FBSItemDef> DrawMerchantItems(int32 Slot, const FString& MinRarity, int32 Count, FBSGameRng& InRng) override
	{
		return Host->DrawMerchantItems(Slot, MinRarity, Count, InRng);
	}
	virtual bool GiveItem(int32 Slot, const FBSItemDef& Item) override { return Host->GiveItem(Slot, Item); }
	virtual TArray<FBSAmbushEntry> ComposeDanger(int32 Wave, float BudgetMult, FBSGameRng& InRng) override;
	virtual TArray<FBSResourceAmount> RollChest(int32 Wave, int32 Slot) override { return Host->RollChest(Wave, Slot); }
	virtual void SpawnAmbush(const TArray<FBSAmbushEntry>& Entries, const TArray<FVector2D>& Positions) override;

	void FillWaveInput(const FBSMatchWorldInput& World);
	/** Suites des événements de vague à partir de From : récompenses, événement, Faille, boss, phase de la partie. */
	void FollowWaves(int32 From);
	void OrderBoss(bool bFinal, int32 MidIndex);
	/** Partie finie : événement, Faille et apparitions s'arrêtent. */
	void Finish();
	const FBSEventHero* FindHero(int32 Slot) const;
	static bool Touches(const FVector2D& A, const FVector2D& B, double Radius) { return (A - B).Size() <= Radius; }

	IBSMatchHost* Host = nullptr;
	FBSMatchChoice Choice;
	FBSMatchState State;
	FBSWaveFlow Flow;
	FBSRngStreams Rng;
	FBSEventDirector Events;
	FBSRiftDirector Rift;
	TArray<FString> BossIds;
	TArray<FString> UsedMidBosses;
	FString FinalBoss;
	bool bFinalBossUp = false;
	int32 BossCount = 1;
	float BossHealthMult = 1.f;
	FBSMatchTwist Twist;
	double SlowestPace = 1.0;
	/** Ennemis abattus depuis la dernière relève. */
	int32 RelayCount = 0;
	/** Ennemis abattus depuis le dernier éclat. */
	int32 WordCount = 0;
	int32 BossesUp = 0;
	bool bFinished = false;

	/** Dernier relevé : sert aux interactions entre deux pas. */
	FBSWaveInput Input;
	TArray<FBSEventHero> Heroes;
	TArray<FBSWaveEvent> WaveEvents;
	TArray<FBSMatchBossOrder> BossOrders;
	TArray<FBSEventNotice> Notices;
};
