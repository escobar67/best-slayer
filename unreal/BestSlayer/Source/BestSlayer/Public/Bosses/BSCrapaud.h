#pragma once

#include "Bosses/BSBossBase.h"
#include "Bosses/BSCrapaudLogic.h"
#include "CoreMinimal.h"
#include "BSCrapaud.generated.h"

class ABSCrapaudEgg;
class ABSEnemyBase;
class ABSEnemyProjectile;

/** Étapes du laser verrouillé. */
UENUM(BlueprintType)
enum class EBSCrapaudJetStep : uint8
{
	None,
	/** La cible suit le héros visé, la gueule chauffe. */
	Aim,
	/** Cible figée, couloir au sol : sortir de la ligne. */
	Locked,
	/** Le laser traverse l'arène jusqu'au mur. */
	Fire
};

/** Tache de sol acide lue par le Blueprint (crachat annoncé ou flaque). Tailles en cm. */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSCrapaudGroundMark
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 Id = 0;
	UPROPERTY(BlueprintReadOnly) FVector Center = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) float RadiusCm = 0.f;
	/** Crachat : remplissage du télégraphe (0 = annoncé, 1 = impact). Flaque : âge (0 = naissance, 1 = disparition). */
	UPROPERTY(BlueprintReadOnly) float Progress = 0.f;
	/** Crachat parti (en vol) ; faux pour une flaque. */
	UPROPERTY(BlueprintReadOnly) bool bInFlight = false;
};

/**
 * La Mère-Crachat, « le Crapaud » (GDD Boss scriptés, refonte 2026-11-18 ; reprise de mere_crachat.gd) : « elle noie l'arène ».
 *  - Mortier (mortar) : crachats annoncés autour d'un héros, qui retombent en cloche et laissent des flaques d'acide
 *    (elles survivent à l'Étourdi ; au-delà de puddles_max, la plus vieille disparaît).
 *  - Laser verrouillé (jet) : une cible verticale suit UN héros (tiré dans le flux du boss), se fige au verrou, couloir
 *    au sol jusqu'au mur ; puis énorme laser horizontal pendant beam_time s : TOUS les héros dedans, éjectés sur le côté.
 *  - Couvée (brood) : œufs-cuves (ABSCrapaudEgg) ; intact, un œuf éclot en Tireur ; brisé, il la déséquilibre.
 *  - Gorgée (gulp, phase 2) : aspire les héros, ravale les flaques et les recrache en gros orbes ; gueule ouverte, les
 *    coups venus de face font × front_mult.
 * Phase 2 à 50 % : mortier plus dense, bond vers la plus éloignée de trois positions après chaque attaque.
 * Hors attaque : garde ses distances (keep_min, keep_max), tourne autour du héros entre les deux.
 * Toutes les valeurs viennent de bosses.json > mere_crachat. Présentation (laser en volume, crachats, flaques, œufs,
 * bond, sons) : Blueprint, sur les événements BP_* et les accesseurs ci-dessous. Clips imposés (ForcedClip) : « hop ».
 */
UCLASS()
class BESTSLAYER_API ABSCrapaud : public ABSBossBase
{
	GENERATED_BODY()

public:
	ABSCrapaud();

	/** Retient l'origine du coup (gueule ouverte de la Gorgée), puis la résolution commune des boss. */
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;

	/** Œuf de la Couvée (Blueprint avec le modèle props > egg). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Boss")
	TSubclassOf<ABSCrapaudEgg> EggClass;
	/** Orbe de la Gorgée (Blueprint d'orbe vert acide, plus gros que celui du Tireur). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Boss")
	TSubclassOf<ABSEnemyProjectile> OrbClass;
	/** Classes des éclosions par type de enemies.json (tireur → BP_Tireur), sans directeur de vagues. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Boss")
	TMap<FName, TSubclassOf<ABSEnemyBase>> AddClasses;

	// --- Laser (lu à chaque image par le Blueprint du faisceau) ----------------------------------------------------
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") EBSCrapaudJetStep GetJetStep() const { return JetStep; }
	/** Héros visé (un seul, même en coop). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") AActor* GetJetVictim() const { return LockHero.Get(); }
	/** Point visé au sol (suit le héros, puis figé). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetLockPoint() const { return LockPoint; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetJetDirection() const { return JetDir; }
	/** Longueur du faisceau (cm) : jusqu'au mur. Avant le verrou, le trait de visée suit la direction courante. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetJetLengthCm() const;
	/** Chauffe de la gueule (0..1 de la préparation). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetJetCharge() const;
	/** Intensité du tir (0..1 : plein au départ, extinction sur beam.fade). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetJetFire() const;
	/** Cible verticale au buste du héros visé : centre (reticle.height au-dessus du point visé) et rayon (cm). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetReticleCenter() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetReticleRadiusCm() const;
	/** Largeur et départ (cm, devant elle) du couloir qui frappe, et rayon d'aspiration de la Gorgée. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetJetWidthCm() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetJetFrontCm() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetGulpRadiusCm() const;
	/** Couloir figé au sol : remplissage (0 au verrou, 1 au tir) sur le temps laissé pour en sortir. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetCorridorProgress() const;

	// --- Sol acide, Gorgée, bond -------------------------------------------------------------------------------------
	/** Crachats annoncés ou en vol (télégraphes du Mortier). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") TArray<FBSCrapaudGroundMark> GetMortarMarks() const;
	/** Flaques d'acide au sol. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") TArray<FBSCrapaudGroundMark> GetPuddles() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") int32 GetPuddleCount() const { return Acid.GetPuddles().Num(); }
	/** Gorgée : gueule ouverte (les coups venus de face font plus mal). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool IsGulping() const;
	/** Anneau de la Gorgée pendant sa préparation : échelle (1 → 0,25, il se resserre sur elle). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetGulpRingScale() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool IsHopping() const { return HopLeft > 0.f; }

protected:
	virtual void OnBossSetup() override;
	virtual void OnWindupStart(FName AttackId) override;
	virtual void WindupTick(float T, float Dt, const FVector& ToTarget) override;
	virtual bool OnRelease(FName AttackId) override;
	virtual FVector ActiveTick(float Dt) override;
	virtual void BossTick(float Dt) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual FVector IdleMove(const FVector& ToTarget, float DistCm) override;
	virtual void CleanupEffects() override;
	virtual float IncomingMultiplier() const override;
	virtual void OnRiposteStart(FName AttackId) override;
	virtual void OnStrikeLanded(const FBSBossBarrage& Barrage, const FBSBossStrike& Strike, bool bLoud) override;

	// --- Présentation (Blueprint) ---------------------------------------------------------------------------------
	/** Mortier : un crachat est annoncé en Spot (télégraphe vert acide, rempli sur TelegraphS = préparation + vol). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnMortarMarked(int32 MarkId, FVector Spot, float SpotRadiusCm, float TelegraphS);
	/** Mortier : le crachat part de la gueule et retombe en cloche sur Spot en FlightS. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnMortarLob(int32 MarkId, FVector Mouth, FVector Spot, float FlightS, int32 Order);
	/**
	 * Mortier : impact à la taille exacte de la zone (éclaboussure, bile) ; Feel = mortar (premier, avec secousse) ou
	 * mortar_quiet ; SoundDelayS égrène les sons de la salve (Order × sound_stagger_s).
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnMortarSplash(int32 MarkId, FVector Spot, float SpotRadiusCm, FName Feel, float SoundDelayS);
	/** Préparation interrompue (Étourdi) : ce crachat annoncé n'a pas lieu, son télégraphe s'éteint. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnMortarCanceled(int32 MarkId);
	/** Flaque d'acide posée (vert sombre translucide, jamais un disque plat net : bord organique). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnPuddleAdded(int32 PuddleId, FVector Spot, float SpotRadiusCm, float LifeS);
	/** Flaque retirée : fin de vie (bEvicted faux) ou plafond atteint (la plus vieille, bEvicted vrai). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnPuddleRemoved(int32 PuddleId, bool bEvicted);
	/** Gorgée ou mort : toutes les flaques disparaissent (aspirées vers la gueule pendant la Gorgée). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnAcidCleared(bool bSwallowed);

	/** Laser : la cible se pose sur Victim (son de visée, gueule qui chauffe). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnJetAim(AActor* Victim, float ChargeS);
	/** Laser : verrou (son « lock », cible lock_color) ; couloir au sol de CorridorStart selon Direction, à quitter en DodgeS. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnJetLocked(FVector CorridorStart, FVector Direction, float CorridorLengthCm, float CorridorWidthCm, float DodgeS);
	/** Laser : le tir part (éclat d'ouverture, secousse), pour FireS secondes. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnJetFire(FVector Direction, float BeamLengthCm, float FireS);
	/** Laser : un héros pris dans le faisceau (étincelles à l'impact). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnJetHit(AActor* Victim, FVector HitPoint);
	/** Laser terminé ou interrompu : le faisceau, la cible et le couloir disparaissent. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnJetEnd();

	/** Couvée : un œuf est pondu (son de ponte). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnEggLaid(ABSCrapaudEgg* Egg);
	/** Un œuf brisé l'éclabousse : elle encaisse egg_stagger de déséquilibre. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnEggBroken(FVector Spot);

	/** Gorgée : aspiration (son d'aspiration, flux vers la gueule) pendant PullS. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGulpStart(float PullS, float PullRadiusCm);
	/** Gorgée : elle recrache OrbCount orbes (explosion de bile, secousse). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGulpSpit(int32 OrbCount);
	/** Gorgée terminée : flux d'aspiration et son coupés ; bInterrupted vrai si un Étourdi, la phase ou la mort l'a coupée avant le crachat. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGulpEnd(bool bInterrupted);

	/** Bond de phase 2 : décolle de LiftOff vers Landing en HopS (clip « hop »). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnHop(FVector LiftOff, FVector Landing, float HopS);
	/** Atterrissage du bond (ou retombée immédiate s'il est interrompu) : bile, poussière humide, son de chair lourde (aucun dégât). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnHopLanded(FVector Landing);

private:
	UFUNCTION() void HandleCrapaudDied();
	void HandleEggEnded(ABSCrapaudEgg* Egg, bool bBroken);

	float WindupSeconds() const;
	float RootNumber(FName Key, float Default) const;
	// Mortier et flaques
	void StartMortar();
	void TickAcid(float Dt);
	/** Flaque d'acide en At (la plus vieille part au-delà du plafond). */
	void DropPuddle(const FVector& At);
	// Laser
	void StartJet();
	void LockJet();
	void LockTick(float Elapsed, float Dt);
	void TickJet(float Dt);
	void EndJet();
	float WallDistanceCm(const FVector& Dir) const;
	// Couvée
	void LayEgg(const FVector& Spot);
	void HatchAdd(const FVector& Spot);
	// Gorgée
	void TickGulp(float Dt);
	void SpitOrb(const FVector& Dir);
	void PullHero(AActor* Hero, const FVector& Delta) const;
	void EndGulp(bool bInterrupted);
	// Bond
	void TickHop(float Dt);
	/** Décolle vers To (cm, au sol) en Seconds. */
	void HopTowards(const FVector& To, float Seconds);
	/** Bond coupé net (Étourdi, phase, mort) : elle retombe de là où elle est, au lieu de sauter d'un coup à l'arrivée. */
	void DropFromHop();
	void TickFall(float Dt);
	void LandHop(const FVector& At);
	/** Bond sur le héros (« pounce ») : point d'arrivée, gardé dans l'arène. */
	FVector PounceTarget() const;

	/** Sol sous elle : pendant un bond, celui du départ (jamais la hauteur de l'arc). */
	float GroundZ() const;
	FVector GroundAt(const FVector& P) const { return FVector(P.X, P.Y, GroundZ()); }

	FBSCrapaudAcid Acid;
	TArray<FVector> Spots;
	TArray<TWeakObjectPtr<ABSCrapaudEgg>> Eggs;
	// Laser
	EBSCrapaudJetStep JetStep = EBSCrapaudJetStep::None;
	TWeakObjectPtr<AActor> LockHero;
	FVector LockPoint = FVector::ZeroVector;
	FVector JetDir = FVector::ForwardVector;
	float JetLen = 0.f;
	float JetTime = 0.f;
	float JetElapsed = 0.f;
	float JetShakeLeft = 0.f;
	TMap<TWeakObjectPtr<AActor>, float> JetHits;
	// Gorgée
	float GulpTime = 0.f;
	bool bGulpRunning = false;
	int32 GulpOrbCount = 0;
	// Bond de phase 2
	float HopLeft = 0.f;
	float HopSpan = 0.8f;
	FVector HopFrom = FVector::ZeroVector;
	FVector HopTo = FVector::ZeroVector;
	// Chute d'un bond coupé
	float FallLeft = 0.f;
	float FallSpan = 0.f;
	FVector FallFrom = FVector::ZeroVector;
	FVector FallTo = FVector::ZeroVector;
	bool bHopReady = false;
	FVector PounceTo = FVector::ZeroVector;
	int32 PounceZone = 0;
	/** Le bond en cours écrase ce qu'il y a dessous (pounce), au lieu de seulement la déplacer. */
	bool bPouncing = false;
	// Œufs brisés à deux (coop)
	float EggClock = 0.f;
	float LastBreakAt = -1000.f;
	TWeakObjectPtr<AActor> LastBreaker;
	// Gueule ouverte : origine du coup en cours de résolution (cm)
	FVector PendingHitFrom = FVector::ZeroVector;
	bool bPendingHitFrom = false;
};
