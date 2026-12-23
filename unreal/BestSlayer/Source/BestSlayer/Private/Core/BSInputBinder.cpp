#include "Core/BSInputBinder.h"

#include "Core/BSSettingsSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace BSInputBinderDetail
{
	/** Même zone morte que le reste du jeu : un stick usé ne dérive pas. */
	constexpr float StickDeadZone = 0.2f;
}

std::string UBSInputBinder::NameOf(const FKey& Key) { return BSSaveJson::ToUtf8(Key.GetFName().ToString()); }

namespace BSInputBinderDetail
{
	const TCHAR* const TopRow[9][2] = {{TEXT("One"), TEXT("Ampersand")}, {TEXT("Two"), TEXT("E_AccentAigu")}, {TEXT("Three"), TEXT("Quote")},
		{TEXT("Four"), TEXT("Apostrophe")}, {TEXT("Five"), TEXT("LeftParantheses")}, {TEXT("Six"), TEXT("Hyphen")},
		{TEXT("Seven"), TEXT("E_AccentGrave")}, {TEXT("Eight"), TEXT("Underscore")}, {TEXT("Nine"), TEXT("C_Cedille")}};
}

int32 UBSInputBinder::DigitOf(const FKey& Key)
{
	for (int32 i = 0; i < 9; ++i)
	{
		if (Key == FKey(BSInputBinderDetail::TopRow[i][0]) || Key == FKey(BSInputBinderDetail::TopRow[i][1]))
		{
			return i + 1;
		}
	}
	return 0;
}

FKey UBSInputBinder::AzertyDigit(int32 Digit)
{
	return FKey(BSInputBinderDetail::TopRow[FMath::Clamp(Digit, 1, 9) - 1][1]);
}

bool UBSInputBinder::WasJustPressed(const APlayerController& From, const TCHAR* Id, bool bKeyboardOnly)
{
	const UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get();
	static const std::vector<FBSMappedKey> Start = BSSettingsModel::Resolve(BSSettingsModel::DefaultBindings(), FBSKeyLayout());
	const std::string Wanted = BSSaveJson::ToUtf8(Id);
	for (const FBSMappedKey& Line : Settings != nullptr ? Settings->GetMappedKeys() : Start)
	{
		if (Line.Action == Wanted && !(bKeyboardOnly && BSSettingsModel::SlotOf(Line.Key) == EBSBindSlot::Gamepad)
			&& From.WasInputKeyJustPressed(FKey(FName(*BSSaveJson::FromUtf8(Line.Key)))))
		{
			return true;
		}
	}
	return false;
}

FString UBSInputBinder::LabelOf(const UInputAction* Action, bool bGamepad) const
{
	const UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get();
	const FBSKeyLayout Layout = Settings != nullptr ? Settings->GetKnownLayout() : FBSKeyLayout();
	if (Context != nullptr)
	{
		for (const FEnhancedActionKeyMapping& Line : Context->GetMappings())
		{
			if (Line.Action == Action && Line.Key.IsGamepadKey() == bGamepad)
			{
				return BSSettingsModel::LabelOf(Layout.ToPhysical(NameOf(Line.Key)), Layout);
			}
		}
	}
	return BSSettingsModel::LabelOf(std::string(), Layout);
}

void UBSInputBinder::Setup(APlayerController* InPlayer, UInputMappingContext* InContext, const TArray<FBSBoundAction>& InBound,
	const TArray<UInputAction*>& InYielding)
{
	Player = InPlayer;
	Context = InContext;
	Bound = InBound;
	Yielding.Reset();
	YieldingKeys.Reset();
	if (Context == nullptr)
	{
		return;
	}
	for (const FEnhancedActionKeyMapping& Line : Context->GetMappings())
	{
		for (UInputAction* Fixed : InYielding)
		{
			if (Fixed != nullptr && Line.Action == Fixed)
			{
				Yielding.Add(FBSBoundAction(TEXT("fixe"), Fixed));
				YieldingKeys.Add(Line.Key);
			}
		}
	}
	Unfollow();
	if (UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get())
	{
		ChangedHandle = Settings->OnChanged.AddUObject(this, &UBSInputBinder::HandleSettings);
	}
	Rebuild();
}

void UBSInputBinder::Rebuild()
{
	if (Context == nullptr)
	{
		return;
	}
	const UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get();
	const std::vector<FBSMappedKey> Lines = Settings != nullptr ? Settings->GetMappedKeys()
		: BSSettingsModel::Resolve(BSSettingsModel::DefaultBindings(), FBSKeyLayout());
	for (const FBSBoundAction& Entry : Bound)
	{
		Context->UnmapAllKeysFromAction(Entry.Action);
	}
	for (const FBSBoundAction& Entry : Yielding)
	{
		Context->UnmapAllKeysFromAction(Entry.Action);
	}
	TSet<FKey> Taken;
	for (const FBSMappedKey& Line : Lines)
	{
		const FKey Key(FName(*BSSaveJson::FromUtf8(Line.Key)));
		UInputAction* Action = Find(BSSaveJson::FromUtf8(Line.Action));
		if (Action != nullptr && Key.IsValid())
		{
			Map(Action, Key, Line.Kind);
			Taken.Add(Key);
		}
	}
	for (int32 i = 0; i < Yielding.Num(); ++i)
	{
		if (!Taken.Contains(YieldingKeys[i]))
		{
			Context->MapKey(Yielding[i].Action, YieldingKeys[i]);
		}
	}
	const APlayerController* Owner = Player.Get();
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Owner != nullptr ? Owner->GetLocalPlayer() : nullptr))
	{
		Input->RequestRebuildControlMappings();
	}
}

UInputAction* UBSInputBinder::Find(const FString& Id) const
{
	for (const FBSBoundAction& Entry : Bound)
	{
		if (Entry.Id == Id)
		{
			return Entry.Action;
		}
	}
	return nullptr;
}

void UBSInputBinder::Map(UInputAction* Action, const FKey& Key, EBSMapKind Kind)
{
	FEnhancedActionKeyMapping& Line = Context->MapKey(Action, Key);
	if (Kind == EBSMapKind::Stick)
	{
		UInputModifierDeadZone* Dead = NewObject<UInputModifierDeadZone>(Context);
		Dead->LowerThreshold = BSInputBinderDetail::StickDeadZone;
		Dead->UpperThreshold = 1.f;
		Dead->Type = EDeadZoneType::Radial;
		Line.Modifiers.Add(Dead);
		return;
	}
	if (Kind == EBSMapKind::Up || Kind == EBSMapKind::Down)
	{
		UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
		Swizzle->Order = EInputAxisSwizzle::YXZ;
		Line.Modifiers.Add(Swizzle);
	}
	if (Kind == EBSMapKind::Left || Kind == EBSMapKind::Down)
	{
		Line.Modifiers.Add(NewObject<UInputModifierNegate>(Context));
	}
}

void UBSInputBinder::HandleSettings(EBSSettingsPart Part)
{
	if (BSHasPart(Part, EBSSettingsPart::Bindings))
	{
		Rebuild();
	}
}

void UBSInputBinder::Unfollow()
{
	if (UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get(); Settings != nullptr && ChangedHandle.IsValid())
	{
		Settings->OnChanged.Remove(ChangedHandle);
	}
	ChangedHandle.Reset();
}

void UBSInputBinder::BeginDestroy()
{
	Unfollow();
	Super::BeginDestroy();
}
