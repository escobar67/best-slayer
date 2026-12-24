#pragma once

#include "Engine/Console.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Match/BSMatchPlayerController.h"
#include "PvP/BSPvpHudActor.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"

/** Voit les touches avant le jeu et garde celles des menus du PvP. */
class FBSPvpKeyTaker : public IInputProcessor
{
public:
	/** bInFollows : héros mené par la prédiction du réseau ; ses menus restent au joueur. */
	explicit FBSPvpKeyTaker(ABSMatchPlayerController* InHand, bool bInFollows = false) : Hand(InHand), bFollows(bInFollows) {}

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
		const ABSMatchPlayerController* PC = Hand.Get();
		const UWorld* World = PC ? PC->GetWorld() : nullptr;
		if (!World || (PC->IsPiloted() && !bFollows) || UBSMenuTransit::IsHiding(World) || UBSMenuTransit::IsLeaving(World))
		{
			return nullptr;
		}
		// Liaison perdue en ligne : son écran passe devant les menus de la partie
		const UBSMenuSubsystem* Menus = World->GetSubsystem<UBSMenuSubsystem>();
		if (Menus && Menus->IsMenuOpen())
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

	TWeakObjectPtr<ABSMatchPlayerController> Hand;
	bool bFollows = false;
};
