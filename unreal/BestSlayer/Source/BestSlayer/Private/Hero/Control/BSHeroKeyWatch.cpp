#include "Hero/Control/BSHeroKeyWatch.h"

#include "Core/BSInputBinder.h"
#include "Framework/Application/SlateApplication.h"
#include "Hero/Control/BSHeroInput.h"
#include "Input/Events.h"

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
	static const TPair<const TCHAR*, uint32> Actions[] = {{TEXT("attack"), BSHeroButton::Attack}, {TEXT("jump"), BSHeroButton::Jump},
		{TEXT("dash"), BSHeroButton::Dash}, {TEXT("skill"), BSHeroButton::Skill}, {TEXT("ultimate"), BSHeroButton::Ultimate}};
	for (const TPair<const TCHAR*, uint32>& One : Actions)
	{
		if (UBSInputBinder::IsKeyOf(Key, One.Key)) { return One.Value; }
	}
	return 0;
}

bool FBSHeroKeyWatch::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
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
	const uint32 Button = ButtonOf(MouseEvent.GetEffectingButton());
	if (Button != 0) { Gate.Down(MouseEvent.GetEffectingButton().GetFName().ToString(), Button, false); }
	return false;
}

bool FBSHeroKeyWatch::HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	Gate.Up(MouseEvent.GetEffectingButton().GetFName().ToString());
	return false;
}
