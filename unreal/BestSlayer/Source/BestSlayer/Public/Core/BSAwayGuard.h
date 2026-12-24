#pragma once

#include "CoreMinimal.h"
#include "Core/BSAwayRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "BSAwayGuard.generated.h"

/** Surveille la fenêtre et la manette (FBSAwayRules), puis demande la pause aux menus ou lâche les touches du héros. */
UCLASS()
class BESTSLAYER_API UBSAwayGuard : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	FBSAwayRules Rules;
};
