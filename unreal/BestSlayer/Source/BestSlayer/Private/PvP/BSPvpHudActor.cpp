#include "PvP/BSPvpHudActor.h"

#include "BestSlayer.h"
#include "Data/BSGamePaths.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Progression/BSRunProgression.h"
#include "PvP/BSPvpDirector.h"
#include "PvP/BSPvpEndStage.h"
#include "PvP/BSPvpScreens.h"
#include "UI/BSCombatHudWidget.h"
#include "UI/Hud/BSRunHudFill.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuWidget.h"

namespace BSPvpHudActorImpl
{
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
	Images = UBSMenuSubsystem::PicturesFor(*this);
	LoadCardTexts();
}

void ABSPvpHud::LoadCardTexts()
{
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadFile(BSGamePaths::Asset(TEXT("ui/cards/card_art.json")), CardArt, Errors);
	FBSFlatJson Loot;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Loot, Errors)) { Forms.Load(Loot, Errors); }
	FBSMenuFiles Files;
	BSMenuDataLoader::LoadFiles(Files, Errors);
	HeroSheets = Files.Heroes;
	TArray<FString> Ahead = BSRunHudArt::AllEmblems(CardArt, &Loot, BSRunHudArt::EFor::Duel);
	FBSFlatJson DuelCards;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("pvp_items.json"), DuelCards, Errors))
	{
		for (const FBSFlatJson::FEntry& Entry : DuelCards.Entries) { if (!Entry.bIsNumber && Entry.Key.EndsWith(TEXT(".embleme"))) { Ahead.Add(Entry.Text); } }
	}
	Images->LoadAhead(BSMenuDraw::MatterFiles());
	Images->LoadAhead(Ahead); // la première offre s'ouvre avec ses images
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Cartes du PvP : %s"), *Error); }
}

bool ABSPvpHud::ReadOffer(int32 OfferId, FBSPvpBandOffer& Out)
{
	IBSPvpDesk* Desk = Director.IsValid() ? &Director->Desk() : nullptr;
	const FBSPlayerProgress* Me = Desk ? Desk->Player() : nullptr;
	const FBSProgressionData* Rules = Desk ? Desk->Data() : nullptr;
	FBSPvpDeskOffer Offer;
	if (!Me || !Rules || !Desk->ReadOffer(OfferId, Offer))
	{
		return false;
	}
	const int32 At = BSMenuCatalog::HeroIds().Find(Me->HeroId);
	if (Book.HeroId() != Me->HeroId && HeroSheets.IsValidIndex(At))
	{
		Book.Load(Me->HeroId, HeroSheets[At], Rules->Stats, Rules->Xp.PickupRadiusM, EnsureData()->Catalog.Texts);
	}
	Out.Id = OfferId;
	Out.bBoss = Offer.bBoss;
	Out.Level = Offer.Level;
	Out.Rerolls = Offer.Rerolls;
	Out.Cards = Offer.Cards;
	for (const FBSItemDef& Def : Offer.Items)
	{
		Out.Extras.Add(BSRunHudFill::Extra(*Me, Def, CardArt, Book, Rules->Stats, Forms, Me->Stats));
	}
	return true;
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
		const TWeakObjectPtr<ABSPvpHud> Self(this);
		Vitals->ReadOffer = [Self](int32 OfferId, FBSPvpBandOffer& Out)
		{
			ABSPvpHud* Me = Self.Get();
			return Me && Me->ReadOffer(OfferId, Out);
		};
		Vitals->AddToViewport(BSPvpHudActorImpl::HudLayer);
	}
}

const FBSPvpLobby* ABSPvpHud::GetLobby() const { return LobbyPage ? LobbyPage->GetLobby() : nullptr; }
EBSPvpEndAnswer ABSPvpHud::GetEndAnswer() const { return EndPage ? EndPage->GetAnswer() : EBSPvpEndAnswer::None; }

bool ABSPvpHud::TakeKey(const FKey& Key, bool bRepeat)
{
	// Un écran plein reçoit ses touches lui-même
	return Vitals && !LobbyPage && !EndPage && Vitals->TakeKey(Key, bRepeat);
}

void ABSPvpHud::ReleaseKey(const FKey& Key)
{
	if (Vitals) { Vitals->ReleaseKey(Key); }
}

bool ABSPvpHud::TakeMouse(const FVector2D& ScreenAt, bool bClick)
{
	return Vitals && !LobbyPage && !EndPage && Vitals->TakeMouse(ScreenAt, bClick);
}

void ABSPvpHud::SetCombatHudVisible(bool bShow)
{
	if (Vitals) { Vitals->SetShown(bShow); }
}

void ABSPvpHud::OpenEnd()
{
	ABSPvpDirector* D = Director.Get();
	APlayerController* PC = GetOwningPlayerController();
	EndPage = D && PC ? CreateWidget<UBSPvpEndWidget>(PC, UBSPvpEndWidget::StaticClass()) : nullptr;
	if (EndPage)
	{
		EndStage = GetWorld()->SpawnActor<ABSPvpEndStage>(ABSPvpEndStage::StaticClass(), FTransform(D->GetActorLocation()));
		const bool bStaged = EndStage && EndStage->Build(*D, BSPvpEndModel::ResultFor(D->GetMatch()->GetWinner(), D->LocalTeam()), AllowsMotion());
		EndPage->Setup(EnsureData(), Images, *D, bStaged ? EndStage.Get() : nullptr);
		EndPage->AddToViewport(BSPvpHudActorImpl::PageLayer);
		GiveInputTo(*EndPage);
		if (Vitals) { Vitals->SetShown(false); } // le message de fin s'efface sous le bilan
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
	const float Wait = BSPvpEndModel::OpenDelay(Match->GetEndReason(), EnsureData()->End.DelayS, Director->GetCollapseS());
	if (Now - EndedAt >= static_cast<double>(Wait)) { OpenEnd(); }
}
