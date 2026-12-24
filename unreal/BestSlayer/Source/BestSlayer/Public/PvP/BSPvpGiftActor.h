#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PvP/BSPvpFx.h"
#include "BSPvpGiftActor.generated.h"

class ABSPvpEffects;
class UPointLightComponent;

/**
 * Cadeau empoisonné (portage de `poisoned_gift.gd`) : coffre de fonte au ruban de l'envoyeur, crâne et mèche qui se
 * consume. Affichage seulement : FBSPvpMatch tient sa mèche, le directeur voit qui le touche.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSPvpGift : public AActor
{
	GENERATED_BODY()

public:
	ABSPvpGift();

	/** Ribbon : couleur relative de l'équipe qui l'envoie. */
	void Lay(int32 InGiftId, const FLinearColor& Ribbon, float Scale);
	int32 GetGiftId() const { return GiftId; }
	/** Part de mèche restante (1 à 0). */
	void SetFuse(float Ratio) { Look.Fuse = Ratio; }

	virtual void Tick(float DeltaSeconds) override;

private:
	int32 GiftId = 0;
	FBSPvpGiftLook Look;
	UPROPERTY() TObjectPtr<UPointLightComponent> SparkLamp;
	UPROPERTY() TObjectPtr<UPointLightComponent> TagLamp;
	TWeakObjectPtr<ABSPvpEffects> Effects;
};
