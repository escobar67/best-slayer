#pragma once

#include "CoreMinimal.h"
#include "Arena/BSArenaFade.h"
#include "Enemies/BSBestiaryMeet.h"
#include "Enemies/BSSurvivorExit.h"
#include "Engine/StaticMesh.h"
#include "Hub/BSForgeRemote.h"
#include "Hero/Common/BSHeroStats.h"
#include "Items/BSTransformations.h"
#include "Match/BSMatchDirector.h"
#include "Net/BSNetBossFx.h"
#include "Net/BSNetForeseen.h"
#include "Net/BSNetGuestSession.h"
#include "Net/BSNetHeroDriver.h"
#include "Net/BSNetPlaces.h"
#include "Net/BSNetCareer.h"
#include "Progression/BSMutators.h"
#include "Progression/BSRunProgression.h"
#include "UObject/StrongObjectPtr.h"
#include "Waves/BSWaveDirector.h"

class ABSBossBase;
class ABSGroundPickup;
class ABSNetPvpGuestDirector;
class ABSNetTomb;
class ACharacter;
class FBSNetPvpDesk;
class APlayerController;
class UWorld;
enum class EBSMatchMark : uint8;
struct FBSMatchHit;

/** Ce que le monde de l'invité demande au jeu autour de lui (cartes, menus, ticket). Rempli par UBSNetSubsystem. */
class IBSNetGuestHooks
{
public:
	virtual ~IBSNetGuestHooks() = default;
	/** Ouvre l'arène de cette partie, en invité. */
	virtual void OpenGuestArena(const FBSNetSetup& Setup) = 0;
	/** La partie est finie, la session tient toujours : le salon est de nouveau ouvert derrière l'écran de fin. */
	virtual void GuestLobbyReady() = 0;
	/** La session est finie. bPlayed : une partie est encore à l'écran, son écran de fin mène au menu. */
	virtual void GuestSessionOver(bool bPlayed) = 0;
	/** Ticket de retour à garder (nul : à effacer). */
	virtual void KeepTicket(const FBSNetTicket* Ticket) = 0;
	/** Signal d'équipe d'un joueur, à montrer. */
	virtual void ShowTeamSignal(const FBSNetSignal& Signal) = 0;
	/** Le joueur quitte un Débordement depuis son HUD : même départ que « Quitter » du menu pause. */
	virtual void LeaveGuestMatch() = 0;
};

/** Un coéquipier (ou le joueur lui-même), vu par le HUD de l'invité. */
struct BESTSLAYER_API FBSNetMate
{
	int32 Slot = 0;
	FString HeroId;
	float Health = 0.f;
	float MaxHealth = 0.f;
	int32 Level = 0;
	int32 Offers = 0;
	bool bDown = false;
	bool bAway = false;
	/** Retour automatique dans (s) ; −1 : aucun. */
	float Seconds = -1.f;
	float Revive = 0.f;
	/** À terre : ce qui l'a mis au sol (« tireur »). */
	FString Foe;
};

/** Bannière envoyée par l'hôte. */
struct BESTSLAYER_API FBSNetToast
{
	FString Title;
	FString Sub;
	FLinearColor Color = FLinearColor::White;
	float LifeS = 3.f;
	float AgeS = 0.f;
	/** Ligne discrète au-dessus de la vie (achat, coffre), sinon grande annonce au centre haut. */
	bool bSmall = false;
	/** Rang dans la file d'annonces. */
	EBSAnnounce Kind = EBSAnnounce::Event;
	/** Ordre d'arrivée, posé par AddToast : le HUD ne dit chaque annonce qu'une fois. */
	int32 Serial = 0;
};

/** État de partie à afficher chez l'invité ; tenu par FBSNetGuestWorld, lu par UBSNetGuestHudWidget. */
struct BESTSLAYER_API FBSNetGuestBoard
{
	bool bRunning = false;
	EBSMatchPhase Phase = EBSMatchPhase::Prep;
	int32 Wave = 0;
	int32 FinalWave = 0;
	int32 Kills = 0;
	int32 Streak = 0;
	/** Secondes qui restent pour prolonger la série. */
	float StreakS = 0.f;
	/** Un état de partie est déjà arrivé ; au tout premier, le temps restant de la série n'est pas connu. */
	bool bStatusSeen = false;
	/** Secondes avant la suite ; −1 : aucun compte à rebours. */
	float Countdown = -1.f;
	bool bFinalBoss = false;
	/** La pause en cours mène à un boss. */
	bool bBossNext = false;
	int32 Alive = 0;
	/** Secondes avant la fin de la vague ; −1 : elle ne finit pas à l'horloge. */
	int32 WaveLeft = -1;
	/** Nom de la vague spéciale en cours ; vide sinon. */
	FString Special;
	/** Trajet du convoi escorté, en % ; −1 : aucun. */
	int32 Escort = -1;
	bool bEscorted = false;
	float PlayedS = 0.f;
	/** Entré en cours de partie : le combat n'attend pas son arrivée. */
	bool bResumed = false;
	/** XP reçue pour ce que sa bourse pleine n'a pas gardé, depuis le début. */
	int32 OverflowXp = 0;
	TArray<FBSNetMate> Mates;
	TArray<FBSNetToast> Toasts;
	/** Lieux à rejoindre et événement en cours, avec leur temps restant. */
	TArray<FBSNetPlace> Places;
	/** Cartes à choisir, de la plus ancienne à la plus récente. */
	TArray<FBSNetOffer> Offers;
	/** Change à chaque offre reçue, retirée ou relancée. */
	int32 OffersStamp = 0;
	/** À portée de main : invite d'interaction et étal du Marchand. */
	FBSNetShop Shop;
	/** Objets de l'étal, noms et textes en clair, dans son ordre. */
	TArray<FBSItemDef> ShopItems;
	/** Dernier refus de l'hôte, à dire au joueur (code de FBSNetAnswer) ; vide sans refus. */
	FString Refusal;
	float RefusalAgeS = 1000.f;
	/** Dernier coup reçu : d'où il venait (cm) et depuis quand (s). */
	FVector HurtFrom = FVector::ZeroVector;
	float HurtAgeS = 1000.f;
	bool bEnded = false;
	bool bWon = false;
	FBSNetEnded Result;
	float EndAgeS = 0.f;

	/** Un joueur, créé s'il manque. */
	FBSNetMate& Mate(int32 Slot);
	const FBSNetMate* FindMate(int32 Slot) const;
};

/**
 * Le monde vu par un invité : l'arène est la sienne, tout ce qui y vit vient de l'hôte. Son héros est joué tout de suite
 * (prédiction) puis recalé sur l'hôte ; les autres héros rejouent leurs commandes avec leur vrai kit ; ennemis, boss,
 * orbes, butin et dangers sont des copies muettes, sans règle ni dégât.
 *
 * Portage de `guest_world.gd`, `replica_world.gd` et `net_puppet.gd` (ADR-0016).
 */
class BESTSLAYER_API FBSNetGuestWorld : public IBSNetGuestGame, public IBSNetReplicaView, public IBSForgeRemote
{
public:
	FBSNetGuestWorld(IBSNetGuestHooks& InHooks, const FBSNetConfig& InConfig);
	virtual ~FBSNetGuestWorld() override;
	FBSNetGuestWorld(const FBSNetGuestWorld&) = delete;
	FBSNetGuestWorld& operator=(const FBSNetGuestWorld&) = delete;

	void Bind(FBSNetGuestSession* InSession) { Session = InSession; }

	/**
	 * Prend l'arène ouverte et le héros du joueur, puis assied ses coéquipiers. Faux tant que le héros n'est pas prêt
	 * (à redemander à l'image suivante) ; à vrai, donner GetReplica() à la session (ArenaReady).
	 */
	bool Attach(UWorld& World, ACharacter& Body, const FBSNetSetup& Setup);
	/** Rend l'arène : copies et coéquipiers retirés. Sans effet si rien n'est pris. */
	void Detach();
	bool IsAttached() const { return bAttached; }
	UWorld* GetWorld() const { return World.Get(); }
	FBSNetReplica* GetReplica() const { return Replica.Get(); }

	/** Commandes du joueur pour le prochain tick ; les appuis s'ajoutent jusqu'à ce qu'il parte. */
	FBSNetInputFrame& Input() { return Local.Input; }
	/** Un tick de 60 Hz : héros local joué et envoyé, gestes de l'hôte rejoués. */
	void Step();
	/** Une image : copies placées à l'heure de l'hôte, héros lissé entre deux ticks (Alpha 0..1). */
	void Present(double Alpha, float DeltaSeconds, int64 NowMs);

	const FBSNetGuestBoard& GetBoard() const { return Board; }
	/** Boss à l'écran, le plus ancien d'abord ; nul sans boss. */
	ABSBossBase* GetBoss() const;
	/** Tous les boss debout. */
	TArray<const ABSBossBase*> GetBosses() const;
	UBSMatchHeroRig* GetRig() const { return Local.GetRig(); }
	/** Héros d'un joueur (le sien compris), pour l'affichage. */
	ACharacter* GetHeroOf(int32 Slot) const;
	/** Entité du réseau et son acteur, dans les deux sens (signaux d'équipe) : nul et 0 si elle n'existe pas ou plus. */
	AActor* ActorOf(int32 Id) const;
	int32 IdOf(const AActor* Actor) const;
	/** Objets que l'équipe peut se montrer : butin, autel, marchand, Faille, stèles. */
	TArray<AActor*> SignalObjects() const;
	/** Données de cartes et de butin, lues une fois ; nulles si un fichier manque. */
	const FBSProgressionData* GetProgression();
	/** Ce que l'invité sait de son héros : niveau, bourse, objets pris, et ses stats recomposées pour l'affichage. */
	const FBSPlayerProgress& GetMine() const { return Mine; }
	const FBSMutatorSet& GetMutators() const { return Mutators; }
	/** Dernier état privé reçu de l'hôte (XP du palier, relances) ; nul hors session. */
	const FBSNetSlotState* GetSlotState() const { return Session ? &Session->GetSlotState() : nullptr; }
	const FBSNetSetup& GetSetup() const { return Setup; }
	/** Objet décrit par une carte : du catalogue, ou Unique tiré par l'hôte. */
	FBSItemDef ItemOf(const FBSNetCard& Card);
	/** Un choix est parti et l'hôte n'a pas encore répondu. */
	bool IsAsking() const { return AskedOffer != 0; }

	/** Prend une carte de la première offre, ou la relance. */
	void ChooseCard(int32 Index) { ChooseFrom(FirstOffer(), Index); }
	void AskReroll() { RerollFrom(FirstOffer()); }
	/** Même demande pour une offre précise ; faux si elle n'est pas partie. */
	bool ChooseFrom(int32 OfferId, int32 Index);
	bool RerollFrom(int32 OfferId);
	/** En partie, et liaison présente : la forge se ferme pendant une coupure. */
	bool IsForgeReachable() const;
	/** Partie de Débordement suivie ; nulle dans les autres modes. */
	ABSNetPvpGuestDirector* GetDuel() const { return Duel.Get(); }
	void TellOfferShown(bool bShown);
	/** Grande annonce chez ce joueur seul. */
	void TellPlayer(const FString& Title, const FString& Sub);
	/** Offre que l'écran montre ou va montrer (0 : aucune) : une récompense de boss qui arrive se range derrière elle. */
	void PinOffer(int32 Id) { PinnedOffer = Id; }
	/** Offre dont le choix attend la réponse de l'hôte ; 0 : aucune. */
	int32 GetAskedOffer() const { return AskedOffer; }
	/** Achète la carte Index de l'étal ouvert ; l'objet arrive quand l'hôte l'a donné. */
	void AskBuy(int32 Index);
	/** [Interagir] avec ce que montre l'invite. Faux si rien n'est à portée. */
	bool AskInteract();

	// --- IBSNetGuestGame ---
	virtual void LoadArena(const FBSNetSetup& Setup) override;
	virtual void ShowLobby() override;
	virtual void ShowMenu() override;
	virtual void BeginMatch(const FBSNetGo& Go) override;
	virtual void OnAck(const FBSNetAck& Ack) override;
	virtual void RestartPrediction() override;
	virtual void OnSlotState(const FBSNetSlotState& State, int32 Groups) override;
	virtual void OnOffer(const FBSNetOffer& Offer) override;
	virtual void OnShop(const FBSNetShop& Shop) override;
	virtual void OnItems(const TArray<FBSNetCard>& Items, bool bFresh) override;
	virtual void OnAnswer(const FBSNetAnswer& Answer) override;
	virtual void OnMarks(const TArray<FBSNetMark>& Marks) override {}
	virtual void OnSignal(const FBSNetSignal& Signal) override;
	virtual void OnEnded(const FBSNetEnded& Ended) override;
	virtual void StoreTicket(const FBSNetTicket* Ticket) override;
	virtual void SettleLost(const FBSNetRun& Run) override;
	/** Le jeu se ferme pendant une partie : le joueur l'abandonne, comme en solo. */
	void AbandonRun() { CountRun(EBSMatchResult::Abandoned, FBSNetRun()); }
	bool IsRunCounting() const { return Career.IsOpen(); }

	// --- IBSForgeRemote ---
	virtual const FBSPlayerProgress* ForgePlayer() const override { return bAttached && Board.bRunning ? &Mine : nullptr; }
	virtual FBSForgeAccess ForgeAccess() const override;
	virtual const FBSForgeSnapshot& ForgeState() const override;
	virtual int32 ForgeStamp() const override { return ForgeSerial; }
	virtual bool IsAtStall() const override { return Board.Shop.bOpen; }
	virtual bool IsInteractTaken() const override { return Board.Shop.bPromptTaken; }
	virtual void TellForgeShown(bool bShown) override;
	virtual bool AskForge(const FString& Request) override;
	virtual void SayForge(const FString& Text) override;
	virtual void WearForge(const TArray<FString>& Gifts) override;

	// --- IBSNetReplicaView ---
	virtual void ImageStarts() override { Zones.Reset(); }
	virtual void ForgetReplica(int32 Id) override;
	virtual void SpawnReplica(int32 Id, const FBSNetEvent& Create, bool bLive) override;
	virtual void RemoveReplica(int32 Id, bool bDying) override;
	virtual void KillReplica(int32 Id, int32 Killer, EBSNetKill How) override;
	/** Un survivant cède l'arène au boss : sa sortie, jouée ici, sans mort. */
	void ShowLeaver(ABSEnemyBase& Leaver, EBSExitStyle Style);
	/** Départ des survivants devant ce boss (bosses.json > retreat, lu une fois). */
	FBSExitTuning RetreatFor(const ABSBossBase& Boss);
	virtual void PlaceReplica(int32 Id, const FVector& Pos, double Yaw, const FVector& Vel) override;
	virtual void UpdateReplica(int32 Id, float HpRatio, int32 State) override;
	virtual void MoveProp(const FBSNetPropState& State) override;
	virtual void PlaceHero(int32 Slot, const FVector& Pos, double Yaw, const FVector& Vel) override;
	virtual void UpdateHero(const FBSNetHeroState& State) override;
	virtual void PuppetFrame(int32 Slot, const FBSNetInputFrame& Frame) override;
	virtual void HeroAct(int32 Slot, EBSNetHeroAct Act, const FBSNetValue& Arg) override;
	virtual void HeroLeft(int32 Slot) override;
	virtual void ShowHit(const FBSNetHit& Hit) override;
	virtual void MatchEvent(const FBSNetEvent& Event, bool bLive) override;

private:
	/** Coéquipier : vrai héros, tenu par les commandes reçues (invités) ou par ses gestes (hôte). */
	struct FPuppet
	{
		int32 Slot = 0;
		TWeakObjectPtr<ACharacter> Body;
		TWeakObjectPtr<APlayerController> Holder;
		FBSNetHeroDriver Driver;
		FVector Pos = FVector::ZeroVector;
		double Yaw = 0.0;
		bool bPlaced = false;
		/** Transformations déjà montrées sur lui : une image du monde les répète. */
		TArray<FString> Forms;
		/** Objets déjà portés par sa copie, dans l'ordre de l'hôte. */
		int32 Items = 0;
		float Paces[FBSNetSlotState::MotionStats] = { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f };
	};
	struct FCopy
	{
		int32 Id = 0;
		EBSNetEvent Type = EBSNetEvent::None;
		TWeakObjectPtr<AActor> Actor;
		/** Butin seulement : valeur en XP d'une gemme. */
		int32 Value = 0;
		/** Ennemi seulement : le dernier coup montré venait d'un effet d'objet. */
		bool bLastByItem = false;
	};

	int32 FirstOffer() const { return Board.Offers.Num() > 0 ? Board.Offers[0].Id : 0; }
	// --- Débordement (BSNetGuestDuel.cpp) ---
	/** Donne les quatre héros au directeur de l'arène ; faux s'il n'y en a pas. */
	bool SeatDuel(UWorld& InWorld, ACharacter& Body);
	void LeaveDuel();
	void StepDuel(float DeltaSeconds);
	void DuelEvent(const FBSNetEvent& E, bool bLive);
	void ShowDuelHit(const FBSNetHit& Hit);
	/** Première fois que ce héros prend cette transformation : ses objets et l'hôte l'annoncent tous deux. */
	bool IsNewForm(int32 Slot, const FString& Id);
	bool DuelWon(const FBSNetEnded& Ended) const;

	bool SeatMate(UWorld& InWorld, const FBSNetPlayer& Player, const ACharacter& Beside);
	void DropMate(FPuppet& Mate);
	FPuppet* FindMate(int32 Slot);
	const FPuppet* FindMate(int32 Slot) const;
	FCopy* FindCopy(int32 Id);
	AActor* MakeFoe(UWorld& InWorld, int32 Id, const FBSNetEvent& E);
	AActor* MakePickup(UWorld& InWorld, const FBSNetEvent& E);
	AActor* MakeProp(UWorld& InWorld, const FBSNetEvent& E);
	AActor* MakeCopy(UWorld& InWorld, int32 Id, const FBSNetEvent& E);
	void ApplyStatus(const FBSNetEvent& E);
	void ApplyBossState(const FBSNetEvent& E);
	void ApplyFx(const FBSNetEvent& E);
	void ApplyDowns(const FBSNetEvent& E);
	/** Coup jugé par l'hôte, vu du héros qui l'a donné. */
	static FBSMatchHit HitOf(const ACharacter& Hero, AActor& Target, const FBSNetHit& Hit);
	void PlayOwnHit(AActor& Target, const FBSNetHit& Hit);
	/** Chiffre d'un coup déjà vu porter. */
	void ShowOwnNumber(const AActor& Target, const FBSNetHit& Hit) const;
	/** Horloge des coups devinés (s). */
	double NowS() const;
	/** bQuiet : objet repris au retour, déjà fêté. */
	void TakeCard(const FBSNetCard& Card, bool bQuiet = false);
	/** Pose l'objet sur les stats affichées ; renvoie les transformations qu'il achève, posées elles aussi. */
	TArray<FBSTransformationDef> NoteItem(const FBSItemDef& Item);
	void AddToast(const FBSNetToast& Toast);
	int32 LastToast = 0;
	void PlayWhisper(const FString& Cue) const;
	/** Son d'équipe envoyé par l'hôte, avec sa secousse. */
	void PlayTeamSound(const FBSNetEvent& Event) const;
	/** Le dernier coup d'une vague, senti ici : bMine, il est de ce joueur. */
	void PunchFinale(bool bMine, const FVector& Feet) const;
	/** Son du butin qui part, s'il va au joueur de ce poste. */
	void PlayPickup(const ABSGroundPickup& Pickup);
	void LoadMarkModels();
	void SyncMine();
	void ResetMine();
	void FollowReturn(ACharacter& Body);
	void TellFeed();
	void ShowEnd(bool bWon, const FString& Cause);
	/** Compte la partie dans le profil du joueur, une seule fois, avant l'écran de fin. */
	/** Ouvre cette partie dans le profil ; sans effet si elle l'est déjà. */
	void OpenRun(const FBSNetSetup& Match);
	void CountRun(EBSMatchResult Result, const FBSNetRun& Run);
	/** Mutateur « Nuit Néon » : la même nuit que chez l'hôte. */
	void FallNight();

	IBSNetGuestHooks& Hooks;
	const FBSNetConfig& Config;
	FBSNetGuestSession* Session = nullptr;
	TWeakObjectPtr<UWorld> World;
	FBSNetSetup Setup;
	FString HeroId;
	bool bAttached = false;
	TUniquePtr<FBSNetReplica> Replica;
	FBSNetHeroDriver Local;
	TUniquePtr<FBSNetHeroPredictor> Predictor;
	TArray<TUniquePtr<FPuppet>> Puppets;
	TArray<FCopy> Copies;
	/** `bosses.json` aplati, lu au premier survivant qui s'en va : une vague entière part dans la même seconde. */
	TSharedPtr<FBSFlatJson> ExitRules;
	/** Butin ramassé, qui finit de disparaître. */
	TArray<TWeakObjectPtr<ABSGroundPickup>> Leaving;
	TMap<FString, TWeakObjectPtr<UMaterialInterface>> PickupPaints;
	float PickupFlashIn = 0.f;
	FBSNetZoneBoard Zones;
	FBSNetGuestBoard Board;
	/** Le décor qui perd ses couleurs avec le temps de la partie, comme chez l'hôte. */
	FBSArenaFade Fade;
	/** Ennemis à règle que ce joueur n'a jamais croisés. */
	FBSBestiaryMeet Meet;
	/** Maillages de l'autel et du marchand, chargés avec l'arène. */
	TMap<int32, TStrongObjectPtr<UStaticMesh>> MarkModels;
	/** Rareté → son de prise d'une carte (loot_items.json > pickup_fx). */
	TMap<FString, FString> TakeSounds;
	/** Le niveau affiché vient de l'hôte : la prochaine hausse se fête. */
	bool bLevelSeen = false;
	/** Offre dont le choix est parti, en attente de la réponse de l'hôte. */
	int32 AskedOffer = 0;
	int32 PinnedOffer = 0;
	ABSMatchDirector::FFinale Finale;
	FBSNetCard AskedCard;
	/** Achat de forge parti, en attente de la réponse ; vide sinon. */
	FString AskedForge;
	int32 ForgeSerial = 0;
	bool bProgressionTried = false;
	bool bProgressionOk = false;
	FBSProgressionData Progression;
	FBSPlayerProgress Mine;
	/** Copie des stats du héros, pour les cartes et la fiche ; les dégâts restent à l'hôte. */
	FBSHeroStats ShownStats;
	FBSMutatorSet Mutators;
	/** La partie dans le profil ; reste ouverte tant que le jeu tourne et qu'elle n'est pas finie. */
	FBSNetCareer Career;
	/** Temps avant la nuit (s) ; négatif : rien à faire. */
	float NightInS = -1.f;
	/** Même attente pour le carillon des mutateurs. */
	float ChimeInS = -1.f;
	FBSTransformations Forms;
	TArray<FString> FormsGained;
	/** Coups vus porter, en attente de l'hôte. */
	FBSNetForeseen Foreseen;
	TWeakObjectPtr<ABSNetPvpGuestDirector> Duel;
	/** Comptoir du HUD du Débordement ; nul dans les autres modes. */
	TUniquePtr<FBSNetPvpDesk> Counter;
	/** « emplacement|transformation » déjà montrées. */
	TArray<FString> DuelForms;
};
