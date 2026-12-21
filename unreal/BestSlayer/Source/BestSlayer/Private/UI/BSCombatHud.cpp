#include "UI/BSCombatHud.h"

#include "BestSlayer.h"
#include "Data/BSGameDataSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Math/RandomStream.h"
#include "UI/BSCombatHudWidget.h"
#include "UI/BSHudDataLoader.h"
#include "UI/BSOfferScreenWidget.h"

ABSCombatHud::ABSCombatHud()
{
	CombatHudClass = UBSCombatHudWidget::StaticClass();
	OfferScreenClass = UBSOfferScreenWidget::StaticClass();
}

void ABSCombatHud::BeginPlay()
{
	Super::BeginPlay();
	const FString DataDir = UBSGameDataSubsystem::ResolveDataDirectory();
	TArray<FString> Errors;
	if (!FBSHudDataLoader::Load(DataDir, Tuning, Errors))
	{
		// Réglages par défaut (ceux du jeu au 2026-12-21) : le HUD reste utilisable, l'erreur est dans le journal
		for (const FString& E : Errors)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("HUD : %s"), *E);
		}
	}
	APlayerController* PC = GetOwningPlayerController();
	if (PC == nullptr)
	{
		return;
	}
	CombatHud = CreateWidget<UBSCombatHudWidget>(PC, CombatHudClass ? *CombatHudClass : UBSCombatHudWidget::StaticClass());
	OfferScreen = CreateWidget<UBSOfferScreenWidget>(PC, OfferScreenClass ? *OfferScreenClass : UBSOfferScreenWidget::StaticClass());
	if (CombatHud == nullptr || OfferScreen == nullptr)
	{
		return;
	}
	CombatHud->SetTuning(Tuning);
	OfferScreen->SetTuning(Tuning);
	CombatHud->SetOfferScreen(OfferScreen);
	CombatHud->AddToViewport(10);
	OfferScreen->AddToViewport(20);
	OfferScreen->OnOpenChanged.AddDynamic(this, &ABSCombatHud::HandleOfferOpenChanged);
	OfferScreen->OnCardsNeeded.AddUObject(this, &ABSCombatHud::HandleCardsNeeded);
}

void ABSCombatHud::EndPlay(const EEndPlayReason::Type Reason)
{
	if (OfferScreen != nullptr && OfferScreen->IsOfferOpen())
	{
		OfferScreen->ClearOffers();
	}
	Super::EndPlay(Reason);
}

void ABSCombatHud::HandleOfferOpenChanged(bool bOpen)
{
	APlayerController* PC = GetOwningPlayerController();
	if (PC == nullptr)
	{
		return;
	}
	if (bOpen)
	{
		bCursorBefore = PC->bShowMouseCursor;
		PC->bShowMouseCursor = true;
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(OfferScreen->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		PC->SetInputMode(Mode);
		if (bPauseDuringOffer)
		{
			UGameplayStatics::SetGamePaused(this, true);
		}
	}
	else
	{
		PC->bShowMouseCursor = bCursorBefore;
		PC->SetInputMode(FInputModeGameOnly());
		if (bPauseDuringOffer)
		{
			UGameplayStatics::SetGamePaused(this, false);
		}
	}
}

void ABSCombatHud::HandleCardsNeeded(EBSOfferKind Kind, int32 Level)
{
	if (PreviewPending <= 0 || OfferScreen == nullptr)
	{
		return;
	}
	--PreviewPending;
	if (AllCards.Num() == 0)
	{
		TArray<FString> Errors;
		FBSHudDataLoader::LoadCards(UBSGameDataSubsystem::ResolveDataDirectory(), AllCards, Errors);
		for (const FString& E : Errors)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("HUD : %s"), *E);
		}
	}
	// Graine fixe par niveau et par aperçu : la même commande montre les mêmes cartes (déterminisme)
	FRandomStream Rng(Level * 7919 + PreviewDraws++ * 104729);
	TArray<FBSOfferCard> Picked;
	TArray<int32> Used;
	for (int32 Tries = 0; Picked.Num() < 3 && Tries < 64 && AllCards.Num() > 0; ++Tries)
	{
		const int32 I = Rng.RandRange(0, AllCards.Num() - 1);
		if (!Used.Contains(I))
		{
			Used.Add(I);
			Picked.Add(AllCards[I]);
		}
	}
	OfferScreen->SetCards(Picked);
}

void ABSCombatHud::BSHudPreviewOffer(int32 Level)
{
	if (OfferScreen == nullptr)
	{
		return;
	}
	++PreviewPending;
	OfferScreen->EnqueueLevelOffer(FMath::Max(Level, 1));
}
