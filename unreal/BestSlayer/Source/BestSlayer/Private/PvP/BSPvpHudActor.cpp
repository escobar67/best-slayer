#include "PvP/BSPvpHudActor.h"

#include "BestSlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Progression/BSProgressionSubsystem.h"
#include "PvP/BSPvpDirector.h"
#include "PvP/BSPvpScreens.h"
#include "UI/BSCombatHudWidget.h"
#include "UI/BSOfferScreenWidget.h"
#include "UI/Hud/BSRunHudFill.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuWidget.h"

namespace BSPvpHudActorImpl
{
	/** Sous l'écran des cartes (20). */
	constexpr int32 HudLayer = 10;
	constexpr int32 PageLayer = 15;
}

TSharedRef<FBSPvpScreenData> ABSPvpHud::EnsureData()
{
	if (!Data.IsValid()) { Data = FBSPvpScreenData::Read(); }
	return Data.ToSharedRef();
}

bool ABSPvpHud::AllowsMotion()
{
	const FBSMenuSettings& O = EnsureData()->Options;
	return O.Cinematic < 2 && !O.bReduceMotion;
}

void ABSPvpHud::BeginPlay()
{
	// Le HUD de la partie solo n'est pas créé : celui du PvP le remplace
	ABSCombatHud::BeginPlay();
	if (UBSCombatHudWidget* Old = GetCombatHud()) { Old->RemoveFromParent(); }
	bPauseDuringOffer = false; // aucune pause en duel (GDD D5)
	Images = NewObject<UBSMenuTextures>(this);
	const TSharedRef<FBSPvpScreenData> D = EnsureData();
	LoadCardTexts();
	if (UBSOfferScreenWidget* Cards = GetOfferScreen())
	{
		Cards->ShareTextures(Images);
		Cards->bReduceMotion = D->Options.bReduceMotion;
		Cards->bPhotosensitive = D->Options.bPhotosensitive;
		const TWeakObjectPtr<ABSPvpHud> Self(this);
		Cards->DescribeCards = [Self](TArray<FBSRunOfferExtra>& Out, int32& OutRerolls)
		{
			if (ABSPvpHud* Me = Self.Get()) { Me->DescribeCards(Out, OutRerolls); }
		};
		Cards->AskReroll = [Self]()
		{
			const ABSPvpHud* Me = Self.Get();
			UBSProgressionSubsystem* P = Me ? Me->GetWorld()->GetSubsystem<UBSProgressionSubsystem>() : nullptr;
			return P && P->RerollShownOffer();
		};
	}
}

void ABSPvpHud::LoadCardTexts()
{
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("../ui/cards/card_art.json"), CardArt, Errors);
	FBSFlatJson Loot;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Loot, Errors)) { Forms.Load(Loot, Errors); }
	FBSMenuFiles Files;
	BSMenuDataLoader::LoadFiles(Files, Errors);
	HeroSheets = Files.Heroes;
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Cartes du PvP : %s"), *Error); }
}

void ABSPvpHud::DescribeCards(TArray<FBSRunOfferExtra>& Out, int32& OutRerolls)
{
	const UBSProgressionSubsystem* P = GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	const FBSPlayerProgress* Me = P && P->GetRun() ? P->GetRun()->Player(P->LocalSlot) : nullptr;
	if (!Me)
	{
		return;
	}
	const int32 At = BSMenuCatalog::HeroIds().Find(Me->HeroId);
	if (Book.HeroId() != Me->HeroId && HeroSheets.IsValidIndex(At))
	{
		Book.Load(Me->HeroId, HeroSheets[At], P->GetData().Stats, P->GetData().Xp.PickupRadiusM, EnsureData()->Catalog.Texts);
	}
	OutRerolls = P->ShownRerolls();
	for (int32 I = 0; const FBSItemDef* Def = P->ShownCard(I); ++I)
	{
		Out.Add(BSRunHudFill::Extra(*Me, *Def, CardArt, Book, P->GetData().Stats, Forms, P->StatsOf(P->LocalSlot)));
	}
}

void ABSPvpHud::GiveInputTo(UUserWidget& Page)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}
	PC->FlushPressedKeys();
	PC->bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Page.TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	PC->SetInputMode(Mode);
}

void ABSPvpHud::OpenLobby(const FString& LocalHero, int64 Seed, const TArray<FString>& Choices)
{
	APlayerController* PC = GetOwningPlayerController();
	LobbyPage = PC ? CreateWidget<UBSPvpLobbyWidget>(PC, UBSPvpLobbyWidget::StaticClass()) : nullptr;
	if (LobbyPage)
	{
		LobbyPage->Setup(EnsureData(), Images, LocalHero, Seed, Choices);
		LobbyPage->AddToViewport(BSPvpHudActorImpl::PageLayer);
		GiveInputTo(*LobbyPage);
	}
}

void ABSPvpHud::CloseLobby()
{
	if (LobbyPage)
	{
		LobbyPage->RemoveFromParent();
		LobbyPage = nullptr;
	}
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void ABSPvpHud::OpenMatch(ABSPvpDirector& InDirector)
{
	Director = &InDirector;
	APlayerController* PC = GetOwningPlayerController();
	Vitals = PC ? CreateWidget<UBSPvpHudWidget>(PC, UBSPvpHudWidget::StaticClass()) : nullptr;
	if (Vitals)
	{
		Vitals->Setup(EnsureData(), Images, &InDirector);
		Vitals->AddToViewport(BSPvpHudActorImpl::HudLayer);
	}
}

const FBSPvpLobby* ABSPvpHud::GetLobby() const { return LobbyPage ? LobbyPage->GetLobby() : nullptr; }
EBSPvpEndAnswer ABSPvpHud::GetEndAnswer() const { return EndPage ? EndPage->GetAnswer() : EBSPvpEndAnswer::None; }

bool ABSPvpHud::TakeKey(const FKey& Key, bool bRepeat)
{
	const UBSOfferScreenWidget* Cards = GetOfferScreen();
	// Un écran plein ou les cartes ouvertes reçoivent leurs touches eux-mêmes
	return Vitals && !LobbyPage && !EndPage && !(Cards && Cards->IsOfferOpen()) && Vitals->TakeKey(Key, bRepeat);
}

void ABSPvpHud::SetCombatHudVisible(bool bShow)
{
	if (Vitals) { Vitals->SetShown(bShow); }
}

void ABSPvpHud::OpenEnd()
{
	const ABSPvpDirector* D = Director.Get();
	APlayerController* PC = GetOwningPlayerController();
	if (UBSOfferScreenWidget* Cards = GetOfferScreen(); Cards && Cards->IsOfferOpen()) { Cards->ClearOffers(); }
	EndPage = D && PC ? CreateWidget<UBSPvpEndWidget>(PC, UBSPvpEndWidget::StaticClass()) : nullptr;
	if (EndPage)
	{
		EndPage->Setup(EnsureData(), Images, *D);
		EndPage->AddToViewport(BSPvpHudActorImpl::PageLayer);
		GiveInputTo(*EndPage);
	}
}

void ABSPvpHud::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FBSPvpMatch* Match = Director.IsValid() ? Director->GetMatch() : nullptr;
	if (!Match || !Match->IsFinished() || EndPage)
	{
		return;
	}
	// Heure réelle : la chute du Fanal passe au ralenti
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (EndedAt < 0.0) { EndedAt = Now; }
	if (Now - EndedAt >= static_cast<double>(EnsureData()->End.DelayS)) { OpenEnd(); }
}
