#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PvP/BSDebordementLayout.h"
#include "PvP/BSPvpBotPilot.h"
#include "PvP/BSPvpDesk.h"
#include "PvP/BSPvpForge.h"
#include "PvP/BSPvpItemsRig.h"
#include "PvP/BSPvpLobby.h"
#include "PvP/BSPvpMatch.h"
#include "Waves/BSWaveTables.h"
#include "Waves/BSWaveWorld.h"
#include "BSPvpDirector.generated.h"

class ABSBossBase;
class ABSEnemyBase;
class ABSPvpArena;
class ABSPvpFanal;
class ABSPvpGift;
class ACharacter;
class IBSPvpWitness;
class UBSMatchHeroRig;
class UBSProgressionSubsystem;
class UBSPvpHeroTag;
class UBSPvpTeamOutline;
class USpotLightComponent;
struct FBSHitPacket;
struct FBSMatchHit;

/** Un combattant de la partie : joueur ou bot. */
struct BESTSLAYER_API FBSPvpFighter
{
	int32 Slot = 0;
	EBSPvpTeam Team = EBSPvpTeam::Rouge;
	FString HeroId;
	bool bBot = true;
	/** Son joueur est coupé et peut revenir : un bot tient le héros, sans choisir ses cartes ni dépenser son or. */
	bool bRelief = false;
	/** Mené par un bot, pour de bon ou en attendant. */
	bool IsDriven() const { return bBot || bRelief; }
	TWeakObjectPtr<ACharacter> Body;
	TWeakObjectPtr<UBSMatchHeroRig> Rig;
	TWeakObjectPtr<UBSPvpHeroTag> Badge;
	FBSPvpBotPilot Pilot;
	FBSPvpBotKit Kit;
	bool bDown = false;
	/** Horloge de la partie à laquelle il revient. */
	float BackAt = 0.f;
	/** Monstres vaincus (écran de fin). */
	int32 Kills = 0;
	/** Dernier coup du boss commun, pas encore compté : il l'est au pas suivant, avant l'éventuelle mort du boss. */
	float BossDealt = 0.f;
};

/**
 * Directeur d'une partie de Débordement dans le moteur (portage de `debordement_director.gd`, `centre_boss.gd` et
 * `pvp_bot_driver.gd` ; GDD multijoueur-pvp D2, D3, D5). Les règles sont dans FBSPvpMatch : il relève le monde, avance
 * la partie à pas fixe (1/60 s) et joue ses évènements (apparitions, sons, lumières, retours des héros). Il pilote aussi
 * les bots, avec les mêmes commandes qu'un joueur. Serveur seul ; il ignore l'interface, qui le lit.
 *
 * Usage (ABSPvpGameMode) : SpawnActorDeferred au centre de l'arène, poser Seats, Seed et Arena, FinishSpawning.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSPvpDirector : public AActor
{
	GENERATED_BODY()
	friend class FBSPvpItemsRig;

public:
	ABSPvpDirector();
	virtual ~ABSPvpDirector() override;

	/** Combattants, choisis au salon. Le joueur local garde le pion que son contrôleur possède. */
	TArray<FBSPvpSeat> Seats;
	int64 Seed = 1;
	TWeakObjectPtr<ABSPvpArena> Arena;
	/** Emplacement du joueur de cette machine : couleurs relatives, sons d'équipe. */
	int32 LocalSlot = 1;
	/** Le héros du joueur est mené par un bot (partie de contrôle, -BSAutoPlay). */
	bool bAutoLocal = false;
	/** Horloge de départ (s) : montre une Brèche ou la fin sans attendre (option « BSPvpClock »). */
	float ClockOffsetS = 0.f;

	/** Partie en cours ou finie ; nullptr tant que les héros ne sont pas prêts. */
	FBSPvpMatch* GetMatch() const { return Match.Get(); }
	const TArray<FBSPvpFighter>& GetFighters() const { return Fighters; }
	const FBSPvpFighter* FindFighter(int32 Slot) const;
	const FBSPvpFighter* Local() const { return FindFighter(LocalSlot); }
	EBSPvpTeam LocalTeam() const { return BSPvpTeams::ForSlot(LocalSlot); }
	/** Erreur qui empêche la partie, écrite pour le journal ; vide sinon. */
	const FString& GetFailure() const { return Failure; }
	/** Évènements joués depuis le dernier appel, pour le HUD. */
	TArray<FBSPvpEvent> TakeHudEvents();
	/** Chez l'hôte : objets de chacun et états encore portés, marqués bOn, pour un joueur qui arrive ou revient. */
	TArray<FBSPvpEvent> RecallItems() const;
	/** Transformations gagnées par le joueur de ce poste depuis le dernier appel. */
	TArray<FBSTransformationDef> TakeForms();
	ABSBossBase* GetBoss() const { return Boss.Get(); }
	ABSPvpFanal* GetFanal(EBSPvpTeam Team) const { return Fanals[BSPvpTeams::Index(Team)].Get(); }
	/** Monstre de la partie qui correspond à un corps ; nullptr s'il n'est pas de la partie. */
	const FBSPvpMonster* MonsterOf(const ABSEnemyBase& Enemy) const;
	struct FBody
	{
		int32 Id = 0;
		TWeakObjectPtr<ABSEnemyBase> Enemy;
	};
	const TArray<FBody>& GetBodies() const { return Bodies; }
	/** Forges des combattants (écran du joueur, poste distant). */
	FBSPvpForge& Forges() { return Smiths; }
	/** Cartes, bourse et forge du joueur de ce poste : tout ce que le HUD demande passe par là. */
	virtual IBSPvpDesk& Desk();
	/** En ligne : vraie origine du coup reçu il y a AgeS secondes. Faux : celle que le héros a sentie est la bonne. */
	virtual bool HurtOrigin(float AgeS, FVector& Out) const { return false; }

	/** Couleur relative au joueur de cette machine. */
	FLinearColor TeamColor(EBSPvpTeam Team) const;
	/** Partie finie : cache combattants, monstres, boss et cadeaux, éteint contours et malédictions. L'écran de fin a sa scène. */
	void ClearCourt();
	/** Durée de chute d'un Fanal abattu (s de jeu). */
	float GetCollapseS() const { return Setup.Match.FanalLook.CollapseS; }

	/** Le joueur quitte : l'équipe adverse gagne. */
	virtual void Abandon();

	/** Partie en ligne : prévenu de tout ce qui se joue ici. À retirer avant de mourir. */
	IBSPvpWitness* Witness = nullptr;
	/** Joueur distant coupé (vrai) ou revenu (faux). */
	void SetRelief(int32 Slot, bool bOn);
	/** Joueur distant parti pour de bon : un bot prend sa place, cartes, forge et envois compris. */
	void SetBot(int32 Slot);

	/** Partie en ligne : tant que quelqu'un charge, l'horloge attend et personne ne bouge. */
	void SetHold(bool bOn) { bHold = bOn; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Joue ce que la partie vient de dire, puis le raconte au HUD et au témoin. */
	void PlayAll(const TArray<FBSPvpEvent>& Events);
	/** Une équipe sans aucun joueur laisse son économie à l'IA d'envoi. */
	bool HasPlayer(int32 Team) const;
	struct FMark
	{
		int32 Id = 0;
		TWeakObjectPtr<class ABSMatchMarker> Mark;
	};

	bool LoadRules();
	virtual void SeatFighters();
	virtual bool TryStart();
	void WireFighter(FBSPvpFighter& F);
	virtual void Step(float Dt);
	void ReadHeroes();
	void ReadMonsters();
	void ReadBoss();
	void WatchDeaths();
	void TouchGifts();
	void DriveBots();
	void PickBotCards();
	void TickForge(float Dt);
	/** Transformation d'un des quatre : effet sur le héros, lueur que tous voient. */
	void TakeForm(int32 Slot, const FBSTransformationDef& Form);
	/** Achat fait à la forge : gerbe sur l'arme, vibration pour le joueur. */
	void ShowForged(int32 Slot, bool bGreat);
	/** Vague finie chez Team, nettoyée ou débordée : le butin au sol rejoint l'équipe, la prime tombe. */
	void EndWave(EBSPvpTeam Team, int32 Wave);
	/** Butin de Source pour chaque combattant de Team ; Feet : au sol pour un joueur, nul : droit dans la bourse. */
	void PayLoot(EBSPvpTeam Team, const FString& Source, int32 Wave, const FString& Affix = FString(), const FVector* Feet = nullptr);
	virtual void Play(const FBSPvpEvent& E);
	void SpawnMonster(const FBSPvpMonster& M);
	void DropGift(const FBSPvpEvent& E);
	void BlastGift(const FBSPvpEvent& E);
	void SetCurse(EBSPvpTeam Team, const FString& Kind, bool bOn);
	void Burden(FBSPvpFighter& F, bool bOn);
	void SpawnBoss(const FBSPvpEvent& E);
	void SinkBoss(float Dt);
	/** GuardS : protection de la nouvelle vie, que les éclats autour de lui montrent (0 : simple retour chez lui). */
	void ReturnHome(FBSPvpFighter& F, const FVector2D& At, float GuardS = 0.f);
	void Revive(FBSPvpFighter& F);
	void Finish(const FBSPvpEvent& E);
	void Publish();
	void SyncDuels();
	float WeighDuel(const FBSHitPacket& Packet, int32 AttackerSlot, bool bUltimate, bool bEmpowered);
	void NoteHit(int32 Slot, const FBSMatchHit& Hit);
	/** Objet de duel pris ou en action : effet et son, chez l'hôte comme chez l'invité. */
	void ShowItem(const FBSPvpEvent& E);
	/** Redessine les états portés : bouclier, écorce, dash chargé, héros alourdi. */
	void StepItemAuras(float Dt);
	/** Un état porté remplace le même état sur le même héros. */
	void WearAura(int32 Slot, const FString& Kind, float Seconds, int32 By, const FString& Item);
	bool HasAura(int32 Slot, const TCHAR* Kind) const;
	FBSPvpFighter* Fighter(int32 Slot);
	FVector FloorAt(const FVector2D& Point) const;
	FVector2D GroundOf(const AActor& Body) const;
	/** La Brume couvre la moitié du joueur. */
	bool bFogged = false;
	void Sound(const TCHAR* EventId) const;
	void SoundAt(const TCHAR* EventId, const FVector& At) const;

	UFUNCTION() void HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero);
	UFUNCTION() void HandleBossDied();
	UFUNCTION() void HandleBossAdds(ABSBossBase* Caller, FName Type, const TArray<FVector>& Points);

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<USceneComponent> Center;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<USpotLightComponent> PitSpot;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<UBSPvpTeamOutline> Outline;

	TUniquePtr<FBSPvpMatch> Match;
	TUniquePtr<FBSWaveWorldGround> Ground;
	/** Copie qui vit autant que Ground. */
	FBSWaveTables Tables;
	FBSPvpMatchSetup Setup;
	TArray<FBSPvpFighter> Fighters;
	TArray<FBody> Bodies;
	TArray<FMark> Marks;
	TArray<TWeakObjectPtr<ABSPvpGift>> Gifts;
	TWeakObjectPtr<ABSPvpFanal> Fanals[2];
	TWeakObjectPtr<ABSBossBase> Boss;
	TWeakObjectPtr<ABSBossBase> Leaving;
	TWeakObjectPtr<UBSProgressionSubsystem> Progress;
	TArray<FBSPvpEvent> HudEvents;
	FBSPvpForge Smiths;
	/** Créé au premier appel de Desk ; se sert de Smiths, donc déclaré après. */
	TUniquePtr<IBSPvpDesk> Counter;
	FBSPvpWavePay WavePay;
	struct FItemAura
	{
		int32 Slot = 0;
		FString Kind;
		float Left = 0.f;
		/** Qui l'a posée, et avec quel objet. */
		int32 By = 0;
		FString Item;
	};
	TArray<FItemAura> ItemAuras;
	float AuraTime = 0.f;
	float AuraNext = 0.f;
	/** Objets de duel ; fermé chez l'invité, qui n'en reçoit que les évènements. */
	FBSPvpItemsRig DuelItems{*this};
	TArray<FBSTransformationDef> Forms;
	FRandomStream CritRolls;
	FString Failure;
	float RespawnGuardS = 2.f;
	double Backlog = 0.0;
	float Waited = 0.f;
	int32 Steps = 0;
	float SpotNow = 0.f;
	bool bBossFell = false;
	bool bBossLull = false;
	bool bSpotOn = false;
	float LeaveAge = 0.f;
	/** Heure réelle de fin du ralenti final ; négatif : aucun. */
	double SlowUntil = -1.0;
	bool bEnded = false;
	bool bRulesRead = false;
	bool bHold = false;
	bool bHeld = false;
};
