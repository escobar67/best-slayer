#pragma once

#include "Bosses/BSBossBase.h"
#include "CoreMinimal.h"
#include "BSContremaitre.generated.h"

class ABSEnemyBase;

/** Étapes du Grappin. */
UENUM(BlueprintType)
enum class EBSHookStep : uint8
{
	None,
	/** Le crochet part en ligne droite. */
	Fly,
	/** Héros accroché, tiré devant le boss. */
	Pull,
	/** Coup de pilon sur le héros tiré : on en sort au dash. */
	Slam,
	/** Raté : crochet planté, le boss reste ancré (fenêtre de punition). */
	Anchored
};

/**
 * Le Contremaître (GDD Boss scriptés, refonte 2026-11-18 ; reprise de contremaitre.gd) : « le chantier te tombe dessus ».
 *  - Grappin (hook) : couloir rouge, le crochet part. Touché : tiré devant lui puis coup de pilon. Raté : il reste ancré.
 *  - Marche du pilon (pilon) : impacts successifs devant lui, il avance entre chaque ; le dernier lance une onde à SAUTER.
 *  - Moulinet (chain) : la chaîne balaie une couronne à ras du sol ; se coller à lui, sortir, ou sauter.
 *  - Coulée (furnace, phase 2) : couloirs de fonte en étoile, puis essoufflé, fourneau ouvert (dégâts subis ×).
 *  - Bélier (ram) : couloir jusqu'au mur, il traverse l'arène ; au mur, onde à sauter puis coincé. Phase 2 : deux charges.
 *  - Chute de la presse (leap, phase 2) : saut très haut, retombe sur la zone qui suivait le héros, onde à sauter.
 * Phase 2 à 50 % : il siffle des Faucheurs, le pilon frappe une fois de plus, un grappin raté peut finir en moulinet.
 * Toutes les valeurs viennent de bosses.json > contremaitre > attacks.
 */
UCLASS()
class BESTSLAYER_API ABSContremaitre : public ABSBossBase
{
	GENERATED_BODY()

public:
	ABSContremaitre();

	/** Classes des renforts par type de enemies.json (faucheur → BP_Faucheur). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Boss")
	TMap<FName, TSubclassOf<ABSEnemyBase>> AddClasses;

	/** Grappin : étape, et point où se trouve le crochet (le Blueprint y amène la chaîne du modèle). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") EBSHookStep GetHookStep() const { return HookStep; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetHookPoint() const { return HookPoint; }
	/** Moulinet : bout de la chaîne, au bord extérieur de la couronne, à ras du sol. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetWhirlPoint() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool IsWhirling() const { return State == EBSBossState::Active && CurrentAttack == TEXT("chain"); }
	/** Coulée : directions des couloirs, et avancement de la fonte (0..1 de burn_time écoulé). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") TArray<FVector> GetFurnaceLanes() const { return Lanes; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetFurnaceFlow() const;

protected:
	virtual void OnBossSetup() override;
	virtual void OnWindupStart(FName AttackId) override;
	virtual void WindupTick(float T, float Dt, const FVector& ToTarget) override;
	virtual bool OnRelease(FName AttackId) override;
	virtual FVector ActiveTick(float Dt) override;
	virtual void BossTick(float Dt) override;
	virtual FVector IdleMove(const FVector& ToTarget, float DistCm) override;
	virtual void CleanupEffects() override;
	virtual void OnPhaseEntered(int32 NewPhase) override;
	virtual float IncomingMultiplier() const override;
	virtual void OnRiposteStart(FName AttackId) override;
	virtual float OnRiposteDone(FName AttackId) override;
	virtual void OnHeroHit(AActor* Hero, float Applied, FName Tag) override;

	/** Le crochet part (Fly), revient ou se plante. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnHook(EBSHookStep Step, FVector Point);
	/** Coulée : la fonte jaillit en étoile depuis ses pieds (couleur molten_color, front en flow_time s). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnFurnace(const TArray<FVector>& LaneDirs, float StartCm, float LengthCm, float WidthCm, FLinearColor Molten, float FlowS);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnFurnaceEnd();
	/** Bélier : départ (jet de vapeur) et choc contre le mur (éclats, poussière, étincelles). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnRamStart(FVector Direction);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnRamCrash(FVector WallPoint, FVector Normal);
	/** Phase 2 : il se retourne contre le mur et vise de nouveau (préparation courte, l'état reste « actif »). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnRamRetarget(FVector Direction, float WindupS);
	/** Chute de la presse : sifflement de la masse qui tombe, juste avant le contact. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnLeapWhistle(FVector Ground);

	virtual float FollowUpWindupS(FName From, FName To) const override;

private:
	// Grappin
	void TickHook(float Dt);
	void SetHookStep(EBSHookStep Step);
	void EndHook(bool bChainNext);
	// Marche du pilon
	FVector PilonTarget() const;
	void PilonStrike();
	FVector TickPilon(float Dt);
	// Moulinet
	void TickChain(float Dt);
	// Coulée
	void Burn(float Amount, float KnockbackMS);
	/** Essoufflé, fourneau ouvert pendant Seconds (Coulée, Purge). */
	void Spend(float Seconds);
	/** Phase 2 : les rigoles de la dernière Coulée se rallument sous un grand choc (attaque « gutters »). */
	void Relight();
	// Bélier
	void AimRam();
	float WallDistanceM(const FVector& Dir) const;
	void StartRamRun();
	FVector TickRam(float Dt);
	void RamCrash();
	void RestoreCollision();
	// Chute
	FVector LeapTarget() const;
	void TickLeap(float Dt);

	FVector GroundAt(const FVector& P) const { return FVector(P.X, P.Y, FeetLocation().Z); }

	// Grappin
	EBSHookStep HookStep = EBSHookStep::None;
	FVector HookDir = FVector::ForwardVector;
	FVector HookFrom = FVector::ZeroVector;
	FVector HookPoint = FVector::ZeroVector;
	float HookDist = 0.f;
	float StepTime = 0.f;
	TWeakObjectPtr<AActor> Hooked;
	int32 HookZone = 0;
	/** Coop : coups portés au boss par les alliés du héros accroché. */
	int32 CutHits = 0;
	/** Attente avant le pilon qui suit le grappin (s) : plus longue à plusieurs. */
	float SlamWait = 0.5f;
	// Pilon
	int32 PilonDone = 0;
	float PilonWait = 0.f;
	float PilonSpan = 0.5f;
	FVector PilonCenter = FVector::ZeroVector;
	int32 PilonZone = 0;
	// Moulinet
	float ChainTime = 0.f;
	float ChainAngle = 0.f;
	TMap<TWeakObjectPtr<AActor>, int32> ChainHits;
	// Coulée
	TArray<FVector> Lanes;
	float BurnLeft = 0.f;
	float BurnTick = 0.f;
	float SpentLeft = 0.f;
	/** Rigoles : couloirs de la dernière Coulée, restés creusés dans le sol. */
	TArray<FBSBossStrike> Gutters;
	float GuttersRest = 0.f;
	// Bélier
	FVector RamDir = FVector::ForwardVector;
	FVector RamFrom = FVector::ZeroVector;
	/** Image du dernier contrôle de blocage (un contrôle par image : le déplacement n'a lieu qu'une fois par image). */
	uint64 RamStallFrame = 0;
	int32 RamFrames = 0;
	TEnumAsByte<ECollisionResponse> PawnResponseBeforeRam = ECR_Block;
	float RamLen = 0.f;
	bool bRamRunning = false;
	bool bRamRetarget = false;
	int32 RamLeft = 0;
	int32 RamStall = 0;
	TSet<TWeakObjectPtr<AActor>> RamHits;
	float StuckLeft = 0.f;
	bool bPassThroughPawns = false;
	// Chute
	FVector LeapFrom = FVector::ZeroVector;
	FVector LeapTo = FVector::ZeroVector;
	float LeapT = -1.f;
	bool bLeapWhistled = false;
	int32 LeapZone = 0;
};
