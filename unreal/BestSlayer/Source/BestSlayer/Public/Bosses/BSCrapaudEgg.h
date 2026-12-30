#pragma once

#include "Combat/BSHittable.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BSCrapaudEgg.generated.h"

class ABSCrapaudEgg;
class UCapsuleComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBSCrapaudEggEnded, ABSCrapaudEgg* /*Egg*/, bool /*bBroken*/);

/**
 * Œuf-cuve pondu par la Mère-Crachat (attaque « brood », reprise de boss_egg.gd ; GDD Boss scriptés, CA-07).
 * Les héros le cassent (IBSHittable) : brisé, il éclabousse la mère (+egg_stagger de déséquilibre). Intact après
 * hatch_time s, il éclot : la mère fait naître un Tireur à sa place. Ce n'est pas un ennemi : sa casse ne compte pas
 * comme une élimination, il n'a ni armure ni recul, et les orbes renvoyés ne le visent pas (pas d'étiquette « Enemy »).
 * Collision : capsule de requête et de blocage sur le canal Pawn (le héros bute dessus et le trouve dans ses coups).
 * Visuel (modèle props > egg, gigotement, éclaboussure, éclosion) : Blueprint, sur les événements BP_*.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSCrapaudEgg : public AActor, public IBSHittable
{
	GENERATED_BODY()

public:
	ABSCrapaudEgg();

	/** Valeurs de l'attaque (bosses.json > mere_crachat > attacks > brood), en m et s. À appeler avant FinishSpawning. */
	void Setup(float InHealth, float InHatchSeconds, float InRadiusM, const FString& InPropModelPath);

	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanReceiveHeroHit() const override { return !bEnded; }
	virtual void Tick(float DeltaSeconds) override;

	/** Fin de l'œuf (brisé ou éclos), pour la mère. */
	FBSCrapaudEggEnded OnEggEnded;

	/** Dernier héros qui l'a frappé (coop : deux œufs brisés à deux). */
	AActor* GetLastHitter() const { return LastHitter.Get(); }

	/** Retire l'œuf sans casse ni éclosion (mort de la mère) ; le Blueprint le fait fondre. */
	void Vanish();

	/** Part du temps avant éclosion (0..1). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Œuf") float GetHatchProgress() const;
	/** Échelle du gigotement avant éclosion (boss_egg.gd : 1 + 0,10 × k × sin(âge × (8 + 14 k))). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Œuf") float GetWobbleScale() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Œuf") float GetHealthFraction() const;
	/** Modèle de l'œuf (bosses.json > props > egg, chemin Unreal) ; vide = primitive de repli du Blueprint. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Œuf") FString GetPropModelPath() const { return PropModelPath; }

	/** Temps laissé au Blueprint pour l'éclaboussure ou l'éclosion avant la destruction (s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Œuf")
	float EndLingerSeconds = 0.6f;

protected:
	virtual void BeginPlay() override;

	/** Posé au sol : rayon (cm), temps avant éclosion (s). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Œuf") void BP_OnLaid(float RadiusCm, float HatchS);
	/** Touché : dégâts pris et PV restants (0..1) ; flash et son de coque. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Œuf") void BP_OnHurt(float DamageTaken, float HealthLeft01);
	/** Brisé par un héros : coque qui éclate, éclaboussure vert acide vers la mère. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Œuf") void BP_OnBroken();
	/** Éclos : la coque s'ouvre, un Tireur en sort. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Œuf") void BP_OnHatched();
	/** Retiré sans casse (mort de la mère) : il fond. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Œuf") void BP_OnVanish();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Œuf")
	TObjectPtr<UCapsuleComponent> Shell;

private:
	void End(bool bBroken);

	float EggHealth = 300.f;
	float EggMaxHealth = 300.f;
	float HatchSeconds = 4.f;
	float EggRadiusCm = 60.f;
	float Age = 0.f;
	bool bEnded = false;
	TWeakObjectPtr<AActor> LastHitter;
	FString PropModelPath;
};
