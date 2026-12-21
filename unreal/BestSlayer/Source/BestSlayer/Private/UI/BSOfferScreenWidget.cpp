#include "UI/BSOfferScreenWidget.h"

#include "BSHudPaint.h"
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
}

void UBSOfferScreenWidget::ClearOffers()
{
	Queue.Clear();
	ExitAge = -1.f;
	ExitCards.Reset();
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
	const int32 Before = Queue.Selected();
	if (Queue.MoveSelection(Step) != Before)
	{
		BP_OnSelectionMoved(Queue.Selected());
	}
}

void UBSOfferScreenWidget::TryChoose(int32 Index)
{
	if (!Queue.HasCards() || ExitAge >= 0.f)
	{
		return;
	}
	if (!Queue.IsUnlocked())
	{
		// Un joueur qui mitraille l'attaque ne prend pas une carte par accident : l'appui relance le délai de calme
		Queue.NotePress();
		RefusedAge = 0.f;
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
	OnCardChosen.Broadcast(ExitCards[Chosen].Id, Chosen);
}

void UBSOfferScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const float Dt = FMath::Min(InDeltaTime, 0.1f);
	Clock += Dt;
	RefusedAge += Dt;
	Queue.Tick(Dt);

	if (Queue.HasCards() && !bShownEventSent)
	{
		bShownEventSent = true;
		BP_OnOfferShown(BSOfferMath::RarityRank(BSOfferMath::BestRarity(Queue.GetCards())));
	}
	if (Queue.HasCards())
	{
		const int32 Step = Stick.Step(StickX, Dt, Tuning);
		if (Step != 0)
		{
			Move(Step);
		}
	}
	// Lévitation lissée (ressort critique simple) : la carte visée monte, les autres se posent
	for (int32 I = 0; I < 8; ++I)
	{
		const float Target = (Queue.HasCards() && I == Queue.Selected()) ? 1.f : 0.f;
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
		StickX = InAnalogEvent.GetAnalogValue();
		return FReply::Handled();
	}
	return Super::NativeOnAnalogValueChanged(InGeometry, InAnalogEvent);
}

FReply UBSOfferScreenWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Queue.HasCards() && ExitAge < 0.f)
	{
		const FVector2f Local = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
		const int32 At = CardAt(InGeometry, Local);
		Hovered = At;
		if (At >= 0 && At != Queue.Selected())
		{
			Queue.SetSelected(At);
			BP_OnSelectionMoved(At);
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
	const float TitleIn = BSHudMath::EaseOut(Queue.SinceOpen() / 0.3f);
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
	const bool bUnlocked = !bExit && Queue.IsUnlocked();
	for (int32 I = 0; I < Cards.Num(); ++I)
	{
		const float Appear = BSHudMath::EaseOut((Queue.SinceOpen() - I * AppearStagger) / AppearS);
		Layer = PaintCard(Geo, Out, Layer, Cards[I], I, Cards.Num(), bExit ? 1.f : Appear,
			!bExit && I == Queue.Selected(), bExit && I == ExitChosen, ExitT, S);
	}

	// Aide sous les cartes (levelup.hint / hint_locked) ; pas de relance tant que le tirage n'est pas porté
	if (!bExit)
	{
		const float HintTop = (CardTop + CardH + 46.f) * S;
		const FText Hint = bUnlocked ? LOCTEXT("Hint", "Clic, touches 1 / 2 / 3 ou manette (gauche/droite + A) pour choisir")
			: LOCTEXT("HintLocked", "Arrête de cliquer pour choisir…");
		TextCentered(Out, Layer, Geo, Screen.X * 0.5f, HintTop, Hint, Sized(LabelFont, 19.f * S),
			WithAlpha(bUnlocked ? Palette::TextDim : Palette::Steel, Scrim), 1.f);
		if (Queue.PendingCount() > 0)
		{
			TextCentered(Out, Layer, Geo, Screen.X * 0.5f, HintTop + 30.f * S,
				FText::Format(LOCTEXT("Waiting", "Offres en attente : {0}"), FText::AsNumber(Queue.PendingCount())),
				Sized(BodyFont, 18.f * S), WithAlpha(Palette::TextDim, Scrim), 1.f);
		}
		Layer += 2;
	}
	return Layer;
}

int32 UBSOfferScreenWidget::PaintCard(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FBSOfferCard& Card,
	int32 Index, int32 Count, float Appear, bool bSelected, bool bChosen, float ExitT, float S) const
{
	FBox2f R = CardRect(Geo, Index, Count);
	// Entrée : la carte monte de 40 px en apparaissant ; sortie : la choisie grossit et blanchit, les autres tombent
	float Alpha = Appear;
	FVector2f Offset(0.f, (1.f - Appear) * 40.f * S);
	float Grow = 0.f;
	if (ExitT > 0.f)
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
	// Choix refusé par le verrou : la carte visée tremble un court instant
	if (bSelected && RefusedAge < 0.25f)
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
	const bool bLocked = !Queue.IsUnlocked() && ExitT <= 0.f;
	const float Dim = bLocked ? 0.82f : 1.f;
	const float Sel = Index < 8 ? Lift[Index] : 0.f;

	// Halo de sélection autour de la carte, à la couleur de la rareté, qui respire doucement
	if (Sel > 0.01f)
	{
		const float Breath = 0.85f + 0.15f * FMath::Sin(Clock * 3.f);
		Glow(Out, Layer, Geo, Pos, Size, 22.f * S, WithAlpha(Rar, 0.30f * Sel * Breath * Alpha));
	}
	// Corps : verre sombre, lueur de rareté en haut, fond plus profond en bas
	Box(Out, Layer + 1, Geo, Pos, Size, WithAlpha(Palette::Ink, 0.94f * Alpha));
	Gradient(Out, Layer + 2, Geo, Pos, Size, false,
		{{0.f, WithAlpha(Rar, 0.20f * Alpha * Dim)}, {0.42f, WithAlpha(Rar, 0.f)}, {1.f, FLinearColor(0.f, 0.f, 0.f, 0.35f * Alpha)}});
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
	// Unique : une lumière multicolore fait le tour du cadre (demande de Juan David, 2026-12-14)
	if (Card.Rarity == EBSRarity::Unique)
	{
		constexpr int32 Tail = 28;
		for (int32 K = 0; K < Tail; ++K)
		{
			const float U = 1.f - static_cast<float>(K) / Tail;
			for (int32 Arm = 0; Arm < 2; ++Arm)
			{
				const float At = Clock * 0.22f + Arm * 0.5f - K * 0.004f;
				const FLinearColor Hue = FLinearColor::MakeFromHSV8(static_cast<uint8>(FMath::Fmod(At * 255.f * 1.7f + K * 3.f, 255.f)), 140, 255);
				const FVector2f P = Perimeter(R, At);
				const float Dot = (2.f + 3.f * U) * S;
				Box(Out, Layer + 5, Geo, P - FVector2f(Dot, Dot) * 0.5f, FVector2f(Dot, Dot), WithAlpha(Hue, U * U * Alpha));
			}
		}
	}
	Layer += 6;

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
	// Emblème de rareté (la place de l'illustration du jeu Godot, en attendant les icônes peintes) : halo, deux
	// losanges de contour et un cœur plein ; il grossit d'un rien sur la carte visée
	const FVector2f Emblem(Cx, Pos.Y + 74.f * S - 4.f * S * Sel);
	Gradient(Out, Layer, Geo, FVector2f(Pos.X + 8.f * S, Pos.Y + 8.f * S), FVector2f(Size.X - 16.f * S, 128.f * S), false,
		{{0.f, WithAlpha(Rar, 0.f)}, {0.5f, WithAlpha(Rar, 0.16f * Alpha * Dim)}, {1.f, WithAlpha(Rar, 0.f)}});
	const float ER = (38.f + 3.f * Sel) * S;
	Diamond(Out, Layer + 1, Geo, Emblem, ER, FMath::Max(1.5f * S, 1.f), WithAlpha(FrameC, 0.9f * Alpha * Dim));
	Diamond(Out, Layer + 1, Geo, Emblem, ER * 0.62f, FMath::Max(1.f, S), WithAlpha(Rar, 0.8f * Alpha * Dim));
	Diamond(Out, Layer + 1, Geo, Emblem, ER * 0.26f, 0.f, WithAlpha(FMath::Lerp(Rar, FLinearColor::White, 0.3f), Alpha * Dim));
	Lines(Out, Layer + 1, Geo, {Emblem - FVector2f(ER * 1.9f, 0.f), Emblem - FVector2f(ER * 1.15f, 0.f)}, FMath::Max(1.f, S), WithAlpha(FrameC, 0.6f * Alpha));
	Lines(Out, Layer + 1, Geo, {Emblem + FVector2f(ER * 1.15f, 0.f), Emblem + FVector2f(ER * 1.9f, 0.f)}, FMath::Max(1.f, S), WithAlpha(FrameC, 0.6f * Alpha));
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

	// Nom (Cormorant, deux lignes au plus), puis étiquettes, puis effets en clair
	float Y = LineTop + KeySize.Y + 16.f * S;
	Y += WrappedCentered(Out, Layer, Geo, Cx, Y, Size.X - 48.f * S, Card.Name, Sized(TitleFont, 32.f * S),
		WithAlpha(Palette::Ivory, Alpha), 1.05f, 2);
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
	// Effets en clair : 20 px, ou 18 px (plancher du jeu) si le texte ne tient pas ; la carte ne s'allonge jamais
	const float Bottom = Pos.Y + Size.Y - 54.f * S;
	const float TextW = Size.X - 52.f * S;
	FSlateFontInfo BodyF = Sized(BodyFont, 20.f * S);
	auto Needed = [&](const FSlateFontInfo& F)
	{
		float H = 0.f;
		for (const FString& Line : Card.EffectLines)
		{
			H += WrapLines(Line, F, TextW).Num() * LineHeight(F, 1.3f) + 4.f * S;
		}
		return H;
	};
	if (Needed(BodyF) > Bottom - Y)
	{
		BodyF = Sized(BodyFont, 18.f * S);
	}
	for (const FString& Line : Card.EffectLines)
	{
		const int32 Room = FMath::FloorToInt((Bottom - Y) / LineHeight(BodyF, 1.3f));
		if (Room <= 0)
		{
			break;
		}
		Y += WrappedCentered(Out, Layer, Geo, Cx, Y, TextW, Line, BodyF, WithAlpha(Palette::Ivory, 0.92f * Alpha), 1.3f, Room);
		Y += 4.f * S;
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
