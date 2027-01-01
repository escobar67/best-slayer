#include "UI/BSOfferScreenWidget.h"
#include "Audio/BSAudioSubsystem.h"

#include "BestSlayer.h"
#include "InputCoreTypes.h"
#include "Match/BSMatchPlayerController.h"
#include "Engine/World.h"
#include "Menus/BSMenuSlateCanvas.h"
#include "UI/Menus/BSMenuSubsystem.h"

void UBSOfferScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Textures = NewObject<UBSMenuTextures>(this);
	SetIsFocusable(true);
	SetVisibility(ESlateVisibility::Collapsed);
}

void UBSOfferScreenWidget::SetTuning(const FBSHudTuning& InTuning)
{
	Tuning = InTuning;
	Queue.Configure(Tuning);
}

void UBSOfferScreenWidget::EnqueueLevelOffer(int32 Level)
{
	Queue.Enqueue(EBSOfferKind::Level, Level);
	OpenIfIdle();
}

void UBSOfferScreenWidget::EnqueueBossOffer()
{
	Queue.Enqueue(EBSOfferKind::Boss);
	OpenIfIdle();
}

void UBSOfferScreenWidget::OpenIfIdle()
{
	if (Queue.IsOpen() || ExitAge >= 0.f || !Queue.OpenNext())
	{
		return;
	}
	bShownEventSent = false;
	bUnlockSent = false;
	RefusedAge = 1.0e9f;
	bRerollHover = false;
	// Première image : l'aide parle déjà du périphérique que le joueur tient
	if (const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer())) { bGamepadLast = PC->IsOnGamepad(); }
	// Un stick tenu au moment de l'ouverture ne fait pas défiler les cartes tout seul
	StickLeftX = 0.f;
	StickRightX = 0.f;
	Stick = FBSStickStepper();
	for (float& L : Lift)
	{
		L = 0.f;
	}
	SetOpenState(true);
	OnCardsNeeded.Broadcast(Queue.CurrentKind(), Queue.CurrentLevel());
}

void UBSOfferScreenWidget::SetCards(const TArray<FBSOfferCard>& Cards)
{
	if (Queue.HasCards())
	{
		// Relance : les nouvelles cartes entrent comme une offre neuve, verrou compris
		Queue.SetCards(TArray<FBSOfferCard>());
		bShownEventSent = false;
		bUnlockSent = false;
	}
	Extras.Reset();
	Rerolls = -1;
	if (DescribeCards) { DescribeCards(Extras, Rerolls); }
	RerollDeniedAge = 1.0e9f;
	Queue.SetCards(Cards);
}

void UBSOfferScreenWidget::SkipOffer()
{
	if (!Queue.IsOpen() || Queue.HasCards())
	{
		return;
	}
	Queue.Skip();
	if (Queue.PendingCount() > 0) { OpenIfIdle(); }
	else { ClearOffers(); }
}

void UBSOfferScreenWidget::ClearOffers()
{
	Queue.Clear();
	ExitAge = -1.f;
	ExitCards.Reset();
	Scrim = 0.f;
	SetOpenState(false);
}

void UBSOfferScreenWidget::SetOpenState(bool bOpen)
{
	if (bOpen == bWasOpen)
	{
		return;
	}
	bWasOpen = bOpen;
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bOpen)
	{
		SetKeyboardFocus();
	}
	OnOpenChanged.Broadcast(bOpen);
}

void UBSOfferScreenWidget::Move(int32 Step)
{
	if (!Queue.IsUnlocked())
	{
		// Verrou : la navigation est absorbée comme tout appui (levelup_ui.gd) et prolonge le calme demandé
		Queue.NotePress();
		return;
	}
	const int32 Before = Queue.Selected();
	if (Queue.MoveSelection(Step) != Before)
	{
		BP_OnSelectionMoved(Queue.Selected());
		UBSAudioSubsystem::Cue(this, TEXT("ui.card_hover"), FVector::ZeroVector, FString(), false, false);
	}
}

void UBSOfferScreenWidget::TryChoose(int32 Index)
{
	if (!Queue.HasCards() || ExitAge >= 0.f || !Queue.GetCards().IsValidIndex(Index))
	{
		return;
	}
	if (!Queue.IsUnlocked())
	{
		// Un joueur qui mitraille l'attaque ne prend pas une carte par accident : l'appui relance le délai de calme
		Queue.NotePress();
		RefusedAge = 0.f;
		RefusedIndex = Index;
		BP_OnChoiceRefused();
		UBSAudioSubsystem::Cue(this, TEXT("ui.refuse"), FVector::ZeroVector, FString(), false, false);   // délai minimal dans les données
		return;
	}
	ExitCards = Queue.GetCards();
	ExitExtras = Extras;
	ExitKind = Queue.CurrentKind();
	ExitLevel = Queue.CurrentLevel();
	ExitBatchIndex = Queue.BatchIndex();
	ExitBatchTotal = Queue.BatchTotal();
	const int32 Chosen = Queue.Choose(Index);
	if (Chosen < 0)
	{
		return;
	}
	ExitChosen = Chosen;
	ExitAge = 0.f;
	BP_OnCardChosen(Chosen, BSOfferMath::RarityRank(ExitCards[Chosen].Rarity));
	UBSAudioSubsystem::Cue(this, TEXT("ui.card_pick"), FVector::ZeroVector, FString(), false, false);
	OnCardChosen.Broadcast(ExitCards[Chosen].Id, Chosen);
}

void UBSOfferScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const float Dt = FMath::Min(InDeltaTime, 0.1f);
	Clock += Dt;
	RefusedAge += Dt;
	RerollDeniedAge += Dt;
	Queue.Tick(Dt);

	if (Queue.IsOpen() && !Queue.HasCards() && Queue.SinceOpened() >= NoCardsTimeoutS)
	{
		// Personne n'a fourni les cartes : on rend la main au jeu plutôt que de le laisser figé en pause
		UE_LOG(LogBestSlayer, Error, TEXT("Écran des cartes : aucune carte reçue en %.1f s (OnCardsNeeded sans réponse) ; offres abandonnées."), NoCardsTimeoutS);
		ClearOffers();
		return;
	}
	if (Queue.HasCards() && !bShownEventSent)
	{
		bShownEventSent = true;
		BP_OnOfferShown(BSOfferMath::RarityRank(BSOfferMath::BestRarity(Queue.GetCards())));
		UBSAudioSubsystem::Cue(this, TEXT("ui.offer_open"), FVector::ZeroVector, FString(), false, false);
		// Quatre rangs qui montent : on sait ce qui vient de tomber sans regarder les couleurs (S12)
		UBSAudioSubsystem::Cue(this, FBSAudioRules::RarityCue(BSOfferMath::RarityRank(BSOfferMath::BestRarity(Queue.GetCards()))), FVector::ZeroVector, FString(), false, false);
	}
	if (Queue.IsUnlocked() && !bUnlockSent)
	{
		bUnlockSent = true;
		BP_OnUnlocked();
	}
	if (Queue.HasCards())
	{
		// Le stick le plus poussé décide (gauche ou droit)
		const float StickX = FMath::Abs(StickLeftX) >= FMath::Abs(StickRightX) ? StickLeftX : StickRightX;
		const int32 Step = Stick.Step(StickX, Dt, Tuning);
		if (Step != 0)
		{
			Move(Step);
		}
	}
	// Lévitation lissée : la carte visée monte, les autres se posent (aucune en « réduire les mouvements »)
	for (int32 I = 0; I < 8; ++I)
	{
		const float Target = (!bReduceMotion && Queue.HasCards() && I == Queue.Selected()) ? 1.f : 0.f;
		Lift[I] += (Target - Lift[I]) * FMath::Min(Dt * 16.f, 1.f);
	}

	const bool bVisible = Queue.IsOpen() || ExitAge >= 0.f;
	Scrim = bVisible ? FMath::Min(Scrim + Dt / 0.18f, 1.f) : 0.f;
	if (ExitAge >= 0.f)
	{
		ExitAge += Dt;
		if (ExitAge >= BSRunOfferBoard::ExitLength(IsRevealing()))
		{
			ExitAge = -1.f;
			ExitCards.Reset();
			if (Queue.PendingCount() > 0)
			{
				OpenIfIdle();
			}
			else
			{
				Scrim = 0.f;
				SetOpenState(false);
			}
		}
	}
}

FBSMenuPoint UBSOfferScreenWidget::ToBase(const FGeometry& Geo, const FPointerEvent& Event) const
{
	const FVector2f Local = Geo.AbsoluteToLocal(Event.GetScreenSpacePosition());
	const float K = IBSMenuCanvas::Height / FMath::Max(static_cast<float>(Geo.GetLocalSize().Y), 1.f);
	return FBSMenuPoint{Local.X * K, Local.Y * K};
}

float UBSOfferScreenWidget::BaseWidth(const FGeometry& Geo)
{
	const FVector2f Size(Geo.GetLocalSize());
	return Size.Y > 1.f ? Size.X / Size.Y * IBSMenuCanvas::Height : 1920.f;
}

int32 UBSOfferScreenWidget::CardAt(const FGeometry& Geo, const FBSMenuPoint& At) const
{
	const int32 Count = Queue.GetCards().Num();
	for (int32 I = 0; I < Count; ++I)
	{
		if (BSRunOfferBoard::CardRect(BaseWidth(Geo), I, Count, I < 8 ? Lift[I] : 0.f).Contains(At))
		{
			return I;
		}
	}
	return -1;
}

bool UBSOfferScreenWidget::IsRevealing() const
{
	return ExitAge >= 0.f && BSRunOfferBoard::IsReveal(ExitExtras, ExitChosen, ExitKind == EBSOfferKind::Boss);
}

void UBSOfferScreenWidget::TryReroll()
{
	if (!Queue.HasCards() || ExitAge >= 0.f || Rerolls < 0)
	{
		return;
	}
	if (!Queue.IsUnlocked())
	{
		// Relance demandée pendant le verrou : même « non » que pour une carte (S35)
		Queue.NotePress();
		RerollDeniedAge = 0.f;
		BP_OnChoiceRefused();
		UBSAudioSubsystem::Cue(this, TEXT("ui.refuse"), FVector::ZeroVector, FString(), false, false);
		return;
	}
	// La partie répond par SetCards (nouvelles cartes) avant de rendre la main
	if (Rerolls <= 0 || !AskReroll || !AskReroll())
	{
		RerollDeniedAge = 0.f;
		BP_OnChoiceRefused();
		UBSAudioSubsystem::Cue(this, TEXT("ui.refuse"), FVector::ZeroVector, FString(), false, false);
	}
}

FReply UBSOfferScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (IsRevealing())
	{
		// La touche qui a pris la carte, tenue, ne passe pas la lecture
		if (!InKeyEvent.IsRepeat()) { ExitAge = BSRunOfferBoard::SkipReveal(ExitAge, true); }
		return FReply::Handled();
	}
	if (!Queue.IsOpen())
	{
		return FReply::Unhandled();
	}
	const FKey K = InKeyEvent.GetKey();
	bGamepadLast = K.IsGamepadKey();
	if (K == EKeys::Escape || K == EKeys::Gamepad_Special_Right)
	{
		// Menu pause par-dessus ; à sa fermeture, les mêmes cartes reprennent la main (ABSCombatHud::HoldOfferInput)
		UBSMenuSubsystem* Menus = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSMenuSubsystem>() : nullptr;
		StickLeftX = 0.f; // stick tenu au moment de la pause : le choix ne défile pas dessous
		StickRightX = 0.f;
		if (Menus != nullptr && !InKeyEvent.IsRepeat()) { Menus->OpenPauseOverCards(); }
		return FReply::Handled();
	}
	// Une touche tenue (saut, attaque) ne choisit jamais : elle prolonge le verrou, comme dans levelup_ui.gd
	// Clavier AZERTY : sans Maj, la rangée des chiffres donne « & », « é » et « " »
	const bool bFirst = K == EKeys::One || K == EKeys::NumPadOne || K == EKeys::Ampersand;
	const bool bSecond = K == EKeys::Two || K == EKeys::NumPadTwo || K == EKeys::E_AccentAigu;
	const bool bThird = K == EKeys::Three || K == EKeys::NumPadThree || K == EKeys::Quote;
	const bool bPicks = bFirst || bSecond || bThird
		|| K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom;
	if (bPicks && InKeyEvent.IsRepeat())
	{
		Queue.NotePress();
		return FReply::Handled();
	}
	if (bFirst) { TryChoose(0); return FReply::Handled(); }
	if (bSecond) { TryChoose(1); return FReply::Handled(); }
	if (bThird) { TryChoose(2); return FReply::Handled(); }
	if (K == EKeys::R || K == EKeys::Gamepad_FaceButton_Top)
	{
		if (!InKeyEvent.IsRepeat()) { TryReroll(); }
		return FReply::Handled();
	}
	if (K == EKeys::Left || K == EKeys::A || K == EKeys::Q || K == EKeys::Gamepad_DPad_Left) { Move(-1); return FReply::Handled(); }
	if (K == EKeys::Right || K == EKeys::D || K == EKeys::Gamepad_DPad_Right) { Move(+1); return FReply::Handled(); }
	if (K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom)
	{
		TryChoose(Queue.Selected());
		return FReply::Handled();
	}
	// Toute autre touche (attaque au clavier, dash…) compte comme un appui pour le verrou, sans rien faire d'autre
	Queue.NotePress();
	return FReply::Handled();
}

FReply UBSOfferScreenWidget::NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent)
{
	const FKey K = InAnalogEvent.GetKey();
	if (K == EKeys::Gamepad_LeftX || K == EKeys::Gamepad_RightX)
	{
		(K == EKeys::Gamepad_LeftX ? StickLeftX : StickRightX) = InAnalogEvent.GetAnalogValue();
		if (FMath::Abs(InAnalogEvent.GetAnalogValue()) > 0.5f)
		{
			bGamepadLast = true;
		}
		return FReply::Handled();
	}
	return Super::NativeOnAnalogValueChanged(InGeometry, InAnalogEvent);
}

FReply UBSOfferScreenWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!InMouseEvent.GetCursorDelta().IsNearlyZero())
	{
		bGamepadLast = false;
	}
	if (Queue.HasCards() && ExitAge < 0.f)
	{
		const FBSMenuPoint Point = ToBase(InGeometry, InMouseEvent);
		const int32 At = CardAt(InGeometry, Point);
		bRerollHover = Rerolls >= 0 && BSRunOfferBoard::RerollRect(BaseWidth(InGeometry)).Contains(Point);
		if (At >= 0 && At != Queue.Selected())
		{
			Queue.SetSelected(At);
			BP_OnSelectionMoved(At);
			UBSAudioSubsystem::Cue(this, TEXT("ui.card_hover"), FVector::ZeroVector, FString(), false, false);
		}
	}
	return FReply::Handled();
}

FReply UBSOfferScreenWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (IsRevealing())
	{
		ExitAge = BSRunOfferBoard::SkipReveal(ExitAge, true);
		return FReply::Handled();
	}
	if (!Queue.IsOpen())
	{
		return FReply::Unhandled();
	}
	bGamepadLast = false;
	const FBSMenuPoint Point = ToBase(InGeometry, InMouseEvent);
	const int32 At = CardAt(InGeometry, Point);
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && At >= 0)
	{
		TryChoose(At);
	}
	else if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && Rerolls >= 0 && BSRunOfferBoard::RerollRect(BaseWidth(InGeometry)).Contains(Point))
	{
		TryReroll();
	}
	else
	{
		Queue.NotePress();
	}
	return FReply::Handled();
}

int32 UBSOfferScreenWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const bool bExit = ExitAge >= 0.f;
	if (!Queue.IsOpen() && !bExit)
	{
		return Base;
	}
	FBSRunOfferView V;
	V.Cards = bExit ? ExitCards : Queue.GetCards();
	V.Extras = bExit ? ExitExtras : Extras;
	V.bBoss = (bExit ? ExitKind : Queue.CurrentKind()) == EBSOfferKind::Boss;
	V.Level = bExit ? ExitLevel : Queue.CurrentLevel();
	V.BatchIndex = bExit ? ExitBatchIndex : Queue.BatchIndex();
	V.BatchTotal = bExit ? ExitBatchTotal : Queue.BatchTotal();
	V.Selected = bExit ? ExitChosen : Queue.Selected();
	for (int32 I = 0; I < V.Cards.Num() && I < 8; ++I) { V.Lift.Add(Lift[I]); }
	V.Clock = Clock;
	V.Scrim = Scrim;
	V.SinceCards = Queue.SinceOpen();
	V.SinceOpen = Queue.SinceOpened();
	V.bUnlocked = Queue.IsUnlocked();
	V.LockShare = Queue.LockProgress();
	V.bPressedLocked = Queue.PressedWhileLocked();
	V.bPad = bGamepadLast;
	V.Exit = bExit ? BSRunOfferBoard::ExitShare(ExitAge, IsRevealing()) : -1.f;
	V.bReveal = bExit && IsRevealing();
	V.Chosen = ExitChosen;
	V.Waiting = Queue.PendingCount();
	V.RefusedIndex = RefusedIndex;
	V.RefusedAge = RefusedAge;
	V.Rerolls = Rerolls;
	V.bRerollHover = bRerollHover;
	V.RerollDeniedAge = RerollDeniedAge;
	V.bReduceMotion = bReduceMotion;
	V.bPhotosensitive = bPhotosensitive;
	FBSMenuSlateCanvas Canvas(OutDrawElements, Base, AllottedGeometry, Textures);
	BSRunOfferBoard::Paint(Canvas, V);
	return Canvas.LastLayer();
}
