#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSRosterKitComponent.h"
#include "Hero/Severe/BSSevereKit.h"
#include "BSSevereKitComponent.generated.h"

/** Événement du kit de Sévère (miroir Blueprint de EBSSevereEvent, même ordre). Shake et Feel sont joués ici, pas diffusés. */
UENUM(BlueprintType)
enum class EBSSevereEventKind : uint8
{
	Sound, Shake, Feel, Special, ComboCue, Attacked, CrescentThrown, CrescentSplit, AirCastTelegraph, Eruption,
	SealPlaced, SealMoved, SealPulse, SealCleared, BoltHit, FanRelease, DashStart, Rise, Landed, UltimateWindup,
	UltimateWave, PyrePlanted, ProjectileReflected, Died, UltimateCancel, Fizzle, StandDown
};
static_assert(static_cast<uint8>(EBSSevereEventKind::StandDown) == static_cast<uint8>(EBSSevereEvent::StandDown),
	"EBSSevereEventKind doit suivre l'ordre de EBSSevereEvent");

/** Phase d'un croissant (miroir de FBSSevereCrescents::EPhase, même ordre). */
UENUM(BlueprintType)
enum class EBSSevereCrescentPhase : uint8 { Orbit, Outbound, Parked, Split, Charging, Ultimate, Returning, Slam };
static_assert(static_cast<uint8>(EBSSevereCrescentPhase::Slam) == static_cast<uint8>(FBSSevereCrescents::EPhase::Slam),
	"EBSSevereCrescentPhase doit suivre l'ordre de FBSSevereCrescents::EPhase");

/** Événement du kit pour l'animation, les sons, les VFX et le HUD (positions en cm). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSSevereEventInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") EBSSevereEventKind Kind = EBSSevereEventKind::Sound;
	/** Sound : événement sonore (`audio.json`). Special, ComboCue, Eruption, BoltHit : nom du geste, de l'indice, de l'onde. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") FName Name;
	/** Clé du clip dédié (`roster_animator.gd > KIT_CLIPS`) à jouer sur cet événement ; vide = aucune. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") FName ClipKey;
	/** Repli : clip de la banque pour ce geste (`severe.json > animation_bank.clips`) ; vide si la fiche n'en donne pas. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") FName Clip;
	/** Coup du combo (0, 1, 2 = finisher) ; −1 hors combo. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") int32 Step = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") FVector Location = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") FVector Direction = FVector::ForwardVector;
	/** Rayon de la zone, ou portée de la vague de l'ultime (cm) ; 0 si sans objet. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") float RadiusCm = 0.f;
	/** Durée avant l'effet ou de la préparation (s) : télégraphe, bûcher, ultime. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") float Seconds = 0.f;
	/** Force de l'éruption, ou part de charge de l'Éventail (0..1). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") float Strength = 0.f;
	/** Demi-angle de la vague de l'ultime (degrés). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") float HalfAngleDeg = 0.f;
	/** Nombre d'éclats de l'Éventail. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") int32 Count = 0;
	/** Orbe renvoyée. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") TObjectPtr<AActor> TargetActor = nullptr;
};

/** Un croissant à afficher : position lissée entre deux ticks de simulation. */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSSevereCrescentView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") FVector Location = FVector::ZeroVector;
	/** Déplacement du dernier tick (unitaire, nul à l'arrêt) : axe de la traîne. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") FVector Heading = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") EBSSevereCrescentPhase Phase = EBSSevereCrescentPhase::Orbit;
	/** Échelle (`orbit.size_first` pour les deux premiers, `size_extra` ensuite). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") float Size = 1.f;
	/** Croissant enflammé par son passage dans le Sceau (Retour brûlant). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") bool bBurning = false;
	/** 0 à 1 : l'ennemi visé est à la bonne distance, le tranchant s'allume. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") float Edge = 0.f;
};

/** Un projectile du kit à afficher (éclat de l'Éventail, tesson, flammèche). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSSevereBoltView
{
	GENERATED_BODY()

	/** Identifiant stable tant que le projectile vole. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") int32 Id = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") FVector Location = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") FVector Heading = FVector::ForwardVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") FName Tag;
	/** Éclat enflammé par un croissant posé. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Severe") bool bIgnited = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnSevereEventBP, const FBSSevereEventInfo&, Event);

/**
 * Sévère dans Unreal : fait tourner FBSSevereKit (logique pure, testée dans le cloud). Requêtes, critiques, arrêt sur
 * image, secousse et coups reçus viennent de UBSRosterKitComponent. Réglages : `heroes/severe.json`,
 * `hero_controller.json`, `feedback.json`, `stats.json`, `loot_items.json`.
 *
 * Présentation (aucun branchement ici) : OnSevereEventBP dit quoi jouer (son, clip, effet) ; à chaque image, GetCrescents
 * et GetBolts donnent les positions lissées des croissants et des projectiles.
 *
 * Contrat d'animation (ClipKey, clés de `roster_animator.gd > KIT_CLIPS`) : attack_1 à attack_3, dash, dash_attack,
 * charge, charge_release, jump_cancel, plunge, skill, ult_windup, ultimate, jump, land, plus death ; « hit » se joue sur
 * OnHeroHurtBP (bStaggered), l'arrivée sur OnHeroRespawnedBP ; idle, run et air se déduisent de l'état (vitesse, IsDashing, IsAirCasting…).
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSSevereKitComponent : public UBSRosterKitComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Severe") FBSOnSevereEventBP OnSevereEventBP;

	// --- Lecture (animation, HUD, effets) ---
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") bool IsAttacking() const { return Kit.IsAttacking(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") bool IsCharging() const { return Kit.IsCharging(); }
	/** Perd la charge de l'Éventail sans rien lancer (commandes verrouillées). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Severe") void AbandonCharge() { Kit.AbandonCharge(); }
	/** Fin de partie : plus rien ne part, ni appui en attente, ni coup, ni ultime. */
	void StandDown()
	{
		DropPresses();
		Kit.StandDown();
	}
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") bool IsLunging() const { return Kit.IsLunging(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") bool IsAirCasting() const { return Kit.IsAirCasting(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") bool IsUltimateWindup() const { return Kit.IsUltimateWindup(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") bool IsInvulnerable() const { return Kit.IsInvulnerable(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") int32 GetComboStep() const { return Kit.ComboStep(); }
	/** Part de charge de l'Éventail (0..1), −1 sous le seuil ou hors charge. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") float GetChargeRatio() const { return Kit.ChargeRatio(); }
	/** Recharge du Sceau qui reste (s) et part de recharge restante (1 = vient de partir, 0 = prêt). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") float GetSkillCooldownSeconds() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") float GetSkillCooldownRatio() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") float GetUltimateRatio() const { return Kit.GetGauge().Ratio(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") bool IsUltimateReady() const { return Kit.GetGauge().IsFull(); }
	/** Sceau actif : centre au sol, rayon (cm) et pulsations qui restent ; faux sans Sceau. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe")
	bool GetSeal(FVector& OutCenterCm, float& OutRadiusCm, int32& OutPulsesLeft) const;
	/** Braises posées sur une cible (0 si aucune). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") int32 GetBraiseCount(const AActor* Target) const;
	/** Hauteur du modèle flottant au-dessus du sol (cm) : à appliquer au maillage, les croissants la suivent déjà. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Severe") float GetHoverHeightCm() const { return Kit.HoverLift() * 100.f; }
	/** Croissants à afficher cette image. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Severe") void GetCrescents(TArray<FBSSevereCrescentView>& OutViews) const;
	/** Projectiles à afficher cette image. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Severe") void GetBolts(TArray<FBSSevereBoltView>& OutViews) const;

	// --- Augments et objets ---
	/** Modifie une stat du héros (catalogue `stats.json`) ; faux si la stat n'existe pas. */
	bool AddStatModifier(const FString& Stat, EBSStatLayer Layer, float Value, const FString& SourceName);
	void RemoveStatSource(const FString& SourceName);
	/** Effet spécial porté (crown_pyres, unique_seal_burst). */
	void SetSpecialCount(const FString& Special, int32 Count);

	/** Logique pure (tests, débogage). */
	const FBSSevereKit& GetKit() const { return Kit; }
	/** Logique modifiable, pour les objets (Items/) : à toucher hors du tick du kit seulement. */
	FBSSevereKit& MutableKit() { return Kit; }

protected:
	virtual FString KitHeroFile() const override { return TEXT("heroes/severe.json"); }
	virtual bool KitLoad(const FData& Data, TArray<FString>& OutErrors) override;
	virtual FVector KitTick(const FTickInput& In) override;
	virtual void KitFlushEvents() override;
	virtual FBSHeroHurtResult KitReceiveHit(const FBSHeroIncomingHit& Hit) override { return Kit.ReceiveHit(Hit); }
	virtual void KitRespawn(float InvulnerabilitySeconds, float HealthRatio) override;
	virtual const FBSHeroBody& KitBody() const override { return Kit.GetBody(); }
	virtual FBSHeroBody* KitMutableBody() override { return &Kit.GetBody(); }
	virtual float KitBodyYaw() const override { return Kit.BodyYawDeg(); }
	virtual float KitDamageStat() const override { return Kit.DamageStat(); }
	virtual float KitCritChance() const override { return Kit.CritChance(); }
	virtual float KitCritDamage() const override { return Kit.CritDamage(); }
	virtual float KitFastestSpeed() const override;

private:
	FBSSevereEventInfo ToInfo(const FBSSevereEventData& E) const;
	FName ClipKeyFor(const FBSSevereEventData& E) const;
	void RememberPositions();
	void PlaceKit();
	void SyncKitStats();

	FBSSevereKit Kit;
	/** `animation_bank.clips` : clé → clip (« combo.0 », « skill »…). */
	TMap<FString, FName> BankClips;
	/** Positions au tick précédent (m), pour lisser l'affichage entre deux ticks. */
	TArray<FVector> PreviousCrescents;
	TMap<uint32, FVector> PreviousBolts;
};
