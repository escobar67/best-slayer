#include "Core/BSAwayGuard.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Control/BSHeroKeyWatch.h"
#include "Kismet/GameplayStatics.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchPlayerController.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"
#include "UnrealClient.h"

TStatId UBSAwayGuard::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBSAwayGuard, STATGROUP_Tickables);
}

bool UBSAwayGuard::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBSAwayGuard::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	UBSMenuSubsystem* Menus = World->GetSubsystem<UBSMenuSubsystem>();
	APlayerController* Player = World->GetFirstPlayerController();
	if (Menus == nullptr || Player == nullptr || Player->GetPawn() == nullptr || !FSlateApplication::IsInitialized()) { return; }
	const UGameViewportClient* Client = GEngine != nullptr ? GEngine->GameViewport.Get() : nullptr;
	FBSAwayRules::FNow Now;
	Now.bFront = Client == nullptr || Client->Viewport == nullptr || Client->Viewport->IsForegroundWindow();
	Now.bPadThere = FSlateApplication::Get().IsGamepadAttached();
	Now.bOnPad = FBSHeroKeyWatch::IsOnPad();
	Now.bOnline = UBSMenuSubsystem::IsOnline();
	Now.bVeiled = UBSMenuTransit::IsHiding(World) || UBSMenuTransit::IsLeaving(World);
	// En ligne la partie court même sous un menu : les touches se lâchent quand même
	Now.bFighting = Now.bOnline || (Menus->CanPauseAway() && !UGameplayStatics::IsGamePaused(World));
	const EBSAwayAct Act = Rules.Update(Now);
	if (Act == EBSAwayAct::Pause)
	{
		Menus->PauseAway(FBSAwayRules::PauseText(Rules.Why()));
	}
	else if (Act == EBSAwayAct::Release)
	{
		Player->FlushPressedKeys();
		UBSMatchHeroRig::ReleaseAttack(Player->GetPawn());
		if (ABSMatchPlayerController* MatchPlayer = Cast<ABSMatchPlayerController>(Player)) { MatchPlayer->ReleaseHero(); }
	}
	const FString Said = FBSAwayRules::OnlineText(Act, Rules.Why());
	if (!Said.IsEmpty()) { Menus->ShowNote(Said); }
}
