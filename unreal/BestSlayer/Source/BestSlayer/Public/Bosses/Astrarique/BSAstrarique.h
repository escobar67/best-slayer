#pragma once

#include "Bosses/Astrarique/BSAstrariqueData.h"
#include "Bosses/Astrarique/BSAstrariqueLogic.h"
#include "Bosses/BSBossBase.h"
#include "CoreMinimal.h"
#include "BSAstrarique.generated.h"

class UBSAstrariqueVisuals;

/**
 * L'Astrarique, gardienne des astres morts (GDD Boss scriptés, refonte 2026-11-18 ; reprise de astrarique.gd) : « le ciel
 * a ses horaires ». Fermée, elle n'encaisse que guard > closed_damage_mult des dégâts ; elle s'ouvre pendant la
 * récupération qui suit chaque attaque (longue après l'Alignement et le Cadran) et pendant l'Étourdi.
 *  - Orbites (orbits) : des anneaux d'orbes-lunes tournent autour d'elle, avec des trous où se glisser.
 *  - Pendule (pendulum) : un poids d'astéroïde balaie des lignes successives passant par un héros.
 *  - Alignement (alignment) : trois marques s'alignent, puis un laser traverse toute la droite.
 *  - Cadran (dial) : le sol est découpé en quartiers ; un sur deux détone, puis les autres.
 * Phase 2 à 50 % : un anneau, une ligne et deux quartiers de plus.
 * Toutes les valeurs viennent de bosses.json > astrarique. Effets dessinés par UBSAstrariqueVisuals (aucun Blueprint
 * requis), qu'un Blueprint peut éteindre (bShowEffects) pour les remplacer grâce aux événements BP_* et aux accesseurs.
 */
UCLASS()
class BESTSLAYER_API ABSAstrarique : public ABSBossBase
{
	GENERATED_BODY()

public:
	ABSAstrarique();

	virtual void Tick(float DeltaSeconds) override;

	/** Fermée (hors récupération et Étourdi) : coups réduits, coque. À lire par la barre de vie du HUD (« PROTÉGÉE » dans Godot). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool IsGuardClosed() const;
	/** Part des dégâts encaissée fermée (bosses.json > astrarique > guard). */
	float GetClosedMult() const { return ClosedMult; }

	// --- Lu à chaque image par les effets -----------------------------------------------------------------------------
	const FBSAstrariqueData& GetAstralData() const { return AstralData; }
	const FBSAstrariqueOrbits& GetOrbits() const { return Orbits; }
	/** Orbites : temps depuis le départ (s), négatif pendant la préparation (les lunes se lèvent), sans objet si aucun orbe. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetOrbitClock() const { return OrbitClock; }
	/** Orbites : nombre d'orbes, et place d'un orbe (cm, à sa hauteur). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") int32 GetOrbCount() const { return Orbits.Orbs.Num(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetOrbLocation(int32 OrbIndex) const;
	/** Pendule : place du poids (cm). Faux s'il n'est pas en scène. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool GetWeightLocation(FVector& OutLocation) const;
	/** Pendule : point d'accroche du fil, au sol, à la verticale du milieu de la ligne. */
	FVector GetWeightAnchor() const;
	/** Alignement : marques allumées (0 hors attaque), leur place au sol, et le rayon. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") int32 GetMarksLit() const { return MarksLit; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetMarkLocation(int32 MarkIndex) const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool IsBeamOn() const { return bBeamOn; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetAxisStart() const { return AxisFrom; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetAxisDirection() const { return AxisDir; }
	/** Cadran : étape annoncée (0, 1), −1 hors attaque ; son remplissage ; angle du premier quartier (rad) ; centre. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") int32 GetDialStage() const { return DialStage; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetDialProgress() const { return DialProgress; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetDialStartAngle() const { return DialStart; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") int32 GetDialSectors() const { return DialSectors; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FVector GetAttackCenter() const { return AttackCenter; }
	/** Valeur d'une attaque (bosses.json), pour les effets. */
	float GetAttackValue(FName Attack, FName Key, float Default) const { return AttackNumber(Attack, Key, Default); }
	FLinearColor GetAstralColor() const { return TelegraphColor; }
	/** Sol sous elle (cm). */
	float GetGroundZ() const { return FeetLocation().Z; }

protected:
	virtual void OnBossSetup() override;
	virtual void OnWindupStart(FName AttackId) override;
	virtual void WindupTick(float T, float Dt, const FVector& ToTarget) override;
	virtual bool OnRelease(FName AttackId) override;
	virtual FVector ActiveTick(float Dt) override;
	virtual void BossTick(float Dt) override;
	virtual void CleanupEffects() override;
	virtual void OnPhaseEntered(int32 NewPhase) override;
	virtual float IncomingMultiplier() const override;
	virtual void OnRiposteStart(FName AttackId) override;
	virtual void OnStrikeLanded(const FBSBossBarrage& Barrage, const FBSBossStrike& Strike, bool bLoud) override;
	/** Parallaxe (coop) : vue de deux côtés opposés à la fois, elle ne sait plus où se fermer. */
	virtual void OnPincer() override;
	/** Mort : l'instant où elle se brise (model > shatter > at_s). Pour la présentation. */
	virtual void OnShattered() {}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Présentation")
	TObjectPtr<UBSAstrariqueVisuals> AstralVisuals;

	// --- Présentation (Blueprint, facultatif) -------------------------------------------------------------------------
	/** Elle se ferme (coque) ou s'ouvre (éclat : c'est le moment de frapper). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGuardChanged(bool bClosed);
	/** Orbites : les lunes partent en rotation pour DurationS. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnOrbitsStart(FVector OrbitCenter, float DurationS);
	/** Pendule : le poids passe au milieu de la ligne (instant du coup). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnPendulumStrike(FVector LineStart, FVector Direction, float LineLengthCm, float LineWidthCm);
	/** Alignement : le laser part, pour FireS secondes. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnAlignmentFire(FVector LineStart, FVector Direction, float BeamLengthCm, float BeamWidthCm, float FireS);
	/** Cadran : les quartiers de l'étape Stage détonent (StartAngleRad : premier quartier ; Sectors quartiers en tout). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnDialBlast(int32 Stage, FVector DialCenter, float StartAngleRad, int32 Sectors, float DialRadiusCm);

private:
	UFUNCTION() void HandleAstrariqueDied();
	/** Faux si un coup renvoyé par un héros (parade) vient de l'étourdir au milieu de son attaque. */
	bool IsStillActive() const { return State == EBSBossState::Active; }
	FVector OnGround(const FVector& P) const { return FVector(P.X, P.Y, AttackCenter.Z); }
	void StrikeFeel(FName Attack, const FVector& At, float RadiusCm);
	void AstralCue(const FString& EventName, const FVector& At) const;
	void RefreshZoneProgress();
	void RemoveZoneById(int32 ZoneId);
	void ShowPendulumLine(const FBSAstrariquePendulum::FLine& Line);
	void TickOrbits(float Dt);
	void TickPendulum();
	void TickAlignment();
	void TickDial();
	void DetonateDial(int32 Stage);
	/** Phase 2, l'Écho : l'attaque finie se rejoue une fois, décalée, pendant qu'elle est ouverte. */
	void FinishWithEcho(const TArray<FBSBossStrike>& Replay);
	FBSBossStrike EchoLine(const FVector& From, const FVector& Dir, float LengthCm, float WidthCm) const;

	FBSAstrariqueData AstralData;
	float ClosedMult = BSAstrariqueMath::DefaultClosedMult;
	bool bGuardWasClosed = true;
	EBSBossState SeenState = EBSBossState::Intro;
	float IntroClock = 0.f;
	bool bRoared = false;
	/** Temps depuis la mort (s), négatif de son vivant ; les éclats partent à model > shatter > at_s. */
	float DeathClock = -1.f;
	bool bShattered = false;

	/** Sol et place du boss au début de l'attaque. */
	FVector AttackCenter = FVector::ZeroVector;
	float ActiveClock = 0.f;
	// Orbites
	FBSAstrariqueOrbits Orbits;
	float OrbitClock = 0.f;
	TMap<TWeakObjectPtr<AActor>, float> OrbHitCooldowns;
	// Pendule
	FBSAstrariquePendulum Pendulum;
	float WeightClock = 0.f;
	bool bWeightOut = false;
	/** Id de ligne → id de zone au sol. */
	TMap<int32, int32> LineZones;
	// Alignement
	FVector AxisThrough = FVector::ZeroVector;
	FVector AxisFrom = FVector::ZeroVector;
	FVector AxisDir = FVector::ForwardVector;
	int32 MarkCount = 3;
	int32 MarksLit = 0;
	int32 AxisZone = 0;
	bool bBeamOn = false;
	TSet<TWeakObjectPtr<AActor>> BeamHit;
	// Cadran
	float DialStart = 0.f;
	int32 DialSectors = 4;
	int32 DialStage = -1;
	float DialProgress = 0.f;
};
