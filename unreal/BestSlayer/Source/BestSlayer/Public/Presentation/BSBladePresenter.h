#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BSBladePresenter.generated.h"

class UBSHeroCombatComponent;
class UBSModelPresenter;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * Lames du Fantassin à l'écran : la croix de lames quitte son dos quand il la lance (la pièce « lames » du corps est
 * cachée), tourne à plat et penchée en vol, puis reprend sa place une fois rattrapée (boomerang.gd, `chr_fantassin_lames`).
 * Les lames de l'ultime sont pure énergie, dessinées par ABSVfxWorld. Créé et avancé par UBSModelPresenter ; sans le
 * modèle importé, ShowsProps est faux et les effets dessinent une croix d'énergie à la place.
 */
UCLASS()
class BESTSLAYER_API UBSBladePresenter : public UObject
{
	GENERATED_BODY()

public:
	void Start(UBSModelPresenter& InPresenter);
	void Stop();
	void Advance();
	bool ShowsProps() const { return Blades.Num() > 0; }

private:
	TWeakObjectPtr<UBSModelPresenter> Presenter;
	TWeakObjectPtr<UBSHeroCombatComponent> Combat;
	/** Une par lame en vol, réemployées. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Blades;
	FString MeshPath;
	float MeshScale = 1.f;
	/** Axe de rotation de la croix dans son maillage : sa plus petite épaisseur. */
	FVector ThinAxis = FVector::UpVector;
	/** Emplacements de matériau des lames du dos. */
	TArray<int32> BackSlots;
	bool bBackHidden = false;

	USkeletalMeshComponent* BodyMesh() const;
	UStaticMeshComponent* AddBlade();
	void ShowBack(bool bShow);
};
