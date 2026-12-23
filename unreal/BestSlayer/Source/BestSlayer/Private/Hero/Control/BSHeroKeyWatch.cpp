#include "Hero/Control/BSHeroKeyWatch.h"

#include "Core/BSInputBinder.h"
#include "Core/BSLastDevice.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Hero/Control/BSHeroInput.h"
#include "Input/Events.h"

namespace BSHeroKeyWatchDetail
{
	FBSLastDevice& Device()
	{
		static FBSLastDevice Last;
		return Last;
	}
}

bool FBSHeroKeyWatch::IsOnPad() { return BSHeroKeyWatchDetail::Device().IsPad(); }

TSharedPtr<FBSHeroKeyWatch> FBSHeroKeyWatch::Start()
{
	const TSharedPtr<FBSHeroKeyWatch> Watch = MakeShared<FBSHeroKeyWatch>();
	if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().RegisterInputPreProcessor(Watch); }
	return Watch;
}

void FBSHeroKeyWatch::Stop(TSharedPtr<FBSHeroKeyWatch>& Watch)
{
	if (Watch.IsValid() && FSlateApplication::IsInitialized()) { FSlateApplication::Get().UnregisterInputPreProcessor(Watch); }
	Watch.Reset();
}

void FBSHeroKeyWatch::Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor)
{
	if (!SlateApp.IsActive()) { Gate.Clear(); }
}

uint32 FBSHeroKeyWatch::ButtonOf(const FKey& Key)
{
	struct FKeyAction
	{
		const TCHAR* Id;
		uint32 Button;
	};
	static const FKeyAction Actions[] = {{TEXT("attack"), BSHeroButton::Attack}, {TEXT("jump"), BSHeroButton::Jump},
		{TEXT("dash"), BSHeroButton::Dash}, {TEXT("skill"), BSHeroButton::Skill}, {TEXT("ultimate"), BSHeroButton::Ultimate}};
	for (const FKeyAction& One : Actions)
	{
		if (UBSInputBinder::IsKeyOf(Key, One.Id)) { return One.Button; }
	}
	return 0;
}

bool FBSHeroKeyWatch::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	BSHeroKeyWatchDetail::Device().NoteKey(UBSInputBinder::NameOf(InKeyEvent.GetKey()));
	const uint32 Button = ButtonOf(InKeyEvent.GetKey());
	if (Button != 0) { Gate.Down(InKeyEvent.GetKey().GetFName().ToString(), Button, InKeyEvent.IsRepeat()); }
	return false;
}

bool FBSHeroKeyWatch::HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	Gate.Up(InKeyEvent.GetKey().GetFName().ToString());
	return false;
}

bool FBSHeroKeyWatch::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	BSHeroKeyWatchDetail::Device().NoteKey(UBSInputBinder::NameOf(MouseEvent.GetEffectingButton()));
	const uint32 Button = ButtonOf(MouseEvent.GetEffectingButton());
	if (Button != 0) { Gate.Down(MouseEvent.GetEffectingButton().GetFName().ToString(), Button, false); }
	return false;
}

bool FBSHeroKeyWatch::HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	Gate.Up(MouseEvent.GetEffectingButton().GetFName().ToString());
	return false;
}

bool FBSHeroKeyWatch::HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	const FVector2D Moved(MouseEvent.GetCursorDelta());
	BSHeroKeyWatchDetail::Device().NoteMouse(Moved.X, Moved.Y, FPlatformTime::Seconds());
	return false;
}

bool FBSHeroKeyWatch::HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent)
{
	BSHeroKeyWatchDetail::Device().NoteAxis(UBSInputBinder::NameOf(InAnalogInputEvent.GetKey()), InAnalogInputEvent.GetAnalogValue());
	return false;
}
