#pragma once

#include "Bosses/BSBossBase.h"
#include "Bosses/BSRecycleurLogic.h"
#include "CoreMinimal.h"
#include "BSRecycleur.generated.h"

class ABSEnemyBase;
class ABSRecycleurCube;
class ABSRecycleurSaw;
class UStaticMesh;

/**
 * Le Grand Recycleur (GDD design/gdd/boss-scriptes.md > Le Grand Recycleur ; reprise de grand_recycleur.gd) :
 * « l'arène devient sa mâchoire ».
 *  - Phase 1 : Griffes (claws : gauche, droite, puis la centrale + onde à sauter), Presse (press : rectangle frontal,
 *    puis mâchoire coincée), Compactage (cubes : il recrache des cubes de ferraille qui restent comme obstacles).
 *  - Phase 2 (66 %) : + Scies (saws : disques qui roulent, rebondissent, se sautent, arrêtés par les cubes), Aimant
 *    (magnet : rappelle les cubes en ligne droite, 2 cubes au moins), et des broyeurs au bord de l'arène.
 *  - Phase 3 (33 %) : + Fonte (meltdown : trois ondes de feu à sauter, puis il évacue la chaleur, exposé) et des renforts.
 * Apparition « assemble » : les morceaux volent jusqu'à lui, il se construit pièce par pièce, ses scies d'épaule montent
 * en régime, cri, carte-titre (calendrier FBSAssembleTiming, joué par le Blueprint pendant l'entrée invulnérable).
 * Toutes les valeurs viennent de bosses.json > grand_recycleur.
 *
 * Clips d'animation attendus (fil animation) : windup_<id> et attack_<id> pour claws, press, cubes, saws, magnet,
 * meltdown ; « vent » pendant l'exposition après la Fonte (ForcedClip) ; idle, walk, intro, stagger, death.
 */
UCLASS()
class BESTSLAYER_API ABSGrandRecycleur : public ABSBossBase
{
	GENERATED_BODY()

public:
	ABSGrandRecycleur();

	/** Classes des renforts par type de enemies.json (faucheur → BP_Faucheur), sans directeur de vagues. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Boss")
	TMap<FName, TSubclassOf<ABSEnemyBase>> AddClasses;
	/** Classes des cubes et des scies (Blueprints qui jouent leurs effets) ; les classes C++ par défaut. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Boss")
	TSubclassOf<ABSRecycleurCube> CubeClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Boss")
	TSubclassOf<ABSRecycleurSaw> SawClass;
	/**
	 * Nombre de morceaux qui volent jusqu'à lui à l'apparition. Dans Godot, ce sont les épaves posées dans l'arène
	 * (recycler_scraps.gd, pas encore repris) ; sans elles, une par pièce du modèle (arrival > lego > parts : 16).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Best Slayer|Présentation")
	int32 AssemblePieces = 16;

	/** Cubes posés dans l'arène (condition de l'Aimant). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") int32 GetCubeCount() const;
	/** Exposé après la Fonte (dégâts subis × meltdown > exposed_mult) : cœur à nu. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool IsExposed() const { return ExposedLeft > 0.f; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetExposedLeft() const { return ExposedLeft; }
	/** Broyeurs actifs (phase 2+), et bord intérieur du carré sûr (demi-côté, cm, autour de ArenaCenter). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool AreGrindersActive() const { return bGrinders; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetGrinderInnerEdgeCm() const;
	/** Largeur des broyeurs, du carré sûr jusqu'au bord de l'arène (cm). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetGrinderWidthCm() const { return EdgeMarginCm(); }
	/** Griffe centrale : point visé (cm) et remplissage de son télégraphe (0..1). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetFinalClawSpot() const { return CurrentAttack == FName(TEXT("claws")) && Spots.Num() > 2 ? Spots[2] : FeetLocation(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetFinalClawProgress() const { return Claw.FinalProgress(); }

	/** Scies d'épaule (rouages vivants) : régime 0..1 (montée pendant l'apparition), tours/min, parts d'étincelles et de flou. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetShoulderSawPower() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetShoulderSawRpm() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetShoulderSparkShare() const { return Spin.SparkShare(GetShoulderSawRpm()); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetShoulderBlurShare() const { return Spin.BlurShare(GetShoulderSawRpm()); }
	/** Attente (s) avant la grosse gerbe N de la scie d'épaule Index (hachage déterministe). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetShoulderSparkDelay(int32 Index, int32 Burst) const { return Spin.SparkDelay(Index, Burst); }

	/** Apparition : instants (s depuis l'apparition) de l'envol et de la pose du morceau Piece, de la pièce Part. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetPieceLiftTime(int32 Piece) const { return Timing.LiftTime(Piece, AssemblePieces); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetPieceLandTime(int32 Piece) const { return Timing.LandTime(Piece, AssemblePieces); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetPartRevealTime(int32 Part, int32 PartCount) const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetAssembleJoinTime() const { return Timing.JoinTime(AssemblePieces); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetAssembleRoarTime() const { return Timing.RoarTime(AssemblePieces); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetAssembleRevealTime() const { return Timing.RevealTime(AssemblePieces); }
	/** Secondes écoulées depuis l'apparition (horloge à pas fixe du boss). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation") float GetSecondsSinceSpawn() const { return ElapsedS; }

protected:
	virtual void OnBossSetup() override;
	virtual bool CanUseAttack(FName AttackId, float DistM) const override;
	virtual void OnWindupStart(FName AttackId) override;
	virtual void WindupTick(float T, float Dt, const FVector& ToTarget) override;
	virtual bool OnRelease(FName AttackId) override;
	virtual FVector ActiveTick(float Dt) override;
	virtual void BossTick(float Dt) override;
	virtual FVector IdleMove(const FVector& ToTarget, float DistCm) override;
	virtual void CleanupEffects() override;
	virtual float OnRiposteDone(FName AttackId) override;
	virtual void OnPincer() override;
	virtual void OnPhaseEntered(int32 NewPhase) override;
	virtual float IncomingMultiplier() const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Presse : la plaque s'abat sur le rectangle EXACT qui frappe (départ, direction, longueur, largeur en cm). Le
	 * Blueprint y joue le ressenti « press » de feedback.json > boss_impacts (son, secousse, kick), comme BP_OnImpact.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnPressSlam(FVector SlabStart, FVector SlabDir, float SlabLengthCm, float SlabWidthCm);
	/** Compactage : il recrache les cubes (un événement par cube, à son point de chute). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnCubeSpat(ABSRecycleurCube* NewCube, FVector Spot);
	/** Aimant : l'électro-aimant s'allume, les cubes rappelés partent vers lui. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnMagnetPull(const TArray<ABSRecycleurCube*>& PulledCubes);
	/** Phase 2 : les bords de l'arène deviennent des broyeurs (bandes de MarginCm, carré sûr de demi-côté InnerEdgeCm). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGrindersStart(FVector SafeCenter, float InnerEdgeCm, float MarginCm);
	/** Mort du boss : les broyeurs ralentissent et s'arrêtent. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGrindersEnd();
	/** Fonte : le cœur s'emballe et lâche ses ondes de feu (Count ondes). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnMeltdown(int32 WaveCount);
	/** Après la Fonte : il évacue la chaleur, cœur à nu, ExposedS secondes (vapeur, grille ouverte). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnVent(float ExposedS);
	/** Phase 3 : il appelle des renforts (son de sirène, trappes) ; AddCount ennemis. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnCallAdds(int32 AddCount);

private:
	struct FSawRun
	{
		TWeakObjectPtr<ABSRecycleurSaw> Actor;
		FVector Pos = FVector::ZeroVector;
		FVector Dir = FVector::ForwardVector;
		float Life = 0.f;
		float Roll = 0.f;
		/** Sa bande au sol, tenue tant qu'il lui reste du chemin annoncé (cm). */
		int32 ZoneId = 0;
		float MarkLeft = 0.f;
		/** Héros touchés : secondes avant de pouvoir être retouchés (hit_cooldown). */
		TMap<TWeakObjectPtr<AActor>, float> Cooldowns;
	};
	struct FPulledCube
	{
		TWeakObjectPtr<ABSRecycleurCube> Cube;
		TSet<TWeakObjectPtr<AActor>> Hit;
		/** Sa bande au sol, tenue jusqu'à ce qu'il arrive ou casse. */
		int32 ZoneId = 0;
	};

	// Griffes
	void TickClaws(float Dt);
	void ClawHit(const FVector& Spot, float RadiusCm, FName Feel);
	// Presse
	void PressSlam();
	// Cubes
	TArray<ABSRecycleurCube*> ValidCubes() const;
	void DropCube(const FVector& Spot);
	float CubeSizeM() const { return AttackNumber(TEXT("cubes"), TEXT("size"), 2.f); }
	// Scies
	void LaunchSaw(const FVector& Dir, int32 ZoneId);
	/** Chemin annoncé du centre d'une scie (cm). */
	float SawMarkCm() const;
	void TickSaws(float Dt);
	// Aimant
	void TickPulled(float Dt);
	// Broyeurs et renforts
	void TickGrinders(float Dt);
	void TickAdds(float Dt);
	void CallAdds();
	/** Mort : retire cubes, scies et cubes rappelés (grand_recycleur.gd > _on_death). */
	UFUNCTION() void HandleBossDied();
	/** bSilent : démontage du niveau, accessoires détruits sans effets. */
	void ClearProps(bool bSilent);

	FVector Ground(const FVector& P) const { return FVector(P.X, P.Y, FeetLocation().Z); }
	float ArenaEdgeCm() const { return BSUnits::Meters(ArenaHalfSizeM); }
	float EdgeMarginCm() const { return BSUnits::Meters(Boss.GetNumber(TEXT("edge_margin"), 4.f)); }

	/** Points de l'attaque en préparation : griffes [gauche, droite, centre], presse [direction], cubes, scies [directions]. */
	TArray<FVector> Spots;
	FBSClawSequence Claw;
	int32 FinalClawZone = 0;
	TArray<TWeakObjectPtr<ABSRecycleurCube>> Cubes;
	TArray<FPulledCube> Pulled;
	/** Bandes des scies en préparation, dans l'ordre de Spots. */
	TArray<int32> SawZones;
	/** Bandes annoncées par l'Aimant pendant sa préparation, une par cube. */
	TMap<TWeakObjectPtr<ABSRecycleurCube>, int32> MagnetZones;
	TArray<FSawRun> Saws;
	float MeltTime = 0.f;
	float MeltDuration = 0.f;
	float ExposedLeft = 0.f;
	float EdgeTick = 0.f;
	float AddsLeft = 0.f;
	bool bGrinders = false;
	float ElapsedS = 0.f;
	FBSAssembleTiming Timing;
	FBSSawSpin Spin;
	float ShoulderRpm = 720.f;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> SawMesh;
};
