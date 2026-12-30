#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Loading/BSOpeningRules.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BSOpeningProbe.generated.h"

/**
 * -BSOuverture : ouvre le jeu comme un joueur le ferait (accueil, banc d'essai, « Lancer », voile, partie sans pilote), écrit
 * Saved/Livraison/ouverture.json et ferme. Lancé par unreal/tools/livrer.ps1 ; sans ce drapeau, n'existe pas.
 */
UCLASS()
class BESTSLAYER_API UBSOpeningProbe : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	bool Step(float DeltaTime);
	void WriteReport() const;

	FBSOpeningRules Rules;
	FTSTicker::FDelegateHandle Ticker;
	double LastAt = 0.0;
	/** Plus petite part de finesse laissée par le gardien. */
	float LowestShare = 1.f;
	int32 Frames = 0;
};
