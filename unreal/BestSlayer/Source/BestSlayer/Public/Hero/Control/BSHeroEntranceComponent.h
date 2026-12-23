#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Hero/Control/BSHeroEntranceRules.h"
#include "Hero/Control/BSHeroKitPort.h"
#include "Hero/Control/BSHeroLean.h"
#include "Templates/Function.h"
#include "Templates/SharedPointer.h"
#include "BSHeroEntranceComponent.generated.h"

class UBSHeroPoseAnimInstance;
struct FBSHeroPoseSetup;

/** Temps fort d'une mise en scène, à dessiner par les effets (Vfx/). Aucun disque plat ni éclair en racine au sol. */
struct BESTSLAYER_API FBSHeroStageFx
{
	/** slam, embers, rift, echo, rise, fall ou dust. */
	FName Kind;
	/** Pieds du héros (cm) et sens du corps. */
	FVector Location = FVector::ZeroVector;
	FVector Forward = FVector::ForwardVector;
	FLinearColor Color = FLinearColor::White;
	/** Faux : héros d'un allié, version allégée (ni pilier ni gerbe). */
	bool bFull = true;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnHeroStageFx, const FBSHeroStageFx&);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnHeroPhase, EBSHeroPhase);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnHeroLock, bool);

/**
 * Arrivée, mort, réapparition et relève d'un héros, plus le penché de son corps (hero_entrance.gd, hero_lean.gd).
 * Présentation : ni la position, ni les PV, ni l'invulnérabilité ne changent. Seul effet sur le jeu, voulu : les
 * commandes sont retenues pendant l'arrivée (LockS), puis rendues.
 *
 * À poser sur chaque héros, joueur, allié ou bot. La mort et la réapparition sont vues toutes seules d'après le kit ;
 * il reste à appeler BeginEntrance() au début de la partie, et MarkRevived() avant une relève par un allié.
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSHeroEntranceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSHeroEntranceComponent();

	/** Identifiant du héros (fantassin, severe, demain_9, breche) ; vide : celui du volant ou du modèle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Mise en scène") FName HeroId;

	/** Arrivée au début de la partie ; faux si le héros n'a pas de données. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Mise en scène") bool BeginEntrance();
	/** Appui d'attaque ou de dash pendant l'arrivée : elle s'écourte (après skip.min_s). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Mise en scène") void RequestSkip() { bSkipAsked = true; }
	/** La prochaine réapparition est une relève par un allié. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Mise en scène") void MarkRevived() { bReviveNext = true; }
	/** Coupe franche (fin de partie, retour au menu) : arrête tout et rend le corps aux clips du jeu. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Mise en scène") void StopSequence();

	/** Vrai tant que l'arrivée retient les commandes ; elles sont rendues au pas même où le plan de caméra se raccorde. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Mise en scène") bool IsLocked() const { return Show.IsLocked(); }
	/** Vrai si le corps est sous le sol : la silhouette vue à travers le décor doit être cachée. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Mise en scène") bool ShouldHideXRay() const;
	/** Remparts de Brèche : Spread 1 = en place, Drop 1 = tombés. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Mise en scène") void GetWalls(float& Spread, float& Drop) const { Show.GetWalls(Spread, Drop); }

	const FBSHeroEntrancePlayer& GetShow() const { return Show; }
	const FBSHeroKitPort& GetKit() const { return Kit; }
	/** Décalage du corps visuel (monde, m). */
	FVector GetBodyOffsetM() const;
	/** Vrai si le héros bouge, frappe ou dashe. */
	bool IsActing() const;

	/** L'écran de chargement couvre-t-il encore l'arène ? L'arrivée l'attend (wait_loading_max_s au plus). */
	TFunction<bool()> IsCovered;

	FBSOnHeroPhase OnPhase;
	FBSOnHeroStageFx OnFx;
	FBSOnHeroLock OnLock;

	/** Fiche du héros (`heroes/<id>.json`), cherchée sur le volant puis sur le modèle ; sert aussi avant BeginPlay. */
	FName ResolveHeroId();
	/** À appeler juste après avoir relevé ou replacé le héros : sa mise en scène part dans la même image. */
	void SyncLife();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool Start(EBSHeroPhase Phase);
	void WatchLife();
	void SetLocked(bool bLocked);
	/** Pendant une séquence, le corps ne clignote pas : une relève se voit en entier (hero_tick.gd > _sequence_playing). */
	void HoldBlink(bool bHold);
	void PushPose(float Dt);
	void SendFx();
	/** Remplace le lecteur de clips du corps par celui qui sait jouer les séquences. */
	void SeatAnimation(const struct FBSFlatJson& HeroJson);
	bool IsLocalHero() const;

	FBSHeroKitPort Kit;
	FBSHeroEntranceConfig Config;
	FBSHeroEntrancePlayer Show;
	FBSHeroLean Lean;
	TSharedPtr<const FBSHeroPoseSetup> PoseSetup;
	UPROPERTY(Transient) TObjectPtr<UBSHeroPoseAnimInstance> Body;

	bool bSkipAsked = false;
	bool bReviveNext = false;
	bool bWasDead = false;
	bool bHolding = false;
	float LockClock = 0.f;

	/** Séquence montrée par le corps : reste après la fin, le temps du fondu vers les clips du jeu. */
	EBSHeroPhase PosePhase = EBSHeroPhase::None;
	float PoseTimeS = 0.f;
	float PoseInS = 0.f;
	float PoseSinceS = 0.f;
	float PoseWeight = 0.f;
	int32 PoseSerial = 0;
	bool bWideBounds = false;
	bool bBlinkHeld = false;
	bool bBlinkBefore = false;
	/** Dernier décalage du corps montré : il s'efface avec la pose, pas d'un coup. */
	FVector2D PoseOffsetM = FVector2D::ZeroVector;
};
