#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/Actor.h"
#include "Presentation/BSCombatFxSim.h"
#include "BSCombatFx.generated.h"

class ABSBossBase;
class UBSMatchHeroRig;
struct FBSMatchHit;
class ABSEnemyBase;
class ABSHeroCharacter;
class UDecalComponent;
class UPointLightComponent;
class UProceduralMeshComponent;
struct FBSHitPacket;

/** Chiffres de dégâts au-dessus des cibles, dessinés sous le HUD de combat. */
UCLASS()
class BESTSLAYER_API UBSDamageNumbersWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	FBSDamageNumbers* Numbers = nullptr;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FSlateFontInfo Font;
};

/**
 * Effets des coups de la scène jouable : traînée de lame, éclat, étincelles, lumière brève, gerbe de mort et chiffres
 * de dégâts. Écoute le combat du héros et les morts d'ennemis, ne change rien au jeu. Réglages : feedback.json et
 * heroes/fantassin.json ; matériau et gains : presentation.json > combat_fx. Créé par ABSGameMode.
 */
UCLASS()
class BESTSLAYER_API ABSCombatFx : public AActor
{
	GENERATED_BODY()

public:
	ABSCombatFx();

	virtual void Tick(float DeltaSeconds) override;
	/** Chiffre seul, sans impact : l'hôte confirme un coup que l'invité a déjà vu porter. Type : couleur ; gris si la cible
	 *  réduit fortement. BlockedWithinS : une parade vue depuis moins longtemps compte encore (délai de l'hôte). */
	void ShowNumber(const AActor& Target, int32 Damage, bool bCrit, FName Type, float BlockedWithinS = 0.f);
	/** Part des dégâts que la cible laisse passer : résistance, armure, bouclier qui vient de parer. */
	static float KeptShare(const AActor& Target, FName Type, float BlockedWithinS = 0.f);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	UPROPERTY() TObjectPtr<UBSDamageNumbersWidget> NumbersWidget;
	/** Zone de danger invisible posée au départ : son matériau est prêt avant la première attaque du boss. */
	UPROPERTY() TObjectPtr<UDecalComponent> WarmZone;

	struct FLightState { float Age = 0.f; float Life = 0.f; float Candela = 0.f; };

	FBSCombatFxConfig Config;
	FBSCombatFxSim Sim;
	FBSDamageNumbers Numbers;
	FBSFxMesh Buffer;
	TArray<FLightState> LightStates;
	TWeakObjectPtr<ABSHeroCharacter> Hero;
	/** Boss encore debout. */
	TArray<TWeakObjectPtr<ABSBossBase>> Bosses;
	FDelegateHandle EventHandle;
	FDelegateHandle HitHandle;
	FDelegateHandle SpawnHandle;
	/** Volant du héros : ses objets frappent par lui, pas par son combat. */
	TWeakObjectPtr<UBSMatchHeroRig> Rig;
	FDelegateHandle ItemHandle;
	float WarmLeftS = 5.f;
	bool bDrawn = false;

	void BindHero();
	void UnbindHero();
	void WatchActor(AActor* Actor);
	void HandleCombatEvent(const FBSCombatEventData& Event);
	void HandleHitLanded(AActor* Target, const FBSHitPacket& Packet, int32 FinalDamage);
	void HandleItemHit(const FBSMatchHit& Hit);
	UFUNCTION() void HandleHeroHurt(const FBSHeroHurtInfo& Hurt);
	UFUNCTION() void HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero);
	UFUNCTION() void HandleBossDied();

	void Flash(const FVector& At, float Energy, const FLinearColor& Color);
	void DeathBurst(const FVector& At, float Mult);
	void PushMesh();
};
