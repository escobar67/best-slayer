#include "UI/BSOfferScreenWidget.h"
#include "Audio/BSAudioSubsystem.h"

#include "BSHudPaint.h"
#include "BestSlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"

#define LOCTEXT_NAMESPACE "BestSlayerOffer"

using namespace BSHudPaint;

namespace
{
	// Mise en page sur la base 1920×1080 (levelup_card.gd : CARD_SIZE 330×450 ; maquette levelup v3)
	constexpr float CardW = 330.f;
	constexpr float CardH = 450.f;
	constexpr float CardGap = 40.f;
	constexpr float CardTop = 190.f;
	constexpr float TitleTop = 64.f;
	/** Entrée des cartes : chacune 0,07 s après la précédente, en 0,28 s. */
	constexpr float AppearStagger = 0.07f;
	constexpr float AppearS = 0.28f;
	/** Sortie après un choix (s). */
	constexpr float ExitS = 0.32f;
	constexpr float ScrimInS = 0.18f;

	/** Couleur de la rareté (`loot_items.json > rarities > color`). */
	FLinearColor RarityColor(EBSRarity R)
	{
		switch (R)
		{
		case EBSRarity::Rare: return FLinearColor(FColor::FromHex(TEXT("3d7bff")));
		case EBSRarity::SuperRare: return FLinearColor(FColor::FromHex(TEXT("a35bff")));
		case EBSRarity::Epique: return FLinearColor(FColor::FromHex(TEXT("ff3fa4")));
		case EBSRarity::Legendaire: return FLinearColor(FColor::FromHex(TEXT("ffc93c")));
		case EBSRarity::Unique: return FLinearColor(FColor::FromHex(TEXT("f4eeff")));
		default: return FLinearColor(FColor::FromHex(TEXT("9aa0a6")));
		}
	}

	/** Cadre par famille (levelup_card.gd > FORGED_FRAMES) : fer, argent violet, or désaturé. */
	FLinearColor FrameColor(EBSRarity R)
	{
		switch (R)
		{
		case EBSRarity::SuperRare:
		case EBSRarity::Epique: return FLinearColor(FColor(169, 155, 196));
		case EBSRarity::Legendaire:
		case EBSRarity::Unique: return FLinearColor(FColor(184, 151, 90));
		default: return FLinearColor(FColor(110, 116, 123));
		}
	}

	FText RarityLabel(EBSRarity R)
	{
		switch (R)
		{
		case EBSRarity::Rare: return LOCTEXT("Rare", "RARE");
		case EBSRarity::SuperRare: return LOCTEXT("SuperRare", "SUPER RARE");
		case EBSRarity::Epique: return LOCTEXT("Epique", "ÉPIQUE");
		case EBSRarity::Legendaire: return LOCTEXT("Legendaire", "LÉGENDAIRE");
		case EBSRarity::Unique: return LOCTEXT("Unique", "UNIQUE");
		default: return LOCTEXT("Commun", "COMMUN");
		}
	}

	FText TagLabel(EBSCardTag T)
	{
		switch (T)
		{
		case EBSCardTag::Fire: return LOCTEXT("TagFire", "FEU");
		case EBSCardTag::Lightning: return LOCTEXT("TagLightning", "FOUDRE");
		case EBSCardTag::Rift: return LOCTEXT("TagRift", "FAILLE");
		case EBSCardTag::Skill: return LOCTEXT("TagSkill", "COMPÉTENCE");
		case EBSCardTag::Defense: return LOCTEXT("TagDefense", "DÉFENSE");
		case EBSCardTag::Crit: return LOCTEXT("TagCrit", "CRITIQUE");
		case EBSCardTag::Mobility: return LOCTEXT("TagMobility", "MOBILITÉ");
		case EBSCardTag::Attack: return LOCTEXT("TagAttack", "ATTAQUE");
		case EBSCardTag::Loot: return LOCTEXT("TagLoot", "BUTIN");
		case EBSCardTag::KitAttack: return LOCTEXT("TagKitAttack", "ATTAQUE");
		case EBSCardTag::KitSkill: return LOCTEXT("TagKitSkill", "COMPÉTENCE");
		case EBSCardTag::KitUltimate: return LOCTEXT("TagKitUltimate", "ULTIME");
		default: return LOCTEXT("TagKitPassive", "PASSIF");
		}
	}

	/** Point du périmètre d'un rectangle, T dans [0, 1) dans le sens horaire depuis le coin haut gauche. */
	FVector2f Perimeter(const FBox2f& R, float T)
	{
		const FVector2f Sz = R.GetSize();
		const float P = 2.f * (Sz.X + Sz.Y);
		float D = FMath::Fmod(FMath::Fmod(T, 1.f) + 1.f, 1.f) * P;
		if (D < Sz.X) return FVector2f(R.Min.X + D, R.Min.Y);
		D -= Sz.X;
		if (D < Sz.Y) return FVector2f(R.Max.X, R.Min.Y + D);
		D -= Sz.Y;
		if (D < Sz.X) return FVector2f(R.Max.X - D, R.Max.Y);
		D -= Sz.X;
		return FVector2f(R.Min.X, R.Max.Y - D);
	}
}

void UBSOfferScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (TitleFont.Size <= 0.f || !TitleFont.HasValidFont())
	{
		TitleFont = GameFont(TEXT("Cormorant-SemiBold.ttf"), 64.f, TEXT("Bold"));
	}
	if (BodyFont.Size <= 0.f || !BodyFont.HasValidFont())
	{
		BodyFont = GameFont(TEXT("SourceSans3-Body.ttf"), 20.f);
	}
	if (LabelFont.Size <= 0.f || !LabelFont.HasValidFont())
	{
		LabelFont = GameFont(TEXT("SourceSans3-SemiBold.ttf"), 18.f, TEXT("Bold"));
	}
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
	Queue.SetCards(Cards);
	++CardsSerial;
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
		return;
	}
	ExitCards = Queue.GetCards();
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
		if (const int32 Best = BSOfferMath::RarityRank(BSOfferMath::BestRarity(Queue.GetCards())); Best >= 3) { UBSAudioSubsystem::Cue(this, Best >= 4 ? TEXT("ui.rarity_flash_high") : TEXT("ui.rarity_flash"), FVector::ZeroVector, FString(), false, false); }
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
	Scrim = bVisible ? FMath::Min(Scrim + Dt / ScrimInS, 1.f) : 0.f;
	if (ExitAge >= 0.f)
	{
		ExitAge += Dt;
		if (ExitAge >= ExitS)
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

void UBSOfferScreenWidget::EnsureLayouts(const TArray<FBSOfferCard>& Cards, float S) const
{
	if (LayoutSerial == CardsSerial && FMath::IsNearlyEqual(LayoutScale, S) && Layouts.Num() == Cards.Num())
	{
		return;
	}
	LayoutSerial = CardsSerial;
	LayoutScale = S;
	Layouts.Reset();
	const float NameW = (CardW - 48.f) * S;
	const float TextW = (CardW - 52.f) * S;
	// Place des effets : du filet (≈ 296 px avec un nom d'une ligne) au bas réservé (−54 px)
	for (const FBSOfferCard& Card : Cards)
	{
		FBSOfferCardLayout L;
		L.NameLines = WrapLines(Card.Name, Sized(TitleFont, 32.f * S), NameW);
		if (L.NameLines.Num() > 2)
		{
			L.NameLines.SetNum(2);
			L.NameLines[1] += TEXT("…");
		}
		const float NameH = L.NameLines.Num() * LineHeight(Sized(TitleFont, 32.f * S), 1.05f);
		const float Room = (CardH - 54.f) * S - (124.f + 26.f + 16.f) * S - NameH - (6.f + 26.f + 24.f) * S;
		for (const float Px : {20.f, 18.f})
		{
			const FSlateFontInfo F = Sized(BodyFont, Px * S);
			const float LineH = LineHeight(F, 1.3f);
			L.EffectPx = Px;
			L.EffectLines.Reset();
			L.HiddenEffects = 0;
			float Used = 0.f;
			for (int32 E = 0; E < Card.EffectLines.Num(); ++E)
			{
				const TArray<FString> Wrapped = WrapLines(Card.EffectLines[E], F, TextW);
				// Il faut garder une ligne pour « … +N » s'il reste des effets après celui-ci
				const float Need = Wrapped.Num() * LineH + 4.f * S;
				const float Reserve = E + 1 < Card.EffectLines.Num() ? LineH : 0.f;
				if (Used + Need + Reserve > Room)
				{
					L.HiddenEffects = Card.EffectLines.Num() - E;
					break;
				}
				L.EffectLines.Append(Wrapped);
				L.EffectLines.Add(FString());  // séparateur d'effets
				Used += Need;
			}
			if (L.HiddenEffects == 0)
			{
				break;
			}
		}
		Layouts.Add(MoveTemp(L));
	}
}

FBox2f UBSOfferScreenWidget::CardRect(const FGeometry& Geo, int32 Index, int32 Count) const
{
	const float S = Scale1080(Geo);
	const float W = CardW * S;
	const float H = CardH * S;
	const float Row = Count * W + FMath::Max(Count - 1, 0) * CardGap * S;
	const float X = Geo.GetLocalSize().X * 0.5f - Row * 0.5f + Index * (W + CardGap * S);
	const float Y = CardTop * S - 14.f * S * (Index < 8 ? Lift[Index] : 0.f);
	return FBox2f(FVector2f(X, Y), FVector2f(X + W, Y + H));
}

int32 UBSOfferScreenWidget::CardAt(const FGeometry& Geo, const FVector2f& Local) const
{
	const int32 Count = Queue.GetCards().Num();
	for (int32 I = 0; I < Count; ++I)
	{
		if (CardRect(Geo, I, Count).IsInsideOrOn(Local))
		{
			return I;
		}
	}
	return -1;
}

FReply UBSOfferScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (!Queue.IsOpen())
	{
		return FReply::Unhandled();
	}
	const FKey K = InKeyEvent.GetKey();
	bGamepadLast = K.IsGamepadKey();
	if (K == EKeys::One || K == EKeys::NumPadOne) { TryChoose(0); return FReply::Handled(); }
	if (K == EKeys::Two || K == EKeys::NumPadTwo) { TryChoose(1); return FReply::Handled(); }
	if (K == EKeys::Three || K == EKeys::NumPadThree) { TryChoose(2); return FReply::Handled(); }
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
		const FVector2f Local = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
		const int32 At = CardAt(InGeometry, Local);
		Hovered = At;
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
	if (!Queue.IsOpen())
	{
		return FReply::Unhandled();
	}
	bGamepadLast = false;
	const FVector2f Local = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
	const int32 At = CardAt(InGeometry, Local);
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && At >= 0)
	{
		TryChoose(At);
	}
	else
	{
		Queue.NotePress();
	}
	return FReply::Handled();
}

int32 UBSOfferScreenWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, Geo, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled);
	const bool bExit = ExitAge >= 0.f;
	if (!Queue.IsOpen() && !bExit)
	{
		return Layer;
	}
	const float S = Scale1080(Geo);
	const FVector2f Screen = Geo.GetLocalSize();
	const float ExitT = bExit ? FMath::Clamp(ExitAge / ExitS, 0.f, 1.f) : 0.f;
	// Le jeu reste visible derrière (choix de Juan David) : voile sombre et bords plus denses, pas d'image plein écran
	const float ScrimA = Scrim * (bExit && Queue.PendingCount() == 0 ? 1.f - ExitT : 1.f);
	Box(Out, Layer, Geo, FVector2f(0.f, 0.f), Screen, WithAlpha(Palette::Ink, 0.58f * ScrimA));
	Gradient(Out, Layer + 1, Geo, FVector2f(0.f, 0.f), Screen, false,
		{{0.f, WithAlpha(Palette::Ink, 0.55f * ScrimA)}, {0.35f, WithAlpha(Palette::Ink, 0.f)}, {0.7f, WithAlpha(Palette::Ink, 0.f)},
		 {1.f, WithAlpha(Palette::Ink, 0.6f * ScrimA)}});
	Layer += 2;

	const TArray<FBSOfferCard>& Cards = bExit ? ExitCards : Queue.GetCards();
	const EBSOfferKind Kind = bExit ? ExitKind : Queue.CurrentKind();
	const int32 Level = bExit ? ExitLevel : Queue.CurrentLevel();
	const int32 BatchIdx = bExit ? ExitBatchIndex : Queue.BatchIndex();
	const int32 BatchTot = bExit ? ExitBatchTotal : Queue.BatchTotal();

	// Titre : « NIVEAU 7 ! », « RÉCOMPENSE DU BOSS ! », « (1/2) » quand plusieurs offres se suivent
	FText Title = Kind == EBSOfferKind::Boss ? LOCTEXT("BossReward", "RÉCOMPENSE DU BOSS !")
		: FText::Format(LOCTEXT("LevelUp", "NIVEAU {0} !"), FText::AsNumber(Level));
	if (BatchTot > 1)
	{
		Title = FText::Format(LOCTEXT("Batch", "{0}  ({1}/{2})"), Title, FText::AsNumber(BatchIdx), FText::AsNumber(BatchTot));
	}
	const float TitleIn = BSHudMath::EaseOut(Queue.SinceOpened() / 0.3f);
	const float TitleA = (bExit ? 1.f - ExitT : TitleIn) * Scrim;
	const FLinearColor TitleColor = Kind == EBSOfferKind::Boss ? Palette::Gold : Palette::Ivory;
	const FVector2f TitleSize = TextCentered(Out, Layer, Geo, Screen.X * 0.5f, TitleTop * S + (1.f - TitleIn) * 10.f * S, Title,
		Sized(TitleFont, 64.f * S), WithAlpha(TitleColor, TitleA), 3.f * S);
	FadedRule(Out, Layer + 2, Geo, FVector2f(Screen.X * 0.5f, TitleTop * S + TitleSize.Y + 10.f * S), TitleSize.X + 240.f * S,
		FMath::Max(1.f, S), WithAlpha(Kind == EBSOfferKind::Boss ? Palette::Gold : Palette::Steel, 0.6f * TitleA));
	Layer += 3;

	if (Cards.Num() == 0)
	{
		// Offre ouverte, cartes pas encore reçues du serveur : rien à cliquer, juste le titre
		return Layer;
	}
	EnsureLayouts(Cards, S);
	for (int32 I = 0; I < Cards.Num(); ++I)
	{
		const float Appear = BSHudMath::EaseOut((Queue.SinceOpen() - I * AppearStagger) / AppearS);
		Layer = PaintCard(Geo, Out, Layer, Cards[I], Layouts[I], I, Cards.Num(), bExit ? 1.f : Appear,
			!bExit && I == Queue.Selected(), bExit && I == ExitChosen, bExit, ExitT, S);
	}

	const float BelowRow = (CardTop + CardH + 22.f) * S;
	if (bExit)
	{
		return Layer;
	}
	// Détail de la carte visée : tous ses effets, en clair, sous la rangée (rien n'est coupé sur la carte)
	const float DetailA = Scrim * BSHudMath::EaseOut(Queue.SinceOpen() / AppearS);
	float Y = BelowRow;
	if (Cards.IsValidIndex(Queue.Selected()))
	{
		Y += static_cast<float>(PaintDetail(Geo, Out, Layer, Cards[Queue.Selected()], Y, S, DetailA));
	}
	Layer += 2;

	// Verrou : fine jauge qui se remplit jusqu'à l'ouverture ; l'aide « arrête de cliquer » seulement à qui clique
	const bool bUnlocked = Queue.IsUnlocked();
	Y += 14.f * S;
	if (!bUnlocked)
	{
		const float GaugeW = 220.f * S;
		const FVector2f GP(Screen.X * 0.5f - GaugeW * 0.5f, Y);
		Box(Out, Layer, Geo, GP, FVector2f(GaugeW, 2.f * S), WithAlpha(Palette::TextDim, 0.35f * Scrim));
		Box(Out, Layer + 1, Geo, GP, FVector2f(GaugeW * Queue.LockProgress(), 2.f * S), WithAlpha(Palette::Steel, 0.9f * Scrim));
	}
	Y += 10.f * S;
	const int32 N = Cards.Num();
	const FText Keys = N >= 3 ? LOCTEXT("Keys3", "1 / 2 / 3") : (N == 2 ? LOCTEXT("Keys2", "1 / 2") : LOCTEXT("Keys1", "1"));
	FText Hint;
	if (!bUnlocked && Queue.PressedWhileLocked())
	{
		Hint = LOCTEXT("HintLocked", "Arrête de cliquer pour choisir…");
	}
	else if (bGamepadLast)
	{
		Hint = LOCTEXT("HintPad", "Gauche / droite puis A pour choisir");
	}
	else
	{
		Hint = FText::Format(LOCTEXT("HintKeys", "Clic ou touches {0} pour choisir"), Keys);
	}
	const bool bWarn = !bUnlocked && Queue.PressedWhileLocked();
	TextCentered(Out, Layer + 2, Geo, Screen.X * 0.5f, Y, Hint, Sized(LabelFont, 19.f * S),
		WithAlpha(bWarn ? Palette::Ivory : Palette::TextDim, (bUnlocked || bWarn ? 1.f : 0.6f) * Scrim), 1.f);
	if (Queue.PendingCount() > 0)
	{
		TextCentered(Out, Layer + 2, Geo, Screen.X * 0.5f, Y + 30.f * S,
			FText::Format(LOCTEXT("Waiting", "Offres en attente : {0}"), FText::AsNumber(Queue.PendingCount())),
			Sized(BodyFont, 18.f * S), WithAlpha(Palette::TextDim, Scrim), 1.f);
	}
	return Layer + 4;
}

int32 UBSOfferScreenWidget::PaintDetail(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FBSOfferCard& Card,
	float Top, float S, float A) const
{
	// « Nom  ·  effet 1  ·  effet 2 … » sur une plaque de verre, au plus trois lignes de 20 px sur 1100 px
	const FVector2f Screen = Geo.GetLocalSize();
	const float W = 1100.f * S;
	const FSlateFontInfo F = Sized(BodyFont, 20.f * S);
	const FString Joined = FString::Join(Card.EffectLines, TEXT("  ·  "));
	const TArray<FString> Lines = WrapLines(Joined, F, W - 40.f * S);
	const int32 Shown = FMath::Min(Lines.Num(), 3);
	const float LineH = LineHeight(F, 1.25f);
	const float H = Shown * LineH + 18.f * S;
	const FVector2f P(Screen.X * 0.5f - W * 0.5f, Top);
	Gradient(Out, Layer, Geo, P, FVector2f(W, H), true, {{0.f, WithAlpha(Palette::Ink, 0.f)}, {0.15f, WithAlpha(Palette::Ink, 0.8f * A)},
		{0.85f, WithAlpha(Palette::Ink, 0.8f * A)}, {1.f, WithAlpha(Palette::Ink, 0.f)}});
	for (int32 I = 0; I < Shown; ++I)
	{
		FString L = Lines[I];
		if (I == Shown - 1 && Lines.Num() > Shown)
		{
			L += TEXT("…");
		}
		TextCentered(Out, Layer + 1, Geo, Screen.X * 0.5f, Top + 9.f * S + I * LineH, FText::FromString(L), F, WithAlpha(Palette::Ivory, 0.95f * A), 1.f);
	}
	return FMath::RoundToInt(H);
}

int32 UBSOfferScreenWidget::PaintCard(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FBSOfferCard& Card,
	const FBSOfferCardLayout& L, int32 Index, int32 Count, float Appear, bool bSelected, bool bChosen, bool bExit, float ExitT, float S) const
{
	FBox2f R = CardRect(Geo, Index, Count);
	// Entrée : la carte monte de 40 px en apparaissant ; sortie : la choisie grossit et blanchit, les autres tombent
	float Alpha = Appear;
	FVector2f Offset(0.f, (1.f - Appear) * 40.f * S);
	float Grow = 0.f;
	if (bExit)
	{
		if (bChosen)
		{
			Grow = 10.f * S * BSHudMath::EaseOut(ExitT * 2.f);
			Alpha = 1.f - FMath::Max(ExitT - 0.5f, 0.f) * 2.f;
		}
		else
		{
			Offset.Y += 30.f * S * ExitT;
			Alpha = 1.f - BSHudMath::EaseOut(ExitT * 1.6f);
		}
	}
	// Choix refusé par le verrou : la carte visée (touche 1/2/3 ou sélection) tremble un court instant
	if (!bExit && Index == RefusedIndex && RefusedAge < 0.25f && !bReduceMotion)
	{
		Offset.X += FMath::Sin(RefusedAge * 70.f) * 5.f * S * (1.f - RefusedAge / 0.25f);
	}
	R = FBox2f(R.Min + Offset - FVector2f(Grow, Grow), R.Max + Offset + FVector2f(Grow, Grow));
	if (Alpha <= 0.001f)
	{
		return Layer;
	}
	const FVector2f Pos = R.Min;
	const FVector2f Size = R.GetSize();
	const float Cx = Pos.X + Size.X * 0.5f;
	const FLinearColor Rar = RarityColor(Card.Rarity);
	const FLinearColor FrameC = FrameColor(Card.Rarity);
	// Verrouillé : cartes nettement éteintes (le choix n'est pas encore possible), plein éclat à l'ouverture
	const bool bLocked = !bExit && !Queue.IsUnlocked();
	const float Dim = bLocked ? 0.6f : 1.f;
	const float Sel = Index < 8 ? (bReduceMotion ? (bSelected ? 1.f : 0.f) : Lift[Index]) : 0.f;

	// Halo de sélection autour de la carte, à la couleur de la rareté, qui respire doucement
	if (Sel > 0.01f)
	{
		const float Breath = bReduceMotion ? 1.f : 0.85f + 0.15f * FMath::Sin(Clock * 3.f);
		Glow(Out, Layer, Geo, Pos, Size, 22.f * S, WithAlpha(Rar, 0.30f * Sel * Breath * Alpha));
	}
	// Corps : verre bleu nuit neutre (la rareté se lit au cadre, aux carrés et au libellé, pas à une grande surface)
	Box(Out, Layer + 1, Geo, Pos, Size, WithAlpha(Palette::Ink, 0.94f * Alpha));
	Gradient(Out, Layer + 2, Geo, Pos, Size, false,
		{{0.f, WithAlpha(Palette::Steel, 0.05f * Alpha)}, {0.42f, WithAlpha(Palette::Steel, 0.f)}, {1.f, FLinearColor(0.f, 0.f, 0.f, 0.35f * Alpha)}});
	if (bLocked)
	{
		Box(Out, Layer + 2, Geo, Pos, Size, FLinearColor(0.f, 0.f, 0.f, 0.25f * Alpha));
	}
	// Double cadre : filet extérieur de la famille de rareté, filet intérieur discret
	const float T = FMath::Max(2.f * S, 1.f);
	Frame(Out, Layer + 3, Geo, Pos, Size, T, WithAlpha(FMath::Lerp(FrameC, FLinearColor::White, 0.35f * Sel), (0.75f + 0.25f * Sel) * Alpha * Dim));
	Frame(Out, Layer + 3, Geo, Pos + FVector2f(6.f * S, 6.f * S), Size - FVector2f(12.f * S, 12.f * S), FMath::Max(1.f, S),
		WithAlpha(FrameC, 0.28f * Alpha));
	// Coins renforcés : quatre équerres de 18 px, la touche « métal forgé » sans ornement
	const float C = 18.f * S;
	const FLinearColor Corner = WithAlpha(FMath::Lerp(FrameC, FLinearColor::White, 0.25f), Alpha * Dim);
	for (int32 K = 0; K < 4; ++K)
	{
		const float X = (K & 1) ? Pos.X + Size.X - C : Pos.X;
		const float Y = (K & 2) ? Pos.Y + Size.Y - T * 2.f : Pos.Y;
		Box(Out, Layer + 4, Geo, FVector2f(X, Y), FVector2f(C, T * 2.f), Corner);
		const float Y2 = (K & 2) ? Pos.Y + Size.Y - C : Pos.Y;
		const float X2 = (K & 1) ? Pos.X + Size.X - T * 2.f : Pos.X;
		Box(Out, Layer + 4, Geo, FVector2f(X2, Y2), FVector2f(T * 2.f, C), Corner);
	}
	// Unique : une lumière multicolore fait le tour du cadre (demande de Juan David, 2026-12-14). Traînée continue de
	// segments dont la teinte tourne, en deux passes (halo large et transparent, puis trait vif), sur deux bras opposés
	if (Card.Rarity == EBSRarity::Unique)
	{
		constexpr int32 Segs = 40;
		constexpr float Length = 0.16f;  // part du périmètre couverte par chaque bras
		const float Head = bReduceMotion ? 0.f : Clock * 0.22f;
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const float Thick = (Pass == 0 ? 9.f : 2.5f) * S;
			for (int32 Arm = 0; Arm < 2; ++Arm)
			{
				for (int32 K = 0; K < Segs; ++K)
				{
					const float U0 = static_cast<float>(K) / Segs;
					const float U1 = static_cast<float>(K + 1) / Segs;
					const float At0 = FMath::Frac(Head + Arm * 0.5f - U0 * Length);
					const float At1 = FMath::Frac(Head + Arm * 0.5f - U1 * Length);
					const FVector2f P0 = Perimeter(R, At0);
					const FVector2f P1 = Perimeter(R, At1);
					if (FVector2f::Distance(P0, P1) > Size.X * 0.5f)
					{
						continue;  // passage par un coin du rectangle : segment non tracé plutôt qu'une diagonale
					}
					const float Hue = FMath::Frac(Head * 1.7f + U0 * 0.6f + Arm * 0.5f);
					const FLinearColor Col = FLinearColor::MakeFromHSV8(static_cast<uint8>(Hue * 255.f), 150, 255);
					const float Fade = (1.f - U0) * (1.f - U0);
					Lines(Out, Layer + 5, Geo, {P0, P1}, Thick, WithAlpha(Col, (Pass == 0 ? 0.25f : 1.f) * Fade * Alpha));
				}
			}
		}
	}
	Layer += 6;

	// Emblème de rareté (la place de l'illustration du jeu Godot, en attendant les icônes peintes) : halo léger,
	// deux losanges de contour et un cœur plein ; seule zone teintée de la rareté
	const FVector2f Emblem(Cx, Pos.Y + 74.f * S - 4.f * S * Sel);
	Gradient(Out, Layer, Geo, FVector2f(Pos.X + 8.f * S, Pos.Y + 8.f * S), FVector2f(Size.X - 16.f * S, 128.f * S), false,
		{{0.f, WithAlpha(Rar, 0.f)}, {0.5f, WithAlpha(Rar, 0.08f * Alpha * Dim)}, {1.f, WithAlpha(Rar, 0.f)}});
	const float ER = (38.f + 3.f * Sel) * S;
	Diamond(Out, Layer + 1, Geo, Emblem, ER, FMath::Max(1.5f * S, 1.f), WithAlpha(FrameC, 0.9f * Alpha * Dim));
	Diamond(Out, Layer + 1, Geo, Emblem, ER * 0.62f, FMath::Max(1.f, S), WithAlpha(Rar, 0.8f * Alpha * Dim));
	Diamond(Out, Layer + 1, Geo, Emblem, ER * 0.26f, 0.f, WithAlpha(FMath::Lerp(Rar, FLinearColor::White, 0.3f), Alpha * Dim));
	Lines(Out, Layer + 1, Geo, {Emblem - FVector2f(ER * 1.9f, 0.f), Emblem - FVector2f(ER * 1.15f, 0.f)}, FMath::Max(1.f, S), WithAlpha(FrameC, 0.6f * Alpha));
	Lines(Out, Layer + 1, Geo, {Emblem + FVector2f(ER * 1.15f, 0.f), Emblem + FVector2f(ER * 1.9f, 0.f)}, FMath::Max(1.f, S), WithAlpha(FrameC, 0.6f * Alpha));

	// Ligne de rareté : « [1]  ■■■■□□  ÉPIQUE » (les losanges du jeu en carrés : pas de glyphe manquant)
	const FSlateFontInfo SmallF = Sized(LabelFont, 18.f * S);
	const FText Key = FText::FromString(FString::Printf(TEXT("[%d]"), Index + 1));
	const FText RLabel = RarityLabel(Card.Rarity);
	const FVector2f KeySize = Measure(Key, SmallF);
	const FVector2f LabelSize = Measure(RLabel, SmallF);
	const float Pip = 8.f * S;
	const float PipGap = 4.f * S;
	const float PipsW = 6.f * Pip + 5.f * PipGap;
	const float LineW = KeySize.X + 12.f * S + PipsW + 12.f * S + LabelSize.X;
	const float LineTop = Pos.Y + 124.f * S;
	float X = Cx - LineW * 0.5f;
	Text(Out, Layer, Geo, FVector2f(X, LineTop), Key, SmallF, WithAlpha(Rar, Alpha * Dim), 1.f);
	X += KeySize.X + 12.f * S;
	const float PipY = LineTop + (KeySize.Y - Pip) * 0.5f;
	for (int32 K = 0; K < 6; ++K)
	{
		const FVector2f PP(X + K * (Pip + PipGap), PipY);
		if (K <= BSOfferMath::RarityRank(Card.Rarity))
		{
			Box(Out, Layer, Geo, PP, FVector2f(Pip, Pip), WithAlpha(Rar, Alpha * Dim));
		}
		else
		{
			Frame(Out, Layer, Geo, PP, FVector2f(Pip, Pip), FMath::Max(1.f, S), WithAlpha(Rar, 0.5f * Alpha * Dim));
		}
	}
	X += PipsW + 12.f * S;
	Text(Out, Layer, Geo, FVector2f(X, LineTop), RLabel, SmallF, WithAlpha(Rar, Alpha * Dim), 1.f);

	// Nom (Cormorant, deux lignes au plus), puis étiquettes, puis effets en clair (coupures pré-calculées)
	float Y = LineTop + KeySize.Y + 16.f * S;
	const FSlateFontInfo NameF = Sized(TitleFont, 32.f * S);
	for (const FString& NameLine : L.NameLines)
	{
		TextCentered(Out, Layer, Geo, Cx, Y, FText::FromString(NameLine), NameF, WithAlpha(Palette::Ivory, Alpha * (bLocked ? 0.8f : 1.f)), 1.f);
		Y += LineHeight(NameF, 1.05f);
	}
	const TArray<EBSCardTag> Tags = BSOfferMath::TagsFor(Card);
	if (Tags.Num() > 0)
	{
		TArray<FText> Parts;
		for (EBSCardTag Tag : Tags)
		{
			Parts.Add(TagLabel(Tag));
		}
		Y += 6.f * S;
		const FVector2f TagSize = TextCentered(Out, Layer, Geo, Cx, Y, FText::Join(FText::FromString(TEXT("  ·  ")), Parts), SmallF,
			WithAlpha(Palette::Steel, 0.9f * Alpha * Dim), 1.f);
		Y += TagSize.Y;
	}
	Y += 10.f * S;
	FadedRule(Out, Layer, Geo, FVector2f(Cx, Y), Size.X * 0.6f, FMath::Max(1.f, S), WithAlpha(FrameC, 0.5f * Alpha));
	Y += 14.f * S;
	const FSlateFontInfo BodyF = Sized(BodyFont, L.EffectPx * S);
	const float LineH = LineHeight(BodyF, 1.3f);
	for (const FString& Line : L.EffectLines)
	{
		if (Line.IsEmpty())
		{
			Y += 4.f * S;
			continue;
		}
		TextCentered(Out, Layer, Geo, Cx, Y, FText::FromString(Line), BodyF, WithAlpha(Palette::Ivory, 0.92f * Alpha * (bLocked ? 0.8f : 1.f)), 1.f);
		Y += LineH;
	}
	if (L.HiddenEffects > 0)
	{
		// Le reste est dans la ligne de détail sous la rangée
		TextCentered(Out, Layer, Geo, Cx, Y, FText::Format(LOCTEXT("MoreEffects", "… +{0} effets (détail dessous)"), FText::AsNumber(L.HiddenEffects)),
			BodyF, WithAlpha(Palette::Steel, Alpha), 1.f);
	}
	// Bas de carte : « Nouveau » ou « ×2 → ×3 »
	const FText Owned = Card.Owned <= 0 ? LOCTEXT("New", "Nouveau")
		: FText::Format(LOCTEXT("Owned", "×{0} → ×{1}"), FText::AsNumber(Card.Owned), FText::AsNumber(Card.Owned + 1));
	TextCentered(Out, Layer, Geo, Cx, Pos.Y + Size.Y - 44.f * S, Owned, SmallF, WithAlpha(Palette::Steel, Alpha), 1.f);

	// Choisie : éclat blanc qui s'efface
	if (bChosen)
	{
		Box(Out, Layer + 2, Geo, Pos, Size, FLinearColor(1.f, 1.f, 1.f, 0.35f * (1.f - ExitT) * Alpha));
	}
	return Layer + 3;
}

#undef LOCTEXT_NAMESPACE
