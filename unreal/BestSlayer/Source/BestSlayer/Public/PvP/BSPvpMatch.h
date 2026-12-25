#pragma once

#include "CoreMinimal.h"
#include "Progression/BSGameRng.h"
#include "PvP/BSDebordementSends.h"
#include "PvP/BSPvpBotPilot.h"
#include "PvP/BSPvpDuel.h"
#include "PvP/BSPvpMatchState.h"
#include "PvP/BSPvpMirror.h"
#include "PvP/BSPvpWavePacer.h"
#include "Waves/BSWaveFlow.h"

/** Un héros de la partie, relevé par l'acteur à chaque pas. */
struct BESTSLAYER_API FBSPvpHero
{
	/** Emplacement (1 à 4) ; l'équipe vient de BSPvpTeams::ForSlot. */
	int32 Slot = 0;
	EBSPvpTeam Team = EBSPvpTeam::Rouge;
	FVector2D At = FVector2D::ZeroVector;
	bool bAlive = true;
	bool bBot = false;
	float Level = 1.f;
	float Health = 100.f;
	float MaxHealth = 100.f;
	float RadiusM = 0.4f;
};

/** Un monstre annoncé, puis en vie. Id est donné par la partie et reste le même jusqu'à sa mort. */
struct BESTSLAYER_API FBSPvpMonster
{
	int32 Id = 0;
	FBSWaveEntry Entry;
	/** Moitié où il vit : il ne vise que les héros qui s'y trouvent. */
	EBSPvpTeam Zone = EBSPvpTeam::Rouge;
	FVector2D At = FVector2D::ZeroVector;
	int32 Wave = 1;
	double HealthScale = 1.0;
	double DamageScale = 1.0;
	int32 AISeed = 0;
	/** Durée de l'annonce avant la sortie (s). */
	float MarkerS = 0.6f;
	bool bNoPool = false;
	/** Envoi : équipe qui l'envoie, part du prix (prime) et palier de rattrapage. */
	bool bSent = false;
	EBSPvpTeam Sender = EBSPvpTeam::Rouge;
	float PriceShare = 0.f;
	int32 Tier = 0;
	bool bMiniboss = false;
	float VisualScale = 1.f;
	float SpawnedAt = 0.f;
	float RadiusM = 0.5f;
	/** Temps passé hors de la cour (s). */
	float OutS = 0.f;
};

enum class EBSPvpEventType : uint8
{
	/** Team = moitié, Count = vague, Kind = vague spéciale ou vide. */
	WaveStarted,
	/** Team = moitié vidée, Count = vague : ses gemmes viennent aux héros. */
	ZoneCleared,
	/** Son d'arrivée d'un groupe à At. */
	GroupSound,
	/** Lueur d'arrivée de Monster pendant Monster.MarkerS. */
	MonsterAnnounced,
	/** Faire apparaître Monster ; rappeler OnMonsterGone(Id) en cas d'échec. */
	MonsterArrived,
	/** bOn = ouvertes, bWarn = annoncées. */
	BreachesChanged,
	/** Renvoyer le héros Slot devant son Fanal, à At, sans vitesse. */
	ReturnHero,
	SuddenDeath,
	/** Un coup compté sur le Fanal de Team, par Slot ; Amount = PV retirés. */
	FanalHit,
	FanalDestroyed,
	/** Team, Kind, bOn = parti, Reason sinon ; Amount = prix. */
	SendResolved,
	/** Team, Kind, Count = monstres. */
	SendLaunched,
	/** Team, Kind, Text = affixe du Champion. */
	AffixAnnounced,
	/** Team ; bOn = une demande attend (Slot = demandeur, Kind, Amount = prix). */
	PendingChanged,
	/** Team = envoyeur, At, Amount = délai avant la sortie. */
	MinibossIncoming,
	/** Team = équipe maudite, Kind, bOn. */
	CurseChanged,
	/** Id, Team = équipe visée, At. */
	GiftDropped,
	/** Id, Slot = qui ouvre ; Count = Pétards, sinon Amount = or. */
	GiftOpened,
	/** Id, Team, At, Amount = dégâts, Extra = rayon (m), KnockbackMS dans Extra2. */
	GiftExploded,
	/** Id retiré sans explosion (fin de partie). */
	GiftRemoved,
	/** Le boss commun sort au centre : Amount = PV, Extra = demi-côté de sa zone (m), Count = créneau. */
	BossSpawned,
	/** Fermeture des Brèches : il se retire en Extra secondes. */
	BossWithdrawn,
	/** Winner, Amount = Rancune gagnée, Extra = part de Fanal réparée. */
	BossDefeated,
	/** Part versée à Team au retrait : Amount. */
	BossPartial,
	/** Offre de boss pour le héros Slot. */
	BossOffer,
	/** Or pour le héros Slot : Count. */
	GrantGold,
	/** Team, Amount. */
	RancuneGained,
	/** Un héros tombe : Team et Slot = victime, Id = héros adverse qui l'a mis à terre (0 : aucun). */
	HeroDown,
	/** Slot prend une carte spéciale : Kind = objet, Count = exemplaires en main ; bOn : rappel à un joueur qui revient. */
	ItemTaken,
	/** Un objet de duel agit : Slot = porteur, Id = autre héros (0 : aucun), Kind = objet, Text = moment (IBSPvpItemsHost::Tell),
	 *  Amount = secondes ; « arc » : de At à (Extra, Extra2). bOn : rappel d'un état encore porté par Id, posé par Slot. */
	ItemMoment,
	/** Winner, Text = « fanal », « timeout » ou « abandoned ». Toujours la dernière : BSNetPvpMirror::ReadFact s'y borne. */
	Decided,
};

struct BESTSLAYER_API FBSPvpEvent
{
	EBSPvpEventType Type = EBSPvpEventType::GroupSound;
	EBSPvpTeam Team = EBSPvpTeam::Rouge;
	EBSPvpWinner Winner = EBSPvpWinner::Nul;
	EBSPvpRefusal Reason = EBSPvpRefusal::None;
	int32 Slot = 0;
	int32 Id = 0;
	int32 Count = 0;
	bool bOn = false;
	bool bWarn = false;
	float Amount = 0.f;
	float Extra = 0.f;
	float Extra2 = 0.f;
	FVector2D At = FVector2D::ZeroVector;
	FString Kind;
	FString Text;
	FBSPvpMonster Monster;
};

/** Ligne du menu des envois, dans l'ordre des touches. */
struct BESTSLAYER_API FBSPvpMenuEntry
{
	FString Kind;
	EBSPvpSendNature Nature = EBSPvpSendNature::Unknown;
	int32 Price = 0;
	int32 Units = 0;
	bool bOk = false;
	EBSPvpRefusal Reason = EBSPvpRefusal::None;
	float UnlockS = 0.f;
	float CooldownLeft = 0.f;
	/** Le prix demandera l'accord d'un allié. */
	bool bConfirm = false;
	TArray<FString> Affixes;
};

/** Envoi cher en attente de l'accord d'un allié. */
struct BESTSLAYER_API FBSPvpPending
{
	bool bActive = false;
	FString Kind;
	FString Affix;
	int32 BySlot = 0;
	float Price = 0.f;
	float AskedAt = 0.f;
	float Until = 0.f;
	/** Allié bot qui confirmera à BotAt ; 0 : aucun. */
	int32 BotSlot = 0;
	float BotAt = 0.f;
};

/** Malédiction en cours sur une équipe. */
struct BESTSLAYER_API FBSPvpCurse
{
	FString Kind;
	float Until = 0.f;
	EBSPvpTeam Sender = EBSPvpTeam::Rouge;
};

/** Cadeau empoisonné posé. */
struct BESTSLAYER_API FBSPvpGift
{
	int32 Id = 0;
	EBSPvpTeam Target = EBSPvpTeam::Rouge;
	EBSPvpTeam Sender = EBSPvpTeam::Bleu;
	FVector2D At = FVector2D::ZeroVector;
	float Born = 0.f;
	float Until = 0.f;
	int32 Tier = 0;
};

/** Tout ce qu'il faut pour construire une partie. */
struct BESTSLAYER_API FBSPvpMatchSetup
{
	FBSDebordementConfig Debordement;
	FBSPvpEconomyConfig Economy;
	FBSPvpCombatConfig Combat;
	FBSPvpMatchConfig Match;
	FBSWaveTables Waves;
	float Half = 40.f;
	uint64 Seed = 1;
	/** Équipes menées par l'IA d'envoi (bots seuls), par BSPvpTeams::Index. */
	bool bAutoSend[2] = {false, false};
	/** Décalage d'horloge pour les essais (s) : 0 en partie normale. */
	float ClockOffsetS = 0.f;
};

/**
 * Une partie de Débordement, en logique pure (portage de `debordement_director.gd`, `centre_boss.gd` et des règles de
 * `fanal.gd` et `poisoned_gift.gd` ; GDD multijoueur-pvp.md D2, D3, D5). Serveur seul. L'acteur relève les héros, appelle
 * Step à pas fixe, puis joue les évènements dans l'ordre ; les demandes des joueurs passent par les méthodes Request.
 *
 *   FBSPvpMatch Match(Setup);
 *   Match.SetHeroes(Heroes);
 *   Match.Step(1.f / 60.f, Ground, Hazards);
 *   for (const FBSPvpEvent& E : Match.TakeEvents()) { … }
 */
class BESTSLAYER_API FBSPvpMatch
{
public:
	explicit FBSPvpMatch(const FBSPvpMatchSetup& InSetup);

	void SetHeroes(const TArray<FBSPvpHero>& InHeroes);
	void Step(float Dt, const IBSWaveGround& Ground, const TArray<FVector2D>& Hazards);
	/** Rend les évènements depuis le dernier appel. */
	TArray<FBSPvpEvent> TakeEvents();

	// Demandes des joueurs et des bots
	FBSPvpSendResult RequestSend(EBSPvpTeam Team, const FString& Kind, const FString& Affix = FString(), int32 BySlot = 0);
	FBSPvpSendResult ConfirmSend(EBSPvpTeam Team, int32 BySlot);
	void CancelPending(EBSPvpTeam Team);
	/** Le héros Slot touche le cadeau GiftId : seule l'équipe visée l'ouvre. */
	bool OpenGift(int32 GiftId, int32 Slot);
	/** Le joueur abandonne : l'équipe adverse gagne. */
	void Abandon(EBSPvpTeam Team);

	// Faits du monde
	void MoveMonster(int32 Id, const FVector2D& At, float RadiusM);
	/**
	 * Monstres hors de la cour depuis escape_delay s, donc hors d'atteinte : sans ce filet, ils pèsent sur leur Fanal pour
	 * rien et leur vague ne finit jamais (`wave_manager.gd > _recover_escaped`). Rend leur nouvelle place, dans leur moitié.
	 */
	TArray<FBSWaveTracked> RecoverEscaped(float Dt, const IBSWaveGround& Ground, const TArray<FVector2D>& Hazards);
	/** Tué ; KillerSlot 0 : sans héros. À appeler avant OnMonsterGone. Vrai s'il était de la partie ; OutZone : la moitié où il était, lue avant qu'il n'en sorte. */
	bool OnMonsterKilled(int32 Id, int32 KillerSlot, EBSPvpTeam* OutZone = nullptr);
	/** Sorti sans être tué (Pétard qui explose seul, retrait) : rend sa place, ne rapporte rien. */
	void OnMonsterGone(int32 Id);
	void OnHeroKilled(int32 VictimSlot, int32 KillerSlot);
	/** Coup de héros sur le Fanal de Team ; rend les PV retirés (0 : refusé). */
	float HitFanal(EBSPvpTeam Team, int32 AttackerSlot);
	/** Part d'un ralentissement d'objet que la Ténacité de Slot laisse passer. */
	float SlowScale(int32 Slot);
	/** Étourdissement d'un objet sur Slot, après sa Ténacité. */
	int32 ControlHero(int32 Slot, int32 BaseTicks);
	/** Coup entre héros ; bCapped si hors Brèche ou même équipe. L'attaquant et les héros viennent de Hit. */
	FBSPvpDuelOutcome HitHero(int32 VictimSlot, const FBSPvpDuelHit& Hit);
	void OnBossDamaged(EBSPvpTeam Team, float Amount);
	void OnBossKilled();
	/** Renforts sifflés par le boss commun : monstres ordinaires, annoncés et comptés, partagés entre les deux moitiés. */
	void AddBossAdds(const FString& TypeId, const TArray<FVector2D>& Points);
	void SetBossHealth(float Health) { BossHp = Health; }
	/** Nouvelle vie d'un héros : ses salves et sa Ténacité repartent de zéro. */
	void OnHeroRespawned(int32 Slot);

	// Lecture
	float Clock() const { return static_cast<float>(ClockS); }
	int32 GetTick() const { return TickCount; }
	bool IsFinished() const { return bFinished; }
	EBSPvpWinner GetWinner() const { return Winner; }
	const FString& GetEndReason() const { return EndReason; }
	bool IsSudden() const { return bSudden; }
	const FBSBreachState& Breach() const { return Breaches; }
	float BreachSecondsLeft() const;
	/** Créneau du boss que sortira la prochaine ouverture ; −1 : aucun. */
	int32 NextBreachBoss() const;
	float FanalHealth(EBSPvpTeam Team) const { return Fanals[BSPvpTeams::Index(Team)].Hp; }
	float FanalRatio(EBSPvpTeam Team) const;
	float WeightedAlive(EBSPvpTeam Zone) const;
	float ThresholdNow() const;
	float Pressure(EBSPvpTeam Zone) const;
	/** Places libres dans la moitié. */
	int32 Room(EBSPvpTeam Zone) const;
	float RancuneOf(EBSPvpTeam Team) const { return State.GetRancune(Team); }
	int32 TierOf(EBSPvpTeam Team) const { return State.GetTier(Team); }
	int32 WaveOf(EBSPvpTeam Zone) const { return Pacer.Wave(Zone); }
	TArray<FBSPvpMenuEntry> Menu(EBSPvpTeam Team) const;
	const FBSPvpPending& Pending(EBSPvpTeam Team) const { return Pendings[BSPvpTeams::Index(Team)]; }
	const TArray<FBSPvpCurse>& Curses(EBSPvpTeam Team) const { return CurseLists[BSPvpTeams::Index(Team)]; }
	float CurseLeft(EBSPvpTeam Team, const FString& Kind) const;
	const TArray<FBSPvpGift>& Gifts() const { return GiftList; }
	/** Part de mèche restante d'un cadeau (1 → 0). */
	float FuseRatio(const FBSPvpGift& Gift) const;
	const TArray<FBSPvpMonster>& Monsters() const { return Alive; }
	const FBSPvpMonster* FindMonster(int32 Id) const;
	const TArray<FBSPvpHero>& Heroes() const { return Party; }
	const FBSPvpHero* FindHero(int32 Slot) const;
	const FBSPvpMatchStats& Stats() const { return Summary; }
	bool IsBossAlive() const { return bBoss; }
	float BossHealth() const { return BossHp; }
	float BossMaxHealth() const { return BossMax; }
	float BossDamage(EBSPvpTeam Team) const { return BossDealt[BSPvpTeams::Index(Team)]; }
	/** Délai de réapparition du héros (s), Brèche et mort subite comprises. */
	float RespawnSeconds(int32 Slot) const;
	FVector2D RespawnPoint(int32 Slot) const;
	bool IsDefended(EBSPvpTeam Team) const;
	int32 TeamCount(EBSPvpTeam Team) const;
	const FBSPvpMatchSetup& GetSetup() const { return Setup; }

	// Partie en ligne (BSPvpMirror.cpp)
	/** Hôte : l'état à montrer aux invités, au tick Tick. */
	FBSPvpMirrorState ReadMirror(int64 Tick) const;
	/** Cet évènement se raconte aux invités ; les autres se lisent dans l'état, les monstres et les héros. */
	static bool IsTold(EBSPvpEventType Type);
	/** Invité : suit la partie de l'hôte. Dès le premier appel, plus aucune règle ne se joue ici. */
	void FollowMirror(const FBSPvpMirrorState& Told);
	/** Invité : amène l'horloge au tick affiché ; annonce lui-même les Brèches. */
	void GlideTo(double Tick);
	/** Les Brèches sont-elles ouvertes à ce tick de l'hôte ? Sert au héros prédit, en avance sur ce qui est affiché. */
	bool BreachOpenAt(double Tick) const;
	/** Invité : évènement raconté par l'hôte, rendu par TakeEvents. */
	void HearFact(const FBSPvpEvent& Fact);
	/** Invité : monstres vus, pour les flèches et les noms. */
	void ShowMonsters(const TArray<FBSPvpMonster>& Seen);
	/** Invité : demandes d'envoi à porter à l'hôte. */
	TArray<FBSPvpAsk> TakeAsks();
	bool IsMirror() const { return bMirror; }
	/** Un joueur parti laisse sa place à un bot, ou la reprend : l'IA d'envoi suit. */
	void SetAutoSend(EBSPvpTeam Team, bool bAuto) { Setup.bAutoSend[BSPvpTeams::Index(Team)] = bAuto; }

	/** Photographie pour les pilotes des bots ; identifiants : monstre = Id, héros = HeroIdBase + emplacement. */
	FBSPvpSensed Sense(const FVector2D& BossAt, float BossRadiusM) const;
	static constexpr int32 HeroIdBase = 1000000;
	static constexpr int32 FanalIdBase = 2000000;
	static constexpr int32 BossTargetId = 3000000;

private:
	struct FFanal
	{
		float Hp = 0.f;
		/** Horloge de sa chute ; négatif tant qu'il tient. */
		float FellAt = -1.f;
	};
	struct FAnnounced
	{
		FBSPvpMonster Monster;
		float Left = 0.f;
	};
	struct FWaveTrack
	{
		EBSPvpTeam Zone = EBSPvpTeam::Rouge;
		int32 Wave = 0;
		int32 AliveCount = 0;
		float Sum = 0.f;
		float Start = 0.f;
		bool bDone = false;
	};
	struct FVictim
	{
		int32 Slot = 0;
		FBSPvpDuelVictim Duel;
		float HpSeen = 0.f;
	};

	FBSPvpEvent& Emit(EBSPvpEventType Type);
	FBSPvpPacerInput PacerInput(const IBSWaveGround& Ground, const TArray<FVector2D>& Hazards);
	void PlayPacer(const FBSPvpPacerOutput& Out);
	void StepAnnounced(float Dt);
	void Announce(const FBSPvpMonster& Monster);
	int32 AnnouncedIn(EBSPvpTeam Zone, bool bNativeOnly) const;
	void StepBreaches(float T);
	void ReturnInvaders();
	void StepOverflow(float T, float Dt);
	void LoseFanal(EBSPvpTeam Team, float Amount, float T);
	void StepCurses(float T);
	void StepGifts(float T);
	void StepPending(float T);
	void WatchRancune();
	void AutoSend(float T);
	void CheckEnd(float T);
	void Finish(EBSPvpWinner InWinner, const FString& Reason);
	FBSPvpSendResult Request(EBSPvpTeam Team, const FString& Kind, const FString& Affix, int32 BySlot, bool bConfirmed);
	FBSPvpSendResult Refuse(EBSPvpTeam Team, const FString& Kind, EBSPvpRefusal Reason);
	void LaunchMonsters(EBSPvpTeam Team, const FString& Kind, const FString& Affix, const FBSPvpSendResult& Sent);
	void DropGift(EBSPvpTeam Team, int32 Tier, float T);
	void ExplodeGift(int32 Index);
	int32 GiftFit(EBSPvpTeam Target, int32 Count) const;
	void OpenBoss(int32 Slot);
	void WithdrawBoss();
	bool IsDueling() const;
	float SuddenElapsed() const;
	float ReadyIn(EBSPvpTeam Team, const FString& Kind) const;
	float AvgLevel(EBSPvpTeam Team) const;
	int32 BiggestTeam() const;
	/** Vague qui sert aux prix de Team : celle de la moitié adverse, au moins 1. */
	int32 PriceWave(EBSPvpTeam Team) const;
	void ReleaseNative(const FBSPvpMonster& Monster, float Value);
	FVictim& VictimFor(int32 Slot);

	FBSPvpMatchSetup Setup;
	FBSRngStreams Rng;
	FBSPvpWavePacer Pacer;
	FBSPvpMatchState State;
	FBSPvpMatchStats Summary;
	TArray<FBSPvpEvent> Events;
	TArray<FBSPvpHero> Party;
	TArray<FBSPvpMonster> Alive;
	TArray<FAnnounced> Announced;
	TArray<FWaveTrack> Tracks;
	TArray<FVictim> Victims;
	/** En double : un pas de 1/60 s ajouté 72 000 fois ne décale pas les Brèches. */
	double ClockS = 0.0;
	int32 TickCount = 0;
	int32 NextId = 1;
	bool bWavesBegun = false;
	float TierTimer = 0.f;
	FBSBreachState Breaches;
	float ReturnAt = -1.f;
	bool bSudden = false;
	bool bFinished = false;
	EBSPvpWinner Winner = EBSPvpWinner::Nul;
	FString EndReason;
	FFanal Fanals[2];
	FBSFanalHitLimiter HitLimiters[2];
	float LastSend[2] = {-1.0e9f, -1.0e9f};
	TArray<FBSPvpNamed> LastKind[2];
	int32 SendIndex[2] = {0, 0};
	float AutoLast[2] = {-1.0e9f, -1.0e9f};
	int32 AutoCount[2] = {0, 0};
	int32 AutoHeavyBreach[2] = {-1, -1};
	FBSPvpPending Pendings[2];
	TArray<FBSPvpCurse> CurseLists[2];
	TArray<FBSPvpGift> GiftList;
	float RancuneSeen[2] = {0.f, 0.f};
	bool bBoss = false;
	float BossHp = 0.f;
	float BossMax = 0.f;
	float BossDealt[2] = {0.f, 0.f};
	EBSPvpWinner BossLast = EBSPvpWinner::Nul;
	TArray<int32> BossSlots;
	int32 AddsCalled = 0;

	static constexpr int32 TickHz = 60;
	double MirrorClockAt(double Tick) const;
	bool bMirror = false;
	bool bGlided = false;
	int64 MirrorTick = 0;
	double MirrorClock = 0.0;
	float MirrorWeight[2] = {0.f, 0.f};
	TArray<FBSPvpMirrorState::FLine> MirrorMenu[2];
	TArray<FBSPvpAsk> Asks;
};
