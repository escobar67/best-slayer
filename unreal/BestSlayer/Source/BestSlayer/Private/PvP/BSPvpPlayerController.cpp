#include "PvP/BSPvpPlayerController.h"

#include "Engine/Console.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "PvP/BSPvpHudActor.h"
#include "UI/Menus/BSMenuTransit.h"

/** Voit les touches avant le jeu et garde celles des menus du PvP. */
class FBSPvpKeyTaker : public IInputProcessor
{
public:
	explicit FBSPvpKeyTaker(ABSPvpPlayerController* InHand) : Hand(InHand) {}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override { return Take(InKeyEvent.GetKey(), InKeyEvent.IsRepeat()); }
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override { return Take(MouseEvent.GetEffectingButton(), false); }

private:
	bool Take(const FKey& Key, bool bRepeat) const
	{
		const ABSPvpPlayerController* PC = Hand.Get();
		const UWorld* World = PC ? PC->GetWorld() : nullptr;
		if (!World || PC->IsPiloted() || UBSMenuTransit::IsHiding(World) || UBSMenuTransit::IsLeaving(World))
		{
			return false;
		}
		// Console ouverte : les touches écrivent dedans
		const UGameViewportClient* View = World->GetGameViewport();
		if (View && View->ViewportConsole && View->ViewportConsole->ConsoleActive())
		{
			return false;
		}
		ABSPvpHud* Hud = PC->GetHUD<ABSPvpHud>();
		return Hud && Hud->TakeKey(Key, bRepeat);
	}

	TWeakObjectPtr<ABSPvpPlayerController> Hand;
};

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
