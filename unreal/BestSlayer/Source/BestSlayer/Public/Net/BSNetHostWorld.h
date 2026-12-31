#pragma once

#include "CoreMinimal.h"
#include "Combat/BSEnemyHit.h"
#include "Hub/BSForgeSession.h"
#include "Items/BSTransformations.h"
#include "Match/BSMatchLoot.h"
#include "Match/BSMatchState.h"
#include "Net/BSNetBossFx.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetFairPlay.h"
#include "Net/BSNetHeroDriver.h"
#include "Net/BSNetHostSession.h"
#include "Net/BSNetPlaces.h"
#include "PvP/BSPvpWitness.h"

class ABSNetTomb;
class ABSBossBase;
class ABSEnemyBase;
class ABSMatchDirector;
class ABSPvpDirector;
class ACharacter;
class APlayerController;
class UBSMatchHeroRig;
class UBSProgressionSubsystem;
class UWorld;
struct FBSEnemyCue;
struct FBSItemDef;
struct FBSMatchHit;
struct FBSMatchWorldInput;
struct FBSPvpFighter;

/** Ce que le monde de l'hôte demande au jeu autour de lui (cartes, menus). Rempli par UBSNetSubsystem. */
class IBSNetHostHooks
{
public:
	virtual ~IBSNetHostHooks() = default;
	/** Ouvre l'arène de cette partie, avec le héros de l'hôte. */
	virtual void OpenHostArena(const FBSNetSetup& Setup) = 0;
	/** La partie est finie : le salon est de nouveau ouvert. L'hôte garde son écran de fin. */
	virtual void HostLobbyReady() = 0;
	/** Signal d'équipe d'un joueur, à montrer à l'hôte. */
	virtual void ShowTeamSignal(const FBSNetSignal& Signal) = 0;
};

/**
 * Au Débordement, le directeur PvP garde ses quatre héros : cette classe prête les siens aux invités et raconte la partie
 * (BSNetHostDuel.cpp).
 *
 * Monde de l'hôte (portage de host_world.gd et de coop_match.gd). L'hôte joue sa partie normale, avec le directeur, les
 * ennemis et les objets du jeu ; cette classe y assoit les héros des invités, leur fait jouer leurs trames, et raconte ce
 * qu'elle voit au réplicateur. Elle n'impose rien aux systèmes du jeu : elle s'abonne, lit et appelle leurs entrées
 * publiques.
 *
 * Un tick : session.BeginTick fait jouer les invités (SubmitInput), le monde avance, Scan relève les changements, puis
 * session.EndTick les envoie.
 */
class BESTSLAYER_API FBSNetHostWorld : public IBSNetHostGame, private IBSPvpWitness
{
public:
	/** Emplacement du joueur de l'hôte. */
	static constexpr int32 LocalSlot = 1;

	explicit FBSNetHostWorld(IBSNetHostHooks& InHooks);
	virtual ~FBSNetHostWorld() override;
	FBSNetHostWorld(const FBSNetHostWorld&) = delete;
	FBSNetHostWorld& operator=(const FBSNetHostWorld&) = delete;

	void Bind(FBSNetHostSession* InSession) { Session = InSession; }
	/** S'attache à la partie de ce monde dès que son directeur l'a lancée ; faux tant qu'il faut attendre. */
	bool Attach(UWorld& World, const FBSNetSetup& Setup);
	/** Quitte le monde : abonnements retirés, héros des invités retirés s'il existe encore. */
	/** bKeepAllies : la partie est finie, les héros des invités restent debout dans le décor de l'écran de fin. */
	void Detach(bool bKeepAllies = false);
	bool IsAttached() const { return bAttached; }
	UWorld* GetWorld() const { return World.Get(); }
	/** Entité du réseau et son acteur, dans les deux sens (signaux d'équipe) : nul et 0 si elle n'existe pas ou plus. */
	AActor* ActorOf(int32 Id) const;
	int32 IdOf(const AActor* Actor) const;
	/** Objets que l'équipe peut se montrer : butin, repères, stèles. */
	TArray<AActor*> SignalObjects() const;
	/** Héros d'un joueur (l'hôte compris), pour l'affichage. */
	ACharacter* GetHeroOf(int32 Slot) const;
	/** Ce joueur est coupé ; sa place l'attend. */
	bool IsAbsent(int32 Slot) const;

	/** Relève le monde avant EndTick. Faux si la partie est finie : la session l'a annoncé et le monde est quitté. */
	bool Scan(int64 Tick);
	/** Montre les héros des invités à la part Alpha du tick en cours. */
	void Present(double Alpha);

	// --- IBSNetHostGame ---
	virtual void LoadArena(const FBSNetSetup& Setup) override;
	virtual void ShowLobby() override;
	virtual TArray<int32> HeroSlots() const override;
	virtual FString HeroOf(int32 Slot) const override;
	virtual TArray<FString> Mutators() const override;
	virtual void SubmitInput(int32 Slot, const FBSNetHostInputs& Inputs) override;
	virtual void SetAbsent(int32 Slot, bool bAbsent) override;
	virtual void LeaveMatch(int32 Slot) override;
	virtual void ReadWorld(TArray<FBSNetHeroState>& Heroes, TArray<FBSNetEntityState>& Entities) override;
	virtual bool ReadAck(int32 Slot, FBSNetAck& Out) override;
	virtual FBSNetSlotState ReadSlot(int32 Slot) override;
	virtual TArray<FBSNetMark> ReadMarks(int32 Slot) override;
	virtual FBSNetRun ReadRun(int32 Slot) override;
	virtual FBSNetHeroSave SaveHero(int32 Slot) override;
	virtual TArray<FBSNetOffer> OpenOffers(int32 Slot) override;
	virtual FString ChooseOffer(int32 Slot, int32 OfferId, int32 Index) override;
	virtual FString Reroll(int32 Slot, int32 OfferId) override;
	virtual void RefreshOffer(int32 Slot, int32 OfferId) override;
	virtual FBSNetShop ReadShop(int32 Slot) override;
	virtual FString BuyAtMerchant(int32 Slot, int32 Index) override;
	virtual FString BuyAtForge(int32 Slot, const FString& Request) override;
	virtual void SetScreenOpen(int32 Slot, bool bForge, bool bOpen) override;
	virtual FString PressInteract(int32 Slot) override;
	/** La partie de Débordement est jouée : son ralenti de fin est au directeur. */
	bool IsDuelOver() const;
	virtual FString SendPvp(int32 Slot, const FString& Kind, const FString& Affix) override;
	virtual void ShowSignal(const FBSNetSignal& Signal) override;

	/** Carte envoyée à un invité d'après l'objet du jeu. */
	FBSNetCard CardOf(const FBSItemDef& Item) const;

private:
	/** Un joueur assis dans la partie. */
	struct FSeat
	{
		int32 Slot = 0;
		FString HeroId;
		TWeakObjectPtr<ACharacter> Body;
		TWeakObjectPtr<APlayerController> Holder;
		FBSNetHeroDriver Driver;
		/** Joué par une machine distante ; au Débordement, faux pour un bot. */
		bool bRemote = false;
		/** Dernière trame jouée : elle se répète, sans ses appuis, quand la suivante manque. */
		FBSNetInputFrame Last;
		bool bAbsent = false;
		bool bDown = false;
		float SeenHealth = -1.f;
		FVector HurtFrom = FVector::ZeroVector;
		/** Coups francs reçus depuis le dernier relevé, et qui les racontera à son joueur. */
		FBSNetHurtTeller Hurt;
		int32 Kills = 0;
		int32 Damage = 0;
		/** Cape du Dernier Souffle : déclenchements déjà annoncés. */
		int32 Breaths = 0;
		TArray<int32> KnownOffers;
		/** Objets d'un invité vus par la partie : ils déclenchent ses transformations, comme celles de l'hôte. */
		FBSMatchLoot Loot;
		/** Transformations gagnées (identifiants), à redire à un joueur qui revient. */
		TArray<FString> Forms;
		/** Objets dont les effets se voient, et facteurs de vitesse (0 : jamais envoyé) : la copie de ce héros chez les invités les porte. */
		TArray<FString> ShownItems;
		/** Mutations, braises et dettes déjà montrées aux autres postes. */
		int32 ShownGifts = 0;
		int32 Paces[FBSNetSlotState::MotionStats] = {};
		/** Un objet vient d'entrer : sa liste part au prochain relevé, après la réponse à son choix. */
		bool bItemsDue = false;
		/** XP d'une bourse pleine, à lui annoncer au prochain relevé. */
		int32 OverflowXp = 0;
		/** Écrans ouverts chez lui : la pause d'équipe l'attend. */
		bool bChoosing = false;
		bool bAtForge = false;
		/** Sa forge, tenue ici ; ses objets déjà vus, et les stats où elle est posée. */
		TUniquePtr<FBSForgeSession> Forge;
		int32 ForgeItems = -1;
		const FBSHeroStats* ForgeStats = nullptr;
		/** Ce qu'il a au contact, tel qu'envoyé la dernière fois. */
		FBSNetShop Shop;
		/** Ses PV max de départ sont donnés au directeur (plancher des pactes). */
		bool bSeated = false;
		FDelegateHandle HitHandle;
		FDelegateHandle HurtHandle;
		FDelegateHandle DodgeHandle;
		/** Coups qui attendent l'esquive de cet invité, partie avec le retard du réseau. */
		TBSNetForgiveness<FBSEnemyHitPacket> Grace;
	};
	struct FFoe
	{
		int32 Id = 0;
		TWeakObjectPtr<ABSEnemyBase> Enemy;
		int32 LastHitter = 0;
		bool bDead = false;
		/** Débordement : ce que l'invité doit savoir de ce monstre de la partie (« foe »). */
		FBSNetEvent Known;
	};
	struct FBoss
	{
		int32 Id = 0;
		TWeakObjectPtr<ABSBossBase> Actor;
		int32 LastHitter = 0;
		int32 State = -1;
		FName Attack;
		int64 StateTick = 0;
		float WindupS = 0.f;
		bool bDead = false;
		FBSNetGaugeFeed Stagger;
		float StaggerShare = 0.f;
	};
	/** Objet du monde qui n'est ni un ennemi ni un boss. */
	struct FThing
	{
		int32 Id = 0;
		TWeakObjectPtr<AActor> Actor;
		EBSNetEvent Type = EBSNetEvent::None;
		int64 BornTick = 0;
		bool bReflected = false;
		/** Orbe de garde : arrêtée, puis repartie ailleurs ; chaque changement est renvoyé. */
		bool bHeld = false;
		/** Quantité annoncée d'un lot : un tas qui grossit se renvoie. */
		int32 Worth = 0;
	};
	struct FTomb
	{
		int32 Slot = 0;
		int32 Id = 0;
		int32 ShownStep = -1;
		/** La même stèle, à l'écran de l'hôte. */
		TWeakObjectPtr<ABSNetTomb> Stone;
	};

	FSeat* FindSeat(int32 Slot);
	const FSeat* FindSeat(int32 Slot) const;
	UBSProgressionSubsystem* Progress() const;
	void LoadLoot();
	/** Coop : le directeur de la partie, ses crochets et les héros des invités ; faux s'il n'a pas commencé. */
	bool JoinMatch(UWorld& InWorld);
	bool SeatGuest(UWorld& InWorld, const FBSNetPlayer& Player);
	/** Voix des boss, annonces, apparitions, coups des boss : communs aux deux modes. */
	void ListenWorld(UWorld& InWorld);
	void ListenLoot();

	// --- Débordement (BSNetHostDuel.cpp) ---
	bool JoinDuel(UWorld& InWorld);
	void SeatFighter(const FBSPvpFighter& Fighter);
	/** Le joueur distant tient ce héros (vrai) ou le rend au directeur (faux). */
	bool HoldFighter(FSeat& Seat, bool bHold);
	void RelieveSeat(FSeat& Seat, bool bAbsent);
	/** Fin des liens avec le directeur ; bOver : la partie est décidée, personne ne reprend les héros. */
	void QuitDuel(bool bOver, bool bAlive);
	void ScanDuel(int64 Tick);
	bool EndDuel();
	/** Trame d'un invité, ses adversaires remis où il les voyait (FBSNetPvpRewind). */
	void PlayPast(FSeat& Seat, const FBSNetInputFrame& Frame);
	/** Monstre de la partie que ce corps incarne, dit aux invités. */
	FBSNetEvent DescribeFoe(int32 Id, const ABSEnemyBase& Enemy) const;
	virtual void PvpPlayed(const FBSPvpEvent& E) override;
	virtual void PvpForged(int32 Slot, bool bGreat) override;
	virtual void PvpFormed(int32 Slot, const FBSTransformationDef& Form) override;
	virtual void PvpPlaced(int32 Slot, float GuardS) override;

	void Subscribe(FSeat& Seat);
	/** Coup reçu par ce héros, annoncé par son volant. */
	void NoteStruck(FSeat& Seat, const FVector& From);
	void Unsubscribe(FSeat& Seat);
	void HandleSpawned(AActor* Actor);
	void HandleCue(const FBSEnemyCue& Cue);
	void NoteHit(int32 Slot, const FBSMatchHit& Landed);
	void HandleItem(int32 Slot, const FBSItemDef& Item);
	/** Forge d'un invité, à jour de ses objets ; nulle sans partie. */
	FBSForgeSession* ForgeOf(FSeat& Seat);
	FBSForgeAccess ForgeAccessOf(const FSeat& Seat) const;
	/** Un joueur s'est transformé : les autres voient son aura. */
	void ShowForm(FSeat& Seat, const FBSTransformationDef& Form);
	/** Ce qui dure et doit figurer dans l'image d'un joueur qui revient : zones, ondes, transformations. */
	void PublishLasting(int64 Tick);
	/** Dit dans le journal qu'un événement mal formé n'est pas parti. */
	void TellDrops();

	void ScanNewActors(int64 Tick);
	void ScanFoes();
	void ScanBosses(int64 Tick);
	void ScanThings(int64 Tick);
	void ScanHeroes(int64 Tick);
	/** Commandes de l'hôte ou d'un bot à ce tick, envoyées comme celles d'un invité : son héros fait les mêmes gestes chez tous. */
	void NoteHostFrame(int32 Slot, UBSMatchHeroRig& Rig);
	/** Invités, pour la partie de l'hôte : vagues, boss, événements et chutes les comptent. */
	void ListGuests(FBSMatchWorldInput& Out) const;
	/** Invités tombés, stèles et comptes à rebours ; les règles sont celles de la partie (FBSMatchState, coop). */
	void StepRescue();
	void HandleAlly(const FBSMatchEvent& Event);
	void ReturnGuest(FSeat& Seat, const FVector& FeetCm, float ProtectionS, float HealthRatio);
	void ScanOffers();
	/** Étal et invite de chaque invité : renvoyés quand ils changent. */
	void ScanShops(int64 Tick);
	/** Vitesse de mouvement, de dash et d'attaque de chaque héros, quand elle change. */
	void ScanPaces(int64 Tick);
	void PushHero(int32 Slot, EBSNetHeroAct Act, const FString& Text, int32 Number = 0);
	/** Montre aux invités un objet pris par ce héros, s'il a un effet visible. */
	void ShowItem(FSeat& Seat, const FBSItemDef& Item);
	/** Ce que la forge a donné à ce héros : posé sur son corps, puis montré aux autres postes. */
	void ShowGifts(FSeat& Seat);
	/** Emplacement du héros que cet acteur incarne, lui ou son tir ; 0 si ce n'en est pas un. */
	int32 SlotOf(const AActor* Actor) const;
	/** Annonce destinée aux invités : à un seul (To.Slot), ou à tous. */
	void Whisper(const FBSNetWhisper& To, const FString& Title, const FString& Sub, const FLinearColor& Color, float LifeS);
	void PublishMatch(int64 Tick);
	/** Envoie les pièges laissés par les boss : à chaque changement, puis de temps en temps pour l'horloge et les arrivants. */
	void PublishShift(int64 Tick);
	/** Les pièges de l'arène tels qu'ils sont ; faux s'il n'y en a pas. */
	bool ShiftNow(FBSNetEvent& Out) const;
	int32 ShiftSerial = 0;
	int64 ShiftTick = 0;
	/** Lieux à rejoindre et événement en cours, avec leur décompte : ce que l'écran de l'hôte montre. */
	TArray<FBSNetPlace> ReadPlaces() const;
	/** Vrai si ce coup attend l'esquive de l'invité (UBSMatchHeroRig::HoldHit). */
	bool HoldHit(int32 Slot, const FBSEnemyHitPacket& Packet);
	/**
	 * Un tick de plus pour les coups retenus : ceux qui échoient, ou que son esquive vient de couvrir, se jouent. bAll : tout
	 * de suite, sans attendre (le joueur se coupe).
	 */
	void LandHeldHits(FSeat& Seat, bool bAll = false);
	/** Repère d'un lieu que l'équipe peut se montrer : autel, marchand, Faille. */
	static bool IsPlaceMark(const AActor* Actor);
	/** Événement de création d'un objet ; faux s'il ne se réplique pas, ou pas encore (bLater). */
	bool Describe(const FThing& Thing, int64 Tick, FBSNetEvent& Out, bool& bLater) const;
	void MoveProp(const FThing& Thing);
	FVector SafeFeet(int32 Slot) const;
	/** Bilan de l'équipe à cet instant, un par héros. */
	TArray<FBSTeamMate> TeamNow() const;
	void EndMatch(bool bWon, const FString& Reason);

	IBSNetHostHooks& Hooks;
	FBSNetHostSession* Session = nullptr;
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<ABSMatchDirector> Director;
	/** Débordement : le directeur suivi ; Director est alors nul. */
	TWeakObjectPtr<ABSPvpDirector> Duel;
	FBSNetSetup Setup;
	bool bAttached = false;
	bool bDropsTold = false;
	TArray<TUniquePtr<FSeat>> Seats;
	TArray<FFoe> Foes;
	TArray<FBoss> Bosses;
	TArray<FThing> Things;
	TArray<FTomb> Tombs;
	/** Acteurs apparus depuis le dernier relevé : décrits une fois leur mise en place finie. */
	TArray<TWeakObjectPtr<AActor>> Arrivals;
	FDelegateHandle SpawnHandle;
	FDelegateHandle ItemHandle;
	FDelegateHandle GainHandle;
	/** Fissures annoncées depuis le dernier relevé (BSEnemyCues) : axe et taille que leur acteur garde pour lui. */
	TArray<TPair<TWeakObjectPtr<ABSEnemyBase>, FBSNetFissure>> Cracks;
	/** Moments d'ennemis à envoyer au prochain relevé, quand leurs identifiants sont connus. */
	struct FFoeMark
	{
		TWeakObjectPtr<ABSEnemyBase> Enemy;
		TWeakObjectPtr<ABSEnemyBase> Other;
		FBSNetFoeMark Mark;
	};
	TArray<FFoeMark> Marks;
	FDelegateHandle CueHandle;
	FDelegateHandle StrikeHandle;
	FBSNetZoneFeed Zones;
	TArray<int32> ShownWaves;
	/** Ondes en cours à ce tick, avec leur âge. */
	TArray<FBSNetEvent> RunningWaves;
	/** Modèle chargé une fois : chaque invité en reçoit une copie. */
	FBSMatchLoot LootModel;
	bool bLootReady = false;
	FBSTransformations Forms;
	/** Alliés relevés ou revenus, décidés par la partie. */
	FDelegateHandle AllyHandle;
	FDelegateHandle SayHandle;
	FDelegateHandle SoundHandle;
	FDelegateHandle FinaleHandle;
	/** Gestes lourds (feedback.json > impact) : le corps touché recule plus. */
	TArray<FString> HeavyTags;
	FDelegateHandle BossRewardHandle;
	FDelegateHandle BossCueHandle;
	/** Répliques des boss sur les habitudes d'esquive des invités. */
	FDelegateHandle HabitHandle;
	int32 SeenToast = 0;
};
