#include "PvP/BSPvpHudActor.h"

#include "BestSlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Progression/BSProgressionSubsystem.h"
#include "PvP/BSPvpDirector.h"
#include "PvP/BSPvpEndStage.h"
#include "PvP/BSPvpScreens.h"
#include "UI/BSCombatHudWidget.h"
#include "UI/Hud/BSRunHudFill.h"
#include "UI/Menus/BSMenuDataLoader.h"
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
	Images = NewObject<UBSMenuTextures>(this);
	LoadCardTexts();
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

bool ABSPvpHud::ReadOffer(int32 OfferId, FBSPvpBandOffer& Out)
{
	const UBSProgressionSubsystem* P = GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	const FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	const FBSPlayerProgress* Me = Run ? Run->Player(P->LocalSlot) : nullptr;
	const FBSLootOffer* Offer = Me ? Run->Offers().Find(OfferId) : nullptr;
	if (!Offer || Offer->bResolved)
	{
		return false;
	}
	const int32 At = BSMenuCatalog::HeroIds().Find(Me->HeroId);
	if (Book.HeroId() != Me->HeroId && HeroSheets.IsValidIndex(At))
	{
		Book.Load(Me->HeroId, HeroSheets[At], P->GetData().Stats, P->GetData().Xp.PickupRadiusM, EnsureData()->Catalog.Texts);
	}
	Out.Id = OfferId;
	Out.bBoss = Offer->bBoss;
	Out.Level = Offer->Level;
	Out.Rerolls = Run->RerollsLeft(P->LocalSlot, !Offer->bBoss);
	Out.Cards = Run->Cards(OfferId);
	for (const FBSItemDef& Def : Offer->Cards)
	{
		Out.Extras.Add(BSRunHudFill::Extra(*Me, Def, CardArt, Book, P->GetData().Stats, Forms, P->StatsOf(P->LocalSlot)));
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
