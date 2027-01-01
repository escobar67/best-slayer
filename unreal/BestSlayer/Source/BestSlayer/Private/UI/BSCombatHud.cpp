#include "UI/BSCombatHud.h"
#include "Core/BSLangue.h"

#include "BestSlayer.h"
#include "Data/BSGameDataSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Math/RandomStream.h"
#include "Misc/Paths.h"
#include "UI/BSCombatHudWidget.h"
#include "UI/BSHudDataLoader.h"
#include "UI/BSOfferScreenWidget.h"
#include "UI/Menus/BSMenuSubsystem.h"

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
	FBSDangerPalette Palette;
	TArray<FString> PaletteErrors;
	if (!FBSHudDataLoader::LoadPalette(DataDir, Palette, PaletteErrors))
	{
		for (const FString& E : PaletteErrors)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("HUD : %s"), *E);
		}
	}
	CombatHud->SetDangerPalette(Palette);
	// Images du HUD du jeu (assets/ui/v3) à côté du dossier de données (assets/data) : une seule source
	CombatHud->SetIconDirectory(BSGamePaths::Asset(TEXT("ui/v3")));
	OfferScreen->SetTuning(Tuning);
	CombatHud->SetOfferScreen(OfferScreen);
	CombatHud->AddToViewport(10);
	OfferScreen->AddToViewport(20);
	OfferScreen->OnOpenChanged.AddDynamic(this, &ABSCombatHud::HandleOfferOpenChanged);
	OfferScreen->OnCardsNeeded.AddUObject(this, &ABSCombatHud::HandleCardsNeeded);
}

void ABSCombatHud::SetCombatHudVisible(bool bShow)
{
	if (CombatHud) { CombatHud->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed); }
}

void ABSCombatHud::EndPlay(const EEndPlayReason::Type Reason)
{
	if (OfferScreen != nullptr && OfferScreen->IsOfferOpen())
	{
		OfferScreen->ClearOffers();
	}
	Super::EndPlay(Reason);
}

void ABSCombatHud::HoldOfferInput()
{
	APlayerController* PC = GetOwningPlayerController();
	if (PC == nullptr || OfferScreen == nullptr || !OfferScreen->IsOfferOpen())
	{
		return;
	}
	PC->bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(OfferScreen->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	PC->SetInputMode(Mode);
}

void ABSCombatHud::HandleOfferOpenChanged(bool bOpen)
{
	APlayerController* PC = GetOwningPlayerController();
	if (PC == nullptr)
	{
		return;
	}
	UBSMenuSubsystem* Menus = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	const bool bUnderMenu = Menus != nullptr && Menus->IsMenuOpen();
	if (bOpen)
	{
		// Sous un menu, les cartes attendent leur tour : il leur rendra la main en se fermant (HoldOfferInput)
		bCursorBefore = bUnderMenu ? Menus->GetCursorBefore() : PC->bShowMouseCursor;
		bPausedBefore = UGameplayStatics::IsGamePaused(this);
		if (!bUnderMenu) { HoldOfferInput(); }
		if (bPauseDuringOffer && !bPausedBefore)
		{
			UGameplayStatics::SetGamePaused(this, true);
		}
	}
	else
	{
		// On rend exactement ce qu'on a pris : curseur, mode d'entrée du jeu, pause seulement si c'est nous qui l'avions mise
		if (bUnderMenu)
		{
			// Un menu est passé par-dessus : il garde la main, et rendra l'état d'avant les cartes
			Menus->SetCursorBefore(bCursorBefore);
		}
		else
		{
			PC->bShowMouseCursor = bCursorBefore;
			if (bCursorBefore)
			{
				PC->SetInputMode(FInputModeGameAndUI());
			}
			else
			{
				PC->SetInputMode(FInputModeGameOnly());
			}
		}
		if (bPauseDuringOffer && !bPausedBefore)
		{
			UGameplayStatics::SetGamePaused(this, false);
		}
	}
}

void ABSCombatHud::HandleCardsNeeded(EBSOfferKind Kind, int32 Level)
{
	// Seuls les aperçus sont servis ici : le tirage du jeu (rareté, chance, kit) n'est pas porté. Une offre que personne
	// ne sert est abandonnée par l'écran après son délai de secours (journal), la partie n'est jamais figée.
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
	if (PreviewUniquePending > 0 && Picked.Num() > 0)
	{
		--PreviewUniquePending;
		FBSOfferCard Unique;
		Unique.Id = TEXT("apercu_unique");
		Unique.Name = BS_TR("Cœur de la Faille (aperçu)");
		Unique.Rarity = EBSRarity::Unique;
		Unique.EffectLines = {BS_TR("+18 % de dégâts"), BS_TR("+12 % de vitesse d'attaque"), BS_TR("+8 % de chances de coup critique"),
			BS_TR("Les coups critiques ouvrent une petite faille qui frappe les ennemis proches"), BS_TR("+40 PV max")};
		Unique.Tokens = {TEXT("damage"), TEXT("attack"), TEXT("speed"), TEXT("crit"), TEXT("chance"), TEXT("rift")};
		Picked[Picked.Num() - 1] = Unique;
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

void ABSCombatHud::BSHudPreviewUnique()
{
	++PreviewUniquePending;
	BSHudPreviewOffer(5);
}

