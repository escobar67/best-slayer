#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Vfx/BSAaaUltHush.h"
#include "BSAaaUltStage.generated.h"

class ACharacter;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPoseableMeshComponent;
class UPostProcessComponent;
class FBSFlatJson;

/** Ultime du héros local, porté par ABSAaaWorld : pénombre, et images de Demain-9 laissées debout là où elle a frappé. Présentation seule. */
UCLASS()
class BESTSLAYER_API UBSAaaUltStage : public UActorComponent
{
	GENERATED_BODY()

public:
	FBSUltHush Hush;

	void Load(const FBSFlatJson& Aaa);
	/** Ghost : matériau du liseré de coup (M_AaaHitRim) ; nul : pas d'image laissée. */
	void SetGhost(UMaterialInterface* Ghost) { GhostMaster = Ghost; }
	/** Copie lumineuse du héros dans sa pose du moment, qui s'efface seule. */
	void LeaveImage(const ACharacter& Hero, const FLinearColor& Color);
	/** Calm : « effets lumineux réduits », la pénombre est moitié moins forte. */
	void Step(float Dt, bool bCalm);
	void Clear();

private:
	static constexpr int32 MaxImages = 2; // deux doubles au plus : au-delà, on ne sait plus laquelle est l'héroïne

	UPROPERTY() TObjectPtr<UPostProcessComponent> Dusk;
	UPROPERTY() TObjectPtr<UMaterialInterface> GhostMaster;
	UPROPERTY() TArray<TObjectPtr<UPoseableMeshComponent>> Images;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Skins;
	TArray<float> Ages;
	int32 Next = 0;
	float Dark = 0.6f, Grey = 0.5f, Frame = 0.7f, ImageS = 0.95f, ImageRim = 3.2f, ImageCore = 0.35f;
};
