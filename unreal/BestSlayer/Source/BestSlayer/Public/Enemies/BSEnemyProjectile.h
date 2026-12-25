#pragma once

#include "Combat/BSHittable.h"
#include "CoreMinimal.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyBrains.h"
#include "GameFramework/Actor.h"
#include "BSEnemyProjectile.generated.h"

class USphereComponent;

/**
 * Orbe du Tireur (projectile.gd). Vole tout droit à pas fixes de 1/60 s ; éclate contre le décor (WorldStatic) ou au
 * bout de sa durée de vie. Touche le héros (IBSHeroDamageable : le dash le traverse, le héros invulnérable ne compte pas).
 * Un coup d'épée le RENVOIE (IBSHittable) : il part à plat dans la direction du coup, plus vite, dégâts doublés, et ne
 * touche plus que les ennemis et le boss, au nom du héros qui l'a renvoyé (F8 : base × 2 × dégâts du héros).
 *
 * Collision : sphère de requête seule, type WorldDynamic, répond en « recouvrement » au canal Pawn : la requête de
 * cibles du combat du héros (OverlapMultiByChannel Pawn) la trouve, les ennemis (requêtes par type Pawn) l'ignorent.
 * Visuel (sphère d'énergie vert acide, cœur clair, lumière, traînée, éclat) : Blueprint, sur les événements BP_*,
 * couleurs de feedback.json > enemy_orb.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSEnemyProjectile : public AActor, public IBSHittable
{
	GENERATED_BODY()

public:
	ABSEnemyProjectile();

	/** À appeler avant FinishSpawning : trajectoire, dégâts (montée des vagues comprise), type de dégât, tireur. */
	void Launch(const FBSOrbState& InOrb, FName InDamageType, AActor* InShooter);

	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanReceiveHeroHit() const override { return !bPopped && !Orb.bReflected; }

	virtual void Tick(float DeltaSeconds) override;

	/** Un pas fixe ; public pour les tests. */
	void StepOrb(float Dt);

	/** Coup de l'orbe renvoyé sur un ennemi, à son type de dégât (projectile.gd > type). */
	FBSHitPacket ReflectedHit() const;

	/** Rayon visuel (cm, projectile.gd > size 0,28 m) ; les zones de touche en découlent (+10 cm héros, +20 cm ennemis, +25 cm renvoi). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Orbe")
	float VisualRadiusCm = 28.f;

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Orbe") bool IsReflected() const { return Orb.bReflected; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Orbe") float GetDamage() const { return Orb.Damage; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Orbe") FVector GetDirection() const { return Orb.Direction; }
	/** Vitesse (cm/s), pour la traînée ; 0 pour une orbe de garde arrêtée. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Orbe") float GetSpeed() const { return Orb.bHolding ? 0.f : Orb.Speed; }

	/** L'orbe part (couleurs de feedback.json > enemy_orb : corps vert acide, cœur clair). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Orbe") void BP_OnLaunched(FLinearColor BodyColor, FLinearColor CoreColor);
	/** Renvoyé par un coup d'épée : passe à la couleur de renvoi (or), son de renvoi, petit éclat. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Orbe") void BP_OnReflected(FLinearColor Color, AActor* By);
	/** Éclate (bHit : sur une cible ; sinon décor ou fin de vie) ; l'acteur disparaît PopLingerSeconds plus tard. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Orbe") void BP_OnPop(FVector At, bool bHit);

	/**
	 * Recul infligé au héros touché (m/s ; projectile.gd > knockback_on_player). Par défaut celui de l'orbe du Tireur ;
	 * les orbes de la Gorgée de la Mère-Crachat le règlent avant FinishSpawning (bosses.json > gulp > knockback).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Best Slayer|Orbe")
	float HeroKnockbackMS = FBSOrbState::HeroKnockback;

	/** Temps laissé au Blueprint pour l'éclat avant la destruction (s ; projectile.gd : 0,16 s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Orbe")
	float PopLingerSeconds = 0.16f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	/** Orbe de garde arrêtée : sa ligne de tir annoncée pendant HoldS s, chez l'hôte comme chez l'invité. */
	void ShowGuard(float HoldS);
	void HideGuard();
	float GuardAge = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Orbe")
	TObjectPtr<USphereComponent> Hurtbox;

private:
	void HitHeroes(const FVector& From, const FVector& To);
	void HitEnemies(const FVector& From, const FVector& To);
	void Pop(bool bHit);
	/** Éclat entendu d'un tir de boss ; celui du Tireur a le sien (frappe reçue, mur). */
	void TellImpact();

	FBSOrbState Orb;
	FName DamageType = TEXT("faille");
	TWeakObjectPtr<AActor> Shooter;
	FName ShooterId;
	/** Héros crédité du renvoi (source des dégâts) et son multiplicateur de dégâts au moment du coup. */
	TWeakObjectPtr<AActor> Reflector;
	float ReflectorDamageStat = 1.f;
	FLinearColor ReflectedColor = FLinearColor(1.f, 0.69f, 0.07f);
	float StepAccumulator = 0.f;
	bool bPopped = false;
	FName GuardKey() const;
	float GuardTotal = 0.9f;
	float GuardReachCm = 0.f;
	bool bGuardShown = false;
};
