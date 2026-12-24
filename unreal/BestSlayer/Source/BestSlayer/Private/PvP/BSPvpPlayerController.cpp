#include "PvP/BSPvpPlayerController.h"

#include "PvP/BSPvpKeyTaker.h"

void ABSPvpPlayerController::BeginPlay()
{
	Super::BeginPlay();
	// Inscrit après le guet des touches du parent, qui doit les voir toutes
	Taker = MakeShared<FBSPvpKeyTaker>(this);
	if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().RegisterInputPreProcessor(Taker); }
}

void ABSPvpPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Taker.IsValid() && FSlateApplication::IsInitialized()) { FSlateApplication::Get().UnregisterInputPreProcessor(Taker); }
	Taker.Reset();
	Super::EndPlay(EndPlayReason);
}
