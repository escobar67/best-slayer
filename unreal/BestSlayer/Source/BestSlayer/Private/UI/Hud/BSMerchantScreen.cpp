#include "UI/Hud/BSMerchantScreen.h"

#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuPause.h"

namespace BSMerchantScreenDetail
{
	constexpr float CardW = 400.f;
	constexpr float CardH = 560.f;
	constexpr float CardGap = 28.f;
	constexpr float CardTop = 262.f;
	constexpr float ArtH = 150.f;
	/** L'étal s'ouvre d'une touche de jeu : elle ne doit rien acheter. */
	constexpr float GuardS = 0.2f;
	/** Le choix saute à un autre article après un achat : un double appui ne doit pas le payer aussi. */
	constexpr float AgainS = 0.35f;
	constexpr float StatusS = 2.6f;
	constexpr FBSMenuColor StallNight{0.027f, 0.035f, 0.051f, 1.f};
	constexpr FBSMenuColor StallWhite{1.f, 1.f, 1.f, 1.f};
	/** Violet de la Faille : le rouge reste aux coups. */
	constexpr FBSMenuColor Curse{0.86f, 0.55f, 1.f, 1.f};

	int32 RowOf(const FString& Id)
	{
		for (int32 I = 0; I < 9; ++I)
		{
			if (Id == FString(TEXT("buy.")) + FString::FromInt(I)) { return I; }
		}
		return -1;
	}
}

FString BSMerchantWords::RarityAndDiscount(const FString& Rarity, double Discount)
{
	const int32 Percent = FMath::RoundToInt(static_cast<float>(Discount * 100.0));
	const FString Word = BSMenuRarity::Name(Rarity);
	return Percent > 0 ? Word + FString(TEXT("  ·  −")) + FString::FromInt(Percent) + FString(TEXT(" %")) : Word;
}

FBSMerchantScreen::FBSMerchantScreen(const FBSMenuTexts& InTexts, const FBSMerchantView& InView) : FBSMenuScreen(InTexts), View(InView)
{
	bInteractCloses = true;
}

void FBSMerchantScreen::SetView(const FBSMerchantView& InView)
{
	View = InView;
	Rebuild();
	// L'article acheté ne garde pas le choix : il passe au premier qui peut l'être, sinon à la sortie
	const FBSMenuItem* At = Page.Focused();
	if (At == nullptr || At->bEnabled) { return; }
	for (int32 I = 0; I < Page.Items.Num(); ++I)
	{
		if (Page.Items[I].bEnabled)
		{
			Page.Focus = I;
			return;
		}
	}
}

void FBSMerchantScreen::Answer(const FString& Refusal)
{
	bStatusBad = !Refusal.IsEmpty();
	if (!bStatusBad) { BoughtAt = Time; }
	Status = bStatusBad ? Refusal : FString(TEXT("Affaire conclue."));
	StatusAt = Time;
	Sound(bStatusBad ? EBSMenuSound::Refuse : EBSMenuSound::Accept);
}

bool FBSMerchantScreen::AcceptsInput() const { return Time > BSMerchantScreenDetail::GuardS && Time - BoughtAt > BSMerchantScreenDetail::AgainS; }

void FBSMerchantScreen::Rebuild()
{
	using namespace BSMerchantScreenDetail;
	const int32 Count = View.Rows.Num();
	const float All = CardW * static_cast<float>(Count) + CardGap * static_cast<float>(FMath::Max(Count - 1, 0));
	TArray<FBSMenuItem> Items;
	for (int32 I = 0; I < Count; ++I)
	{
		const FBSMerchantRow& Row = View.Rows[I];
		FBSMenuItem Item;
		Item.Id = FString(TEXT("buy.")) + FString::FromInt(I);
		Item.Label = Row.Name;
		Item.Kind = EBSMenuItemKind::Custom;
		Item.Rect = FBSMenuRect{(Width - All) * 0.5f + (CardW + CardGap) * static_cast<float>(I), CardTop, CardW, CardH};
		Item.bEnabled = !Row.bSold && Row.Price <= View.Gold;
		// Même hors de portée, l'article se parcourt : on veut pouvoir le lire
		Item.Note = Row.bSold ? FString(TEXT("Vendu"))
			: (Item.bEnabled ? FString() : FString(TEXT("Il manque ")) + FString::FromInt(Row.Price - View.Gold) + FString(TEXT(" or")));
		Items.Add(Item);
	}
	FBSMenuItem Close;
	Close.Id = TEXT("close");
	Close.Label = TEXT("Reprendre la partie");
	Close.Kind = EBSMenuItemKind::Button;
	Close.Rect = FBSMenuRect{(Width - 380.f) * 0.5f, 888.f, 380.f, 60.f};
	Items.Add(Close);
	Page.Set(Items);
}

void FBSMerchantScreen::OnAccept(const FBSMenuItem& Item)
{
	const int32 Row = BSMerchantScreenDetail::RowOf(Item.Id);
	if (Row >= 0) { Emit(TEXT("buy"), FString::FromInt(Row)); }
	else { OnBack(); }
}

void FBSMerchantScreen::OnBack()
{
	Sound(EBSMenuSound::Back);
	Emit(TEXT("close"));
}

void FBSMerchantScreen::PaintRow(IBSMenuCanvas& C, const FBSMenuItem& Item, const FBSMerchantRow& Row, int32 Index) const
{
	using namespace BSMerchantScreenDetail;
	const float In = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.05f + 0.06f * static_cast<float>(Index), 0.26f);
	const FBSMenuLayer Enter(C, In * (Row.bSold ? 0.45f : 1.f), 0.f, (1.f - In) * 28.f);
	const FBSMenuRect R = Item.Rect;
	const FBSMenuColor Tone = BSMenuRarity::Color(Row.Rarity);
	const float Cx = R.X + R.W * 0.5f;
	C.Glow(R, 28.f, FBSMenuColor{0.f, 0.f, 0.f, 0.5f});
	// Lueur du choix sous le fond : la carte lue garde son contraste
	if (Item.Glow > 0.f) { C.Glow(R, 18.f, BSMenuTint::Steel.WithA(0.3f * Item.Glow)); }
	C.Box(R, StallNight.WithA(0.96f));
	// Emblème : même image que sur les cartes, dans son cadre, comme sur la fiche
	const FBSMenuRect Art{R.X + (R.W - ArtH) * 0.5f, R.Y + 26.f, ArtH, ArtH};
	C.Gradient({R.X, R.Y, R.W, ArtH + 60.f}, false, {{0.f, Tone.WithA(0.16f + 0.1f * Item.Glow)}, {1.f, Tone.WithA(0.f)}});
	C.Image(Row.Emblem, Art, {0.f, 0.f, 1.f, 1.f}, StallWhite);
	C.Frame(Art, 1.f, Tone.WithA(0.55f));
	C.Box({R.X, R.Y, R.W, 3.f}, Tone);

	C.Text(Cx, R.Y + ArtH + 62.f, BSMenuFormat::Upper(BSMenuRarity::Name(Row.Rarity)), BSMenuDraw::Label(18.f, Tone).Aligned(EBSMenuAlign::Center));
	const FBSMenuTextStyle Name = BSMenuDraw::Title(30.f).Aligned(EBSMenuAlign::Center);
	const TArray<FString> Names = C.Wrap(Row.Name, Name, R.W - 36.f);
	float Y = R.Y + ArtH + 102.f;
	for (int32 I = 0; I < Names.Num() && I < 2; ++I, Y += 32.f) { C.Text(Cx, Y, Names[I], Name); }
	const FBSMenuTextStyle Say = BSMenuDraw::Body(20.f, BSMenuTint::Ink).Aligned(EBSMenuAlign::Center);
	const FBSMenuTextStyle Bad = BSMenuDraw::Strong(20.f, Curse).Aligned(EBSMenuAlign::Center);
	const FString Doomed = Row.Curse.IsEmpty() ? FString() : FString(TEXT("Maudit : ")) + Row.Curse;
	const float Foot = R.Bottom() - 92.f;
	const int32 BadLines = Doomed.IsEmpty() ? 0 : C.Wrap(Doomed, Bad, R.W - 40.f).Num();
	const float BadH = BadLines > 0 ? static_cast<float>(BadLines) * 26.f + 18.f : 0.f;
	const int32 Room = FMath::Max(FMath::FloorToInt((Foot - BadH - Y) / 26.f), 1);
	C.Paragraph(Cx, Y + 6.f, R.W - 40.f, Row.Description, Say, 26.f, Room);
	if (BadLines > 0)
	{
		// L'inconvénient est écrit en toutes lettres avant l'achat, toujours au même endroit
		const float Top = Foot - BadH;
		C.Gradient({R.X + 2.f, Top, R.W - 4.f, BadH - 6.f}, true, {{0.f, Curse.WithA(0.f)}, {0.5f, Curse.WithA(0.13f)}, {1.f, Curse.WithA(0.f)}});
		C.Paragraph(Cx, Top + 23.f, R.W - 40.f, Doomed, Bad, 26.f);
	}

	C.Gradient({R.X + 24.f, Foot, R.W - 48.f, 1.f}, true, {{0.f, StallWhite.WithA(0.f)}, {0.5f, StallWhite.WithA(0.22f)}, {1.f, StallWhite.WithA(0.f)}});
	const int32 Percent = FMath::RoundToInt(static_cast<float>(Row.Discount * 100.0));
	const FBSMenuTextStyle Cost = BSMenuDraw::Number(38.f, Item.bEnabled ? BSMenuTint::GoldLight : BSMenuTint::Dim);
	C.Text(R.X + 24.f, R.Bottom() - 46.f, FString::FromInt(Row.Price) + FString(TEXT(" or")), Cost);
	if (Percent > 0)
	{
		C.Text(R.Right() - 24.f, R.Bottom() - 46.f, FString(TEXT("−")) + FString::FromInt(Percent) + FString(TEXT(" %")),
			BSMenuDraw::Strong(26.f, Item.bEnabled ? BSMenuTint::Gold : BSMenuTint::Dim).Aligned(EBSMenuAlign::Right));
	}
	C.Text(R.X + 24.f, R.Bottom() - 18.f, Item.Note.IsEmpty() ? FString(TEXT("Acheter")) : Item.Note,
		BSMenuDraw::Body(18.f, Item.bEnabled ? BSMenuTint::Soft : BSMenuTint::Dim));
	C.Frame(R, 1.f, StallWhite.WithA(0.12f));
	if (Item.Glow > 0.f)
	{
		C.Frame(R, 2.f, BSMenuTint::Steel.WithA(Item.Glow));
	}
	if (Item.Press > 0.f && !Env.bPhotosensitive) { C.Box(R, StallWhite.WithA(0.1f * Item.Press)); }
}

void FBSMerchantScreen::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMerchantScreenDetail;
	const float In = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.2f);
	C.Box({0.f, 0.f, Width, IBSMenuCanvas::Height}, StallNight.WithA(0.82f * In));
	const float Cx = Width * 0.5f;
	{
		const FBSMenuLayer Head(C, In);
		C.Text(Cx, 116.f, TEXT("Marchand Louche"), BSMenuDraw::Title(60.f).Aligned(EBSMenuAlign::Center));
		// Le boniment suit l'article regardé : il peut mentir, jamais les chiffres
		const int32 Row = RowOf(Page.FocusId());
		const FString Patter = View.Rows.IsValidIndex(Row) && !View.Rows[Row].bSold && !View.Rows[Row].Pitch.IsEmpty()
			? FString(TEXT("« ")) + View.Rows[Row].Pitch + FString(TEXT(" »")) : FString(TEXT("« Prends ton temps, la vague t'attend. »"));
		C.Paragraph(Cx, 160.f, FMath::Min(Width - 200.f, 1100.f), Patter, BSMenuDraw::Body(22.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Center), 28.f, 2);
		C.Text(Cx, 236.f, FString(TEXT("Ta bourse : ")) + FString::FromInt(View.Gold) + FString(TEXT(" or")),
			BSMenuDraw::Strong(24.f, BSMenuTint::GoldLight).Aligned(EBSMenuAlign::Center));
	}
	for (int32 I = 0; I < View.Rows.Num() && I < Page.Items.Num(); ++I) { PaintRow(C, Page.Items[I], View.Rows[I], I); }
	const FBSMenuItem& Close = Page.Items.Last();
	BSMenuDraw::Item(C, Close, Page.Focus == Page.Items.Num() - 1, Time);
	const float Left = StatusS - (Time - StatusAt);
	if (!Status.IsEmpty() && Left > 0.f)
	{
		const FBSMenuLayer Fade(C, FMath::Min(Left / 0.4f, 1.f));
		C.Text(Cx, 866.f, Status, BSMenuDraw::Strong(22.f, bStatusBad ? BSMenuTint::Soft : BSMenuTint::GoldLight).Aligned(EBSMenuAlign::Center));
	}
	const float X = BSMenuDraw::KeyHintRight(C, Width - 96.f, 1020.f, View.CloseKey[Env.bPad ? 1 : 0], TEXT("Reprendre"));
	BSMenuDraw::KeyHintRight(C, X - 36.f, 1020.f, Env.bPad ? TEXT("A") : TEXT("Entrée"), TEXT("Acheter"));
}
