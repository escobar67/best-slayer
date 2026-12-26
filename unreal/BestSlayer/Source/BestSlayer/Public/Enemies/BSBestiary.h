#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSBestiaryBrains.h"
#include "Enemies/BSEnemyBase.h"
#include "Hero/Control/BSHeroKitPort.h"
#include "BSBestiary.generated.h"

struct FBSEnemyCue;

/**
 * Corps commun de l'Arpenteur, du Bourdon et du Glaneur : il fait tourner leur cerveau (BSBestiaryBrains.h), dessine les zones
 * du coup en cours, frappe avec les mêmes, et les annonce à l'invité. Le type pose Mind dans son constructeur.
 */
UCLASS(Abstract)
class BESTSLAYER_API ABSBestiaryFoe : public ABSEnemyBase
{
	GENERATED_BODY()

public:
	ABSBestiaryFoe();

	EBSBestiaryAttack GetAttack() const { return Mind ? Mind->GetAttack() : EBSBestiaryAttack::None; }
	/** Invité : coup annoncé par l'hôte. From : départ de la zone (cm) ; Span : jusqu'à son bout. */
	virtual void FollowAttack(EBSBestiaryAttack Kind, const FVector& From, const FVector& Span, float WarnS);
	/** Invité : jauge ou charge reçue de l'hôte. From : d'où vole la pièce ; FlightS nul : rien ne vole. */
	virtual void FollowGauge(int32 Value, const FVector& From, float FlightS) {}

	virtual FString StepBodyClip(bool bFinished, bool& bOutHold, bool& bOutLoop) override;
	virtual TArray<FBSAttackZone> DangerZones() const override { return Mind && !IsDead() ? Mind->Dangers(Phase, GetFeet(), Forward()) : TArray<FBSAttackZone>(); }

protected:
	virtual FVector Think(float Dt) override { return RunBrain(*Mind, Dt); }
	virtual void FillSense(FBSEnemySense& Sense) override;
	virtual bool SenseLineOfSight(bool bDecisionTick) override;
	virtual void PerformAction(const FBSEnemyIntent& Intent) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const override;

	/** Part des dégâts du type que porte le coup en cours. */
	virtual float AttackDamageMult() const { return Mind->Current().DamageMult; }
	/** Part de PV prise par ses coups à un Élite. */
	virtual float EliteFoeShare() const { return 0.25f; }
	/** Héros à qui reviennent les ennemis qu'il blesse ; nul : personne. */
	virtual AActor* StrikeCredit() const { return nullptr; }
	/** Le coup est parti (Élite : flaque, entaille). At : milieu de la zone. */
	virtual void OnStruckOut(const FVector& At) {}
	/** Blesse et étourdit les autres ennemis dans Zones ; Share : part de leurs PV max. Renvoie combien. */
	int32 HurtFoes(const TArray<FBSAttackZone>& Zones, float Share, float KnockbackMS, float StunS, AActor* Credit, FName Tag);
	/** Invité : il passe d'une phase à l'autre. */
	void FollowStep(EBSEnemyPhase Before, EBSEnemyPhase After);
	/** Image et son du coup, chez l'hôte comme chez l'invité. */
	virtual void ShowStrike();
	/** Annonce à garder à l'écran hors d'un coup (débris en vol). */
	virtual bool NeedsOmen() const { return false; }
	void SendGauge(int32 Value, const FVector& From, float FlightS);
	/** Redit la jauge de temps en temps : un invité entré en cours de partie n'a pas vu ses changements. */
	void RemindGauge(int32 Value, float Dt);
	/** Pièces du modèle montrées une à une : os « Prefix1 » à « Prefix5 ». */
	void ShowSteps(int32 Count) { WantedSteps = Count; }
	/** Os d'où part l'effet, ou ce point au-dessus des pieds si le modèle manque. */
	FVector BoneOr(FName Bone, float UpCm) const;

	FBSBestiaryBrain* Mind = nullptr;
	/** Coup qui joue ses propres clips : « Clip_windup » puis « Clip ». Les autres suivent l'animateur commun. */
	EBSBestiaryAttack ClipAttack = EBSBestiaryAttack::None;
	const TCHAR* Clip = TEXT("");
	const TCHAR* StepBones = nullptr;

private:
	void OpenFloor(const FVector& At, float ReachCm) const;
	void ApplySteps();
	mutable FBSFloorPatch Floor;
	float SinceGaugeS = 0.f;
	bool bSees = true;
	int32 WantedSteps = 0;
	int32 AppliedSteps = -1;
	/** Clip propre en cours : 0 aucun, 1 préparation, 2 coup. */
	int32 ClipStage = 0;
	/** Invité : coup annoncé avant que sa préparation arrive. */
	bool bTold = false;
};

/**
 * Arpenteur : grand compas à pointes sèches qui marche sur ses deux aiguilles. Il mesure les esquives : une entaille de Faille
 * s'ouvre sur le tracé exact de la dernière. À travers la horde, c'est la horde qui paie.
 */
UCLASS()
class BESTSLAYER_API ABSArpenteur : public ABSBestiaryFoe
{
	GENERATED_BODY()

public:
	ABSArpenteur();
	virtual void FollowAttack(EBSBestiaryAttack Kind, const FVector& From, const FVector& Span, float WarnS) override;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnStep(float Dt) override;
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const override;
	virtual AActor* StrikeCredit() const override { return Brain.GetAttack() == EBSBestiaryAttack::Trace ? Dashed.Get() : Target.Get(); }
	virtual float EliteFoeShare() const override { return Brain.T.EliteFoeShare; }

	FBSArpenteurBrain Brain;

private:
	/** Un autre Arpenteur, prêt lui aussi, tient déjà ce tracé : une esquive, une entaille. */
	bool IsTaken(const FVector& From, const FVector& To) const;
	struct FWatched
	{
		TWeakObjectPtr<AActor> Hero;
		FBSHeroKitPort Kit;
		FBSDashWatch Watch;
		bool bSeen = false;
	};
	TArray<FWatched> Watched;
	/** Héros dont il a mesuré l'esquive ; pointé, c'est sa cible. */
	TWeakObjectPtr<AActor> Dashed;
};

/**
 * Bourdon : cloche de fonderie qui marche. Chaque coup reçu la fait monter ; au cinquième, la note part en cône :
 * elle blesse et repousse le héros, elle étourdit la horde. On la calme en se taisant, et le premier coup dans le silence porte plus.
 */
UCLASS()
class BESTSLAYER_API ABSBourdon : public ABSBestiaryFoe
{
	GENERATED_BODY()

public:
	ABSBourdon();
	virtual void FollowGauge(int32 Value, const FVector& From, float FlightS) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	/** Elle tremble à mesure qu'elle monte. */
	virtual float StepBodyLift(float Dt) override;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnStep(float Dt) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void OnStruck(AActor* Source, FName Tag, float KnockbackMS, const FVector& From, bool bArea) override;
	virtual float IncomingMultiplier(const FVector& From, bool bArea) const override;
	virtual bool IsWindupInterruptible() const override { return Brain.GetAttack() != EBSBestiaryAttack::Overload; }
	virtual AActor* StrikeCredit() const override { return Brain.GetAttack() == EBSBestiaryAttack::Overload ? Ringer.Get() : nullptr; }
	virtual float EliteFoeShare() const override { return Brain.T.EliteFoeShare; }
	/** Fêlures et note ; Rung : coups encaissés. */
	void ShowRung(int32 Rung);
	/** Coup d'un héros, entendu avant d'être appliqué : jauge, silence, et part des dégâts qui passe (Heard). */
	void HearBlow(const FBSHitPacket& Packet);
	/** Le coup entendu est appliqué. */
	void EndBlow() { Heard = -1.f; }

	FBSBourdonBrain Brain;

private:
	/** Coup porté dans le silence : la cloche tinte clair et lâche un éclat. */
	void ShowSilence(const FVector& From) const;

	TWeakObjectPtr<AActor> Ringer;
	/** Part qui passe du coup en cours d'application ; négative hors d'un coup de héros. */
	float Heard = -1.f;
	int32 ShownRung = 0;
	int32 ShownCracks = 0;
	float TrembleS = 0.f;
};

/**
 * Glaneur : il suit la horde avec une hotte de fer et ramasse ce qu'elle laisse en mourant. Chargé, il pare devant et déverse tout sur
 * le héros. Un coup lourd dans le dos, un étourdissement ou sa mort renversent la hotte sur ses voisins.
 */
UCLASS()
class BESTSLAYER_API ABSGlaneur : public ABSBestiaryFoe
{
	GENERATED_BODY()

public:
	ABSGlaneur();
	virtual void FollowGauge(int32 Value, const FVector& From, float FlightS) override;
	int32 GetLoad() const { return Brain.GetLoad(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void FillSense(FBSEnemySense& Sense) override;
	virtual void OnStep(float Dt) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void OnDeath(bool bByDamage) override;
	virtual void OnStruck(AActor* Source, FName Tag, float KnockbackMS, const FVector& From, bool bArea) override;
	virtual float IncomingMultiplier(const FVector& From, bool bArea) const override;
	virtual float AttackDamageMult() const override { return Brain.DamageMult(); }
	virtual float EliteFoeShare() const override { return Brain.T.EliteFoeShare; }
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const override;
	virtual bool NeedsOmen() const override { return Flying.Num() > 0; }
	/** Quelqu'un meurt : l'hôte seul ramasse. */
	virtual void HearDeath(const FBSEnemyCue& Cue);
	/** Débris en vol, à chaque pas ou à chaque image. */
	void StepFlying(float Dt);
	void ShowSpill(int32 Pieces);

	FBSGlaneurBrain Brain;

private:
	/** Hotte renversée : ses pièces tombent sur ses voisins. */
	void SpillOut();
	/** Cosinus entre son regard et la direction d'où vient le coup. */
	float FacingDot(const FVector& From) const;
	struct FFlying { FVector From = FVector::ZeroVector; float Age = 0.f; float LifeS = 0.7f; };
	TArray<FFlying> Flying;
	FDelegateHandle DeathHandle;
	bool bAlliesNear = false;
	int32 ShownLoad = 0;
};
