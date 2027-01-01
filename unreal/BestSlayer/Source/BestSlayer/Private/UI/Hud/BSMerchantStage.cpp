#include "UI/Hud/BSMerchantStage.h"

#include "Core/BSInputBinder.h"
#include "Core/BSSettingsSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Engine/World.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "InputCoreTypes.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchPlay.h"
#include "UI/Hud/BSMerchantScreen.h"
#include "UI/Hud/BSRunHudStats.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "Core/BSLangue.h"

namespace BSMerchantStageDetail
{
	FBSMerchantView Read(const ABSMatchDirector& D, const FBSFlatJson& Art)
	{
		FBSMerchantView Out;
		int32 Level = 0;
		float Share = 0.f;
		D.GetProgress(Level, Out.Gold, Share);
		if (const FBSMerchantStall* Stall = D.GetStall())
		{
			for (const FBSMerchantEntry& E : Stall->Entries)
			{
				FBSMerchantRow Row;
				Row.Name = BSLangue::Tr(E.Item.Name);
				Row.Rarity = E.Item.Rarity;
				Row.Description = BSLangue::ShowLines(E.Item.Description);
				Row.Curse = E.Curse;
				Row.Pitch = E.Pitch;
				Row.Emblem = BSRunHudArt::Emblem(Art, E.Item);
				Row.Price = E.Price;
				Row.Discount = E.Discount;
				Row.bSold = E.bSold;
				Out.Rows.Add(Row);
			}
		}
		if (const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get())
		{
			// Une flèche, Entrée ou un clic choisi pour Interagir garde son rôle de menu : l'écran annonce alors Échap
			bool bBusy = false;
			for (const FKey& Core : {EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::Enter})
			{
				bBusy = bBusy || UBSInputBinder::IsKeyOf(Core, TEXT("interact"));
			}
			if (!bBusy) { Out.CloseKey[0] = Mine->KeyLabel(TEXT("interact"), false); }
			Out.CloseKey[1] = Mine->KeyLabel(TEXT("interact"), true);
		}
		return Out;
	}
}

bool BSMerchantStage::Open(ABSMatchDirector& Director)
{
	UBSMenuSubsystem* Menus = Director.GetWorld() != nullptr ? Director.GetWorld()->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	if (Menus == nullptr || Director.bTeamPlay || Director.GetStall() == nullptr)
	{
		return false;
	}
	const TSharedRef<FBSFlatJson> Art = MakeShared<FBSFlatJson>();
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadFile(BSGamePaths::Asset(TEXT("ui/cards/card_art.json")), *Art, Errors);
	static const FBSMenuTexts Unused; // seules les fenêtres de confirmation les lisent : l'étal n'en a pas
	const TSharedPtr<FBSMerchantScreen> Screen = MakeShared<FBSMerchantScreen>(Unused, BSMerchantStageDetail::Read(Director, *Art));
	const TWeakObjectPtr<ABSMatchDirector> WeakDirector(&Director);
	return Menus->OpenGuest(Screen, [Screen, WeakDirector, Art](const FBSMenuEvent& Event)
	{
		ABSMatchDirector* D = WeakDirector.Get();
		if (D == nullptr || Event.Id != TEXT("buy"))
		{
			return;
		}
		const FString Refusal = D->BuyAs(1, FCString::Atoi(*Event.Arg));
		Screen->SetView(BSMerchantStageDetail::Read(*D, *Art));
		Screen->Answer(Refusal.IsEmpty() ? FString() : BSMatchPlay::RefusalText(Refusal));
	});
}
