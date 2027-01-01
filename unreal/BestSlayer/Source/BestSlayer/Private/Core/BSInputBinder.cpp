#include "Core/BSInputBinder.h"

#include "Core/BSSettingsSubsystem.h"
#include "Core/BSStickSideModifier.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

float UBSInputBinder::StickDeadZone() { return static_cast<float>(UBSSettingsSubsystem::Current().StickDeadZone); }

std::string UBSInputBinder::NameOf(const FKey& Key) { return BSSaveJson::ToUtf8(Key.GetFName().ToString()); }

namespace BSInputBinderDetail
{
	/** Une des touches de l'action, dans la disposition du joueur, répond à Test. */
	template <typename TTest>
	bool AnyKey(const TCHAR* Id, bool bKeyboardOnly, const TTest& Test)
	{
		const UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get();
		static const std::vector<FBSMappedKey> Start = BSSettingsModel::Resolve(BSSettingsModel::DefaultBindings(), FBSKeyLayout());
		const std::string Wanted = BSSaveJson::ToUtf8(Id);
		for (const FBSMappedKey& Line : Settings != nullptr ? Settings->GetMappedKeys() : Start)
		{
			if (Line.Action == Wanted && !(bKeyboardOnly && BSSettingsModel::SlotOf(Line.Key) == EBSBindSlot::Gamepad)
				&& Test(FKey(FName(*BSSaveJson::FromUtf8(Line.Key)))))
			{
				return true;
			}
		}
		return false;
	}
}

bool UBSInputBinder::WasJustPressed(const APlayerController& From, const TCHAR* Id, bool bKeyboardOnly)
{
	return BSInputBinderDetail::AnyKey(Id, bKeyboardOnly, [&From](const FKey& Key) { return From.WasInputKeyJustPressed(Key); });
}

bool UBSInputBinder::WasJustReleased(const APlayerController& From, const TCHAR* Id)
{
	return BSInputBinderDetail::AnyKey(Id, false, [&From](const FKey& Key) { return From.WasInputKeyJustReleased(Key); });
}

bool UBSInputBinder::IsDown(const APlayerController& From, const TCHAR* Id)
{
	return BSInputBinderDetail::AnyKey(Id, false, [&From](const FKey& Key) { return From.IsInputKeyDown(Key); });
}

bool UBSInputBinder::IsKeyOf(const FKey& Key, const TCHAR* Id)
{
	return BSInputBinderDetail::AnyKey(Id, false, [&Key](const FKey& Mine) { return Mine == Key; });
}

FString UBSInputBinder::LabelOf(const UInputAction* Action, bool bGamepad) const
{
	const UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get();
	const FBSKeyLayout Layout = Settings != nullptr ? Settings->GetKnownLayout() : FBSKeyLayout();
	std::vector<std::string> Mine;
	if (Context != nullptr)
	{
		for (const FEnhancedActionKeyMapping& Line : Context->GetMappings())
		{
			if (Line.Action == Action) { Mine.push_back(NameOf(Line.Key)); }
		}
	}
	return BSSettingsModel::LabelOf(Layout.ToPhysical(BSSettingsModel::BestKey(Mine, bGamepad ? EBSBindSlot::Gamepad : EBSBindSlot::Keyboard)), Layout);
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
	for (const FBSMappedKey& Line : Lines)
	{
		const FKey Key(FName(*BSSaveJson::FromUtf8(Line.Key)));
		UInputAction* Action = Find(BSSaveJson::FromUtf8(Line.Action));
		if (Action != nullptr && Key.IsValid())
		{
			Map(Action, Key, Line.Kind);
		}
	}
	for (int32 i = 0; i < Yielding.Num(); ++i)
	{
		if (!BSSettingsModel::FreeKeys({NameOf(YieldingKeys[i])}, Lines).empty())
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
	std::string Stick;
	EBSMapKind Side = EBSMapKind::Button;
	// Un seul sens du stick sert à cet axe : lu sur le stick entier, il reste progressif, avec la même zone morte ronde
	const bool bSide = Kind != EBSMapKind::Button && Kind != EBSMapKind::Stick && BSSettingsModel::StickSideOf(NameOf(Key), Stick, Side);
	FEnhancedActionKeyMapping& Line = Context->MapKey(Action, bSide ? FKey(FName(*BSSaveJson::FromUtf8(Stick))) : Key);
	if (Kind == EBSMapKind::Stick || bSide)
	{
		UInputModifierDeadZone* Dead = NewObject<UInputModifierDeadZone>(Context);
		Dead->LowerThreshold = StickDeadZone();
		PosedZone = Dead->LowerThreshold;
		Dead->UpperThreshold = 1.f;
		Dead->Type = EDeadZoneType::Radial;
		Line.Modifiers.Add(Dead);
		if (bSide)
		{
			UBSStickSideModifier* Only = NewObject<UBSStickSideModifier>(Context);
			Only->Set(Side, Kind);
			Line.Modifiers.Add(Only);
		}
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
	// La zone morte est écrite dans chaque ligne de stick : la changer refait les lignes
	if (BSHasPart(Part, EBSSettingsPart::Bindings) || (PosedZone >= 0.f && PosedZone != StickDeadZone()))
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
