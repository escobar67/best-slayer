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
	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		if (ABSPvpHud* Hud = Screens()) { Hud->ReleaseKey(InKeyEvent.GetKey()); }
		return false; // le héros voit toujours une touche se relâcher
	}
	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		ABSPvpHud* Hud = Screens();
		return Hud && Hud->TakeMouse(FVector2D(MouseEvent.GetScreenSpacePosition()), false);
	}
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		ABSPvpHud* Hud = Screens();
		return Hud && (Hud->TakeMouse(FVector2D(MouseEvent.GetScreenSpacePosition()), MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
			|| Hud->TakeKey(MouseEvent.GetEffectingButton(), false));
	}
	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		if (ABSPvpHud* Hud = Screens()) { Hud->ReleaseKey(MouseEvent.GetEffectingButton()); }
		return false;
	}
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override { return HandleMouseButtonDownEvent(SlateApp, MouseEvent); }
	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent) override
	{
		const float Turn = InWheelEvent.GetWheelDelta();
		return Turn != 0.f && Take(Turn > 0.f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown, false);
	}

private:
	bool Take(const FKey& Key, bool bRepeat) const
	{
		ABSPvpHud* Hud = Screens();
		return Hud && Hud->TakeKey(Key, bRepeat);
	}

	/** Écrans du joueur, quand ils peuvent prendre une touche ; nullptr sinon. */
	ABSPvpHud* Screens() const
	{
		const ABSPvpPlayerController* PC = Hand.Get();
		const UWorld* World = PC ? PC->GetWorld() : nullptr;
		if (!World || PC->IsPiloted() || UBSMenuTransit::IsHiding(World) || UBSMenuTransit::IsLeaving(World))
		{
			return nullptr;
		}
		// Console ouverte : les touches écrivent dedans
		const UGameViewportClient* View = World->GetGameViewport();
		if (View && View->ViewportConsole && View->ViewportConsole->ConsoleActive())
		{
			return nullptr;
		}
		return PC->GetHUD<ABSPvpHud>();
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
