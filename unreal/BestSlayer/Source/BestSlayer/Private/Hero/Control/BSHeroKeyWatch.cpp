#include "Hero/Control/BSHeroKeyWatch.h"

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
	if (Key == EKeys::LeftMouseButton || Key == EKeys::Gamepad_RightTrigger) { return BSHeroButton::Attack; }
	if (Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom) { return BSHeroButton::Jump; }
	if (Key == EKeys::LeftShift || Key == EKeys::Gamepad_RightShoulder || Key == EKeys::Gamepad_FaceButton_Right) { return BSHeroButton::Dash; }
	if (Key == EKeys::RightMouseButton || Key == EKeys::Gamepad_LeftTrigger) { return BSHeroButton::Skill; }
	if (Key == EKeys::E || Key == EKeys::Gamepad_FaceButton_Top) { return BSHeroButton::Ultimate; }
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
