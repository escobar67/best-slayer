#pragma once

#include "CoreMinimal.h"
#include "Waves/BSWaveCompose.h"
#include "Waves/BSWavePlacer.h"
#include "Waves/BSWavePortals.h"
#include "Waves/BSWaveSchedule.h"
#include "Waves/BSWaveTables.h"

class FBSGameRng;

/**
 * Déroulé des vagues complètes en logique pure (wave_manager.gd) : préparation, vagues, pauses, moments des boss, portes,
 * groupes annoncés puis sortis, embuscades, renforts de boss, ennemis sortis de l'arène, reprise d'une partie.
 *
 * Le directeur de partie (fil Match) tient l'horloge, les vies, la Faille, l'identité des boss, la victoire et la défaite.
 * À chaque pas fixe (1/60 s), il remplit FBSWaveInput, appelle Step, puis joue les FBSWaveEvent dans l'ordre.
 *
 *   FBSWaveFlow Flow;
 *   Flow.Begin(Tables);
 *   Flow.Step(Dt, Input, Events);
 *   for (const FBSWaveEvent& E : Events) { switch (E.Type) … }
 *
 * Unités : mètres et secondes, points au sol en repère Godot (BSWaveTables.h) ; BSWaveWorld convertit et fait apparaître.
 */

enum class EBSWaveStage : uint8
{
	Prep,
	Wave,
	Break,
	Boss,
	/** Partie finie : plus rien ne sort. */
	Over
};

/** État du monde pour un pas. */
struct BESTSLAYER_API FBSWaveInput
{
	/** Horloge de rythme de la partie (s) : ne pas l'avancer pendant un pas où Flow.HoldsPaceClock() est vrai. */
	double PaceSeconds = 0.0;
	/** Avancée de la partie (min) pour la taille de la foule ; négatif : PaceSeconds. */
	double CrowdMinutes = -1.0;
	/** Héros vivants (points au sol). Aucun : les apparitions attendent. */
	TArray<FVector2D> LivingHeroes;
	/** Direction du regard de chaque héros vivant (même ordre) ; facultatif, sert à PickBossPoint. */
	TArray<FVector2D> HeroFacings;
	/** Héros de la partie, vivants ou non (coop : 1 à 4). */
	int32 HeroCount = 1;
	/** Vrai en coop : pause plus longue qui attend les joueurs occupés. Faux en solo. */
	bool bCoop = false;
	/** Coop : un joueur vivant a une offre, la forge ou l'étal ouvert. */
	bool bPlayersBusy = false;
	/** Tous les ennemis vivants, boss et renforts compris. */
	int32 AliveTotal = 0;
	/** Ennemis vivants dont HoldsWave est la vague en cours. */
	int32 AliveInWave = 0;
	/** Zones dangereuses au sol (étiquette « Hazard ») : rien n'y apparaît. */
	TArray<FVector2D> Hazards;
	/** Pause d'au moins cette durée (s) : Faille qui attend une décision (Tables.Rift.DecisionTime). 0 : aucune. */
	double MinBreakSeconds = 0.0;
	/** Le héros a accepté la Faille : lu au début de la vague, qui devient une vague de Faille. */
	bool bRiftAccepted = false;
	/** Palier de valeur de l'XP selon le temps (fil Progression) ; 1 par défaut. */
	double XpTier = 1.0;
	/** Sol de l'arène et flux de hasard « waves » et « spawns » : obligatoires. */
	const IBSWaveGround* Ground = nullptr;
	FBSGameRng* WavesRng = nullptr;
	FBSGameRng* SpawnsRng = nullptr;
};

/** Un ennemi annoncé, puis sorti. */
struct BESTSLAYER_API FBSWaveOrder
{
	FBSWaveEntry Entry;
	/** Point au sol (repère Godot, m). */
	FVector2D At = FVector2D::ZeroVector;
	/** Vague en cours à la sortie (statistiques). */
	int32 Wave = 0;
	/** Vague que cet ennemi retient ; 0 pour un renfort de boss. */
	int32 HoldsWave = 0;
	bool bAmbush = false;
	bool bBossAdd = false;
	/** Posés à la sortie : montée des vagues, difficulté, coop et Faille. Le bonus d'Élite s'ajoute dans BSEliteRules. */
	double HealthScale = 1.0;
	double DamageScale = 1.0;
	/** Valeur des gemmes : palier de temps / M(N). */
	double XpScale = 1.0;
	/** Part d'XP et de butin (BSWaveCompose::CrowdShare) : plus d'ennemis par vague, même gain par vague. 1 pour une Élite ou un renfort de boss. */
	double Share = 1.0;
	/** Graine d'IA, tirée de la graine de la partie sans décaler les flux. */
	int32 AISeed = 0;
};

enum class EBSWaveEventType : uint8
{
	/** Stage a changé (Stage, Wave). */
	StageChanged,
	/** Portes de la vague qui vient (GateIds, Points) : lueur et son, si bWithSound. */
	GatesAnnounced,
	/** Les portes s'ouvrent (GateIds, Points) ; bRift : en violet. */
	GatesOpened,
	GatesClosed,
	/** La vague commence (Wave, Special ou bRift pour la bannière). */
	WaveStarted,
	/** La vague est finie (Wave) ; bBossNext : un boss vient après la pause (pas de Faille ni d'événement). */
	WaveEnded,
	/** Groupe annoncé (GroupId, Orders, MarkerSeconds) : marques au sol ; bWithSound : son du groupe à Points[0]. */
	GroupAnnounced,
	/** Le groupe sort (GroupId, Orders) : faire apparaître chaque ennemi. */
	GroupArrived,
	/** Annonces annulées (GroupIds) : éteindre leurs marques. */
	GroupsCancelled,
	/** Lancer le boss de mi-parcours BossIndex (0, 1…). */
	StartMidBoss,
	StartFinalBoss,
	/** Portails tournants (GateIds, Points) : lueur, ouverture, fermeture. */
	PortalsWarn,
	PortalsOpened,
	PortalsClosed
};

struct BESTSLAYER_API FBSWaveEvent
{
	EBSWaveEventType Type = EBSWaveEventType::StageChanged;
	EBSWaveStage Stage = EBSWaveStage::Prep;
	int32 Wave = 0;
	int32 BossIndex = 0;
	int32 GroupId = 0;
	bool bBossNext = false;
	bool bRift = false;
	bool bBossAdd = false;
	bool bWithSound = false;
	double MarkerSeconds = 0.0;
	/** Identifiant de la vague spéciale (Tables.FindSpecial donne le texte de la bannière). */
	FString Special;
	TArray<int32> GateIds;
	TArray<int32> GroupIds;
	TArray<FVector2D> Points;
	TArray<FBSWaveOrder> Orders;
};

/** Ce qu'il faut garder pour reprendre une partie (avec l'état des flux de hasard). */
struct BESTSLAYER_API FBSWaveSave
{
	int32 Wave = 0;
	int32 MidIndex = 0;
	bool bFinalStarted = false;
	bool bAfterBoss = false;
	FBSSpecialStreak Streak;
	int32 AnchorCursor = 0;
	/** Numéro du prochain groupe : le caractère de chaque ennemi (AISeed) en dépend. */
	int32 NextGroup = 1;
	TArray<int32> PreviousGates;
	TArray<int32> NextGates;
};

/** Ennemi suivi par RecoverEscaped. */
struct BESTSLAYER_API FBSWaveTracked
{
	/** Identifiant stable de l'ennemi (choisi par l'appelant). */
	int32 Id = 0;
	FVector2D At = FVector2D::ZeroVector;
};

class BESTSLAYER_API FBSWaveFlow
{
public:
	/** Nouvelle partie : phase de préparation, vague 0. */
	void Begin(const FBSWaveTables& InTables);
	/** Reprise : préparation si aucune vague n'a commencé, sinon la pause qui suit la vague sauvegardée. */
	void Restore(const FBSWaveTables& InTables, const FBSWaveSave& Save);
	FBSWaveSave MakeSave() const;

	/** Avance de Dt s (pas fixe de 1/60 s) ; les événements sont ajoutés à la fin de Out. Sans effet sans flux ni sol. */
	void Step(double Dt, const FBSWaveInput& In, TArray<FBSWaveEvent>& Out);

	/** Le boss lancé est vaincu. Mi-parcours : pause, puis une vague jamais spéciale. Final : plus rien ne sort. */
	void NotifyBossDefeated(TArray<FBSWaveEvent>& Out);
	/** Partie finie (défaite, abandon, temps écoulé) : annule tout ce qui était annoncé. */
	void NotifyMatchOver(TArray<FBSWaveEvent>& Out);

	/** Embuscade : annoncée tout de suite, sort quelle que soit la phase. Elle retient la vague en cours, et la fin de
	 * cette vague l'annule si elle n'est pas encore sortie. Points = un par ennemi. */
	void AddAmbush(const TArray<FBSWaveEntry>& Entries, const TArray<FVector2D>& Points, const FBSWaveInput& In, TArray<FBSWaveEvent>& Out);
	/** Renfort appelé par le boss, écarté des héros ; ignoré hors du combat de boss. */
	void AddBossAdd(const FString& TypeId, const FVector2D& Point, const FBSWaveInput& In, TArray<FBSWaveEvent>& Out);
	/**
	 * Un ennemi de plus pendant une vague (elle ne finit pas sans lui) ou un boss (renfort) : annoncé au sol comme les autres,
	 * jamais collé à un héros.
	 */
	void AddExtra(const FBSWaveEntry& Entry, const FVector2D& Point, const FBSWaveInput& In, TArray<FBSWaveEvent>& Out);
	/** Point d'arrivée d'un boss sans porte à lui ; le boss final arrive devant le héros. Consomme « spawns » comme Godot. */
	FVector2D PickBossPoint(bool bFinalBoss, const FBSWaveInput& In);

	/**
	 * Ennemis hors de l'arène depuis escape_delay s (vague bloquée sinon) : renvoie ceux à replacer, avec leur nouveau
	 * point. À appeler avant Step avec tous les ennemis vivants ; remettre leur vitesse à zéro.
	 */
	TArray<FBSWaveTracked> RecoverEscaped(double Dt, const TArray<FBSWaveTracked>& Enemies, const FBSWaveInput& In);

	const FBSWaveTables& GetTables() const { return Tables; }
	EBSWaveStage GetStage() const { return Stage; }
	int32 GetWave() const { return Wave; }
	/** Joueurs présents quand la vague en cours a été composée. */
	int32 GetWaveHeroes() const { return WaveHeroes; }
	int32 GetFinalWave() const { return Tables.Mode.FinalWave; }
	const FString& GetSpecial() const { return Special; }
	bool IsRiftWave() const { return bRift; }
	/** Nom de la vague en cours (Faille, vague spéciale) ; vide hors vague ou pour une vague ordinaire. */
	FString GetWaveName(const FString& RiftLabel) const;
	bool IsFinalBoss() const { return bFinalStarted && Stage == EBSWaveStage::Boss; }
	double GetStageSeconds() const { return StageSeconds; }
	/** Secondes avant la fin de la vague ; −1 hors d'une vague, et pendant la dernière, que seul le nettoyage termine. */
	double GetWaveLeft() const;
	/** Secondes avant la vague ou le boss (préparation, pause) : 0 quand la pause attend un joueur ; −1 sinon. */
	double GetCountdown() const;
	/** La pause attend un joueur occupé (coop). */
	bool IsBreakHeld() const { return bBreakHeld; }
	/** Le joueur referme la forge : il lui reste au moins forge_grace s avant la suite. */
	void GiveForgeGrace();
	/** Vrai si le pas qui vient de passer ne compte pas dans l'horloge de rythme (surplus de pause à plusieurs). */
	bool HoldsPaceClock() const { return bHoldsPace; }
	/** Un boss vient après la pause en cours. */
	bool IsBossNext() const;
	/** Pendant une pause : types qui sortent pour la première fois à la vague suivante (« tireur,petard »), ou « elites » ; vide : rien de neuf, ou un boss. Ne tire aucun hasard. */
	FString GetNewcomers() const;
	/** Ennemis encore à annoncer / déjà annoncés. */
	int32 GetQueuedCount() const { return Queue.Num(); }
	int32 GetAnnouncedCount() const;
	/** Portes de la vague en cours, ou annoncées pour la suivante. */
	const TArray<int32>& GetOpenGates() const { return Gates; }
	const TArray<int32>& GetNextGates() const { return NextGates; }

private:
	struct FPending
	{
		int32 Id = 0;
		/** Heure de sortie (horloge du déroulé, s), arrondie au tick comme Godot. */
		double DueClock = 0.0;
		EBSWaveStage DueStage = EBSWaveStage::Wave;
		TArray<FBSWaveOrder> Orders;
		bool bAmbush = false;
	};
	struct FOutside
	{
		int32 Id = 0;
		double Seconds = 0.0;
	};

	bool CheckSchedule(const FBSWaveInput& In, TArray<FBSWaveEvent>& Out);
	void EnterStage(EBSWaveStage NewStage, TArray<FBSWaveEvent>& Out);
	void StartWave(const FBSWaveInput& In, TArray<FBSWaveEvent>& Out);
	void EndWave(TArray<FBSWaveEvent>& Out);
	void StartBoss(bool bFinalBoss, TArray<FBSWaveEvent>& Out);
	void CancelSpawns(TArray<FBSWaveEvent>& Out);
	void PrepareGates(const FBSWaveInput& In, bool bWithSound, TArray<FBSWaveEvent>& Out);
	void OpenGates(const FBSWaveInput& In, TArray<FBSWaveEvent>& Out);
	void CloseGates(TArray<FBSWaveEvent>& Out);
	void AdvancePending(const FBSWaveInput& In, TArray<FBSWaveEvent>& Out);
	void StepSpawning(double Dt, const FBSWaveInput& In, TArray<FBSWaveEvent>& Out);
	bool PickPortalCenter(double Dt, const FBSWaveInput& In, int32 Gate, FVector2D& OutCenter, TArray<FBSWaveEvent>& Out);
	FVector2D PickGateCenter(const FBSWaveInput& In);
	FVector2D PickRingCenter(const FBSWaveInput& In);
	void Announce(TArray<FBSWaveOrder>& Orders, EBSWaveStage DueStage, bool bAmbush, bool bSound, const FVector2D& SoundPoint,
		TArray<FBSWaveEvent>& Out);
	bool ShouldPlayGroupSound(const FVector2D& At);
	void EmitGates(EBSWaveEventType Type, const TArray<int32>& Ids, const TArray<FVector2D>& From, bool bSound, TArray<FBSWaveEvent>& Out) const;
	double BreakSeconds(const FBSWaveInput& In) const;
	/** Pause d'un joueur seul, avant toute décision de Faille : plus longue s'il y a une leçon à lire. */
	double QuietSeconds() const;
	double SoloBreakSeconds(const FBSWaveInput& In) const;
	/** Places sous la limite d'ennemis affichables (max_alive_cap), pour ce qui sort hors de la file : embuscade, renfort. */
	int32 HardRoom(const FBSWaveInput& In) const;
	bool UsesCoopBreak(const FBSWaveInput& In) const { return In.bCoop && Tables.bCoopBreak; }

	FBSWaveTables Tables;
	FBSWavePortals Portals;
	EBSWaveStage Stage = EBSWaveStage::Prep;
	double StageSeconds = 0.0;
	double Clock = 0.0;
	double Countdown = -1.0;
	int32 Wave = 0;
	int32 WaveHeroes = 1;
	FString Special;
	bool bRift = false;
	bool bAfterBoss = false;
	bool bFinalStarted = false;
	bool bBreakHeld = false;
	bool bHoldsPace = false;
	/** Coop : la suite ne part pas avant cet instant de la pause (dernier joueur occupé + forge_grace). */
	double HeldUntil = 0.0;
	/** Longueur de la pause (ou de la préparation) au dernier pas. */
	double RestLength = 0.0;
	/** File vide et presque plus personne : depuis combien de temps. */
	double TailTime = 0.0;
	/** Le premier pas annonce la phase de départ (nouvelle partie ou reprise). */
	bool bStageToAnnounce = false;
	int32 MidIndex = 0;
	FBSSpecialStreak Streak;

	TArray<FBSWaveEntry> Queue;
	TArray<FPending> Pending;
	int32 NextGroupId = 1;
	/** Ennemis sortis à ce pas, pas encore comptés dans FBSWaveInput. */
	int32 ArrivedThisStep = 0;
	double GroupTimer = 0.0;
	double PortalWait = 0.0;
	int32 AnchorCursor = 0;

	TArray<int32> Gates;
	TArray<int32> NextGates;
	TArray<int32> PreviousGates;
	int32 GateCursor = 0;
	/** Des portes sont affichées (annoncées ou ouvertes). */
	bool bGatesShown = false;

	double SoundClock = -1.0e9;
	FVector2D SoundAt = FVector2D(0.0, 0.0);
	TArray<FOutside> Outside;
};
