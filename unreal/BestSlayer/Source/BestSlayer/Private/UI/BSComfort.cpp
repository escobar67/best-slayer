#include "UI/BSComfort.h"

namespace BSComfortDetail
{
	FBSComfort Current;
}

const FBSComfort& BSComfort::Get() { return BSComfortDetail::Current; }

void BSComfort::Set(const FBSComfort& Now)
{
	BSComfortDetail::Current = Now;
	BSComfortDetail::Current.TextScale = FMath::Clamp(Now.TextScale, TextMin, TextMax);
	BSComfortDetail::Current.HudScale = FMath::Clamp(Now.HudScale, HudMin, HudMax);
	BSComfortDetail::Current.HudOpacity = FMath::Clamp(Now.HudOpacity, HudFaint, 1.f);
}

float BSComfort::Grown(float Px, float TextScale)
{
	// 28 px et moins : tout l'agrandissement ; 56 px et plus : un gros tiers. Un titre de 88 px à 150 % sortirait de l'écran
	constexpr float Small = 28.f, Large = 56.f, LargeShare = 0.35f;
	const float T = FMath::Clamp((Px - Small) / (Large - Small), 0.f, 1.f);
	const float Share = 1.f + (LargeShare - 1.f) * T;
	return FMath::Max(Px * (1.f + (TextScale - 1.f) * Share), FloorPx);
}

float BSComfort::Grown(float Px) { return Grown(Px, Get().TextScale); }

float BSComfort::Pace(double Setting, bool bAlone)
{
	return bAlone ? FMath::Clamp(static_cast<float>(Setting), 0.8f, 1.f) : 1.f;
}

namespace BSComfortDetail
{
	template <int32 N>
	bool HasWord(const FString& Device, const TCHAR* const (&Words)[N])
	{
		for (const TCHAR* Word : Words)
		{
			if (Device.Contains(Word)) { return true; }
		}
		return false;
	}
}

bool BSComfort::IsSony()
{
	const EBSKeyArt Art = Get().KeyArt;
	return Art == EBSKeyArt::PlayStation || (Art == EBSKeyArt::Auto && Get().bSonyPad);
}

bool BSComfort::IsSwitch()
{
	const EBSKeyArt Art = Get().KeyArt;
	return Art == EBSKeyArt::Switch || (Art == EBSKeyArt::Auto && Get().bSwitchPad && !Get().bSonyPad);
}

bool BSComfort::IsSonyName(const FString& Device)
{
	static const TCHAR* const Words[] = {TEXT("DualSense"), TEXT("DualShock"), TEXT("PS4"), TEXT("PS5"), TEXT("PlayStation"), TEXT("Sony")};
	return BSComfortDetail::HasWord(Device, Words);
}

bool BSComfort::IsSwitchName(const FString& Device)
{
	static const TCHAR* const Words[] = {TEXT("Nintendo"), TEXT("Switch"), TEXT("Joy-Con"), TEXT("Pro Controller")};
	return BSComfortDetail::HasWord(Device, Words);
}
