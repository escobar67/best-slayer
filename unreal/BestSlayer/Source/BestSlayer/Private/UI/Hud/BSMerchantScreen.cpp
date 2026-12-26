#include "UI/Hud/BSMerchantScreen.h"
#include "Core/BSLangue.h"

#include "UI/BSOfferModels.h"
#include "UI/Hud/BSRunOfferBoard.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuPause.h"

namespace BSMerchantScreenDetail
{
	// Les vraies cartes de la partie, debout sur le comptoir : leur pied touche la planche peinte (render_lieux.py)
	constexpr float CardW = 340.f;
	constexpr float CardH = 514.f;
	constexpr float CardGap = 44.f;
	/** Sous le bec du Marchand : son masque et ses épaules restent au-dessus de sa marchandise. */
	constexpr float CardTop = 336.f;
	/** Image en grand tant que les trois textes tiennent dessous ; un seul trop long la serre pour toutes. */
	constexpr float ArtBig = 224.f;
	constexpr float ArtSmall = 140.f;

	int32 NameLines(const IBSMenuCanvas& C, const FBSMerchantRow& Row) { return FMath::Min(C.Wrap(Row.Name, BSMenuDraw::Title(30.f), CardW - 32.f).Num(), 2); }
	FString Doom(const FBSMerchantRow& Row) { return Row.Curse.IsEmpty() ? FString() : BS_SAY("Maudit : %s", BSLangue::Tr(Row.Curse)); }
	float DoomH(const IBSMenuCanvas& C, const FBSMerchantRow& Row) { return Row.Curse.IsEmpty() ? 0.f : static_cast<float>(C.Wrap(Doom(Row), BSMenuDraw::Strong(20.f), CardW - 40.f).Num()) * 26.f + 18.f; }

	float ArtFor(const IBSMenuCanvas& C, const TArray<FBSMerchantRow>& Rows)
	{
		for (const FBSMerchantRow& Row : Rows)
		{
			const float Said = static_cast<float>(C.Wrap(Row.Description, BSMenuDraw::Body(20.f), CardW - 40.f).Num()) * 26.f;
			if (ArtBig + 78.f + 31.f * static_cast<float>(NameLines(C, Row)) + Said + DoomH(C, Row) + 16.f > CardH) { return ArtSmall; }
		}
		return ArtBig;
	}
	/** Étiquette de prix en laiton, vissée au bord du comptoir sous sa carte. */
	constexpr float TagTop = 856.f;
	constexpr float TagH = 70.f;
	/** L'étal s'ouvre d'une touche de jeu : elle ne doit rien acheter. */
	constexpr float GuardS = 0.2f;
	/** Le choix saute à un autre article après un achat : un double appui ne doit pas le payer aussi. */
	constexpr float AgainS = 0.35f;
	constexpr float StatusS = 2.6f;
	constexpr FBSMenuColor StallNight{0.027f, 0.035f, 0.051f, 1.f};
	/** Marge des deux coins où sont le nom du Marchand et la bourse. */
	constexpr float StallEdge = 72.f;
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
	return Percent > 0 ? Word + FString(TEXT("  ·  −")) + FString::FromInt(Percent) + FString(BSLangue::PercentSign()) : Word;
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
	Status = bStatusBad ? Refusal : BS_TR("Affaire conclue.");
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
		Item.Rect = FBSMenuRect{(Width - All) * 0.5f + (CardW + CardGap) * static_cast<float>(I), CardTop, CardW, TagTop + TagH - CardTop};
		Item.bEnabled = !Row.bSold && Row.Price <= View.Gold;
		// Même hors de portée, l'article se parcourt : on veut pouvoir le lire
		Item.Note = Row.bSold ? BS_TR("Vendu")
			: (Item.bEnabled ? FString() : BS_SAY("Il manque %s or", BSMenuFormat::GroupDigits(Row.Price - View.Gold)));
		Items.Add(Item);
	}
	FBSMenuItem Close;
	Close.Id = TEXT("close");
	Close.Label = BS_TR("Reprendre la partie");
	Close.Kind = EBSMenuItemKind::Button;
	Close.Rect = FBSMenuRect{(Width - 340.f) * 0.5f, 982.f, 340.f, 56.f};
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

void FBSMerchantScreen::PaintRow(IBSMenuCanvas& C, const FBSMenuItem& Item, const FBSMerchantRow& Row, int32 Index, float ArtTall) const
{
	using namespace BSMerchantScreenDetail;
	const float In = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.05f + 0.06f * static_cast<float>(Index), 0.26f);
	const float Lift = Env.bReduceMotion ? 0.f : 8.f * Item.Glow;
	const FBSMenuRect R{Item.Rect.X, CardTop - Lift, CardW, CardH};
	const float Cx = R.X + R.W * 0.5f;
	{
		const FBSMenuLayer Enter(C, In * (Row.bSold ? 0.4f : 1.f), 0.f, (1.f - In) * -36.f);
		// Son ombre reste sur la planche quand la carte se soulève
		C.Glow({R.X + 14.f, CardTop + CardH - 6.f, R.W - 28.f, 8.f}, 20.f, FBSMenuColor{0.f, 0.f, 0.f, 0.75f});
		BSRunOfferBoard::PaintBlank(C, R, ArtTall, BSOfferMath::RarityFromId(Row.Rarity), Row.Emblem, Item.Glow, Env.bReduceMotion ? 0.12f : Time);
		const FBSMenuTextStyle Name = BSMenuDraw::Title(30.f).Aligned(EBSMenuAlign::Center);
		const TArray<FString> Names = C.Wrap(Row.Name, Name, R.W - 32.f);
		float Y = R.Y + ArtTall + 70.f;
		for (int32 I = 0; I < Names.Num() && I < 2; ++I, Y += 31.f) { C.Text(Cx, Y, Names[I], Name); }
		const FBSMenuTextStyle Say = BSMenuDraw::Body(20.f, BSMenuTint::Ink).Aligned(EBSMenuAlign::Center);
		const FBSMenuTextStyle Bad = BSMenuDraw::Strong(20.f, Curse).Aligned(EBSMenuAlign::Center);
		const FString Doomed = Doom(Row);
		const float Foot = R.Bottom() - 16.f;
		const int32 BadLines = Doomed.IsEmpty() ? 0 : C.Wrap(Doomed, Bad, R.W - 40.f).Num();
		const float BadH = DoomH(C, Row);
		const int32 Room = FMath::Max(FMath::FloorToInt((Foot - BadH - Y) / 26.f), 1);
		C.Paragraph(Cx, Y + 8.f, R.W - 40.f, Row.Description, Say, 26.f, Room);
		if (BadLines > 0)
		{
			// L'inconvénient est écrit en toutes lettres avant l'achat, toujours au même endroit
			const float Top = Foot - BadH;
			C.Gradient({R.X + 2.f, Top, R.W - 4.f, BadH - 6.f}, true, {{0.f, Curse.WithA(0.f)}, {0.5f, Curse.WithA(0.13f)}, {1.f, Curse.WithA(0.f)}});
			C.Paragraph(Cx, Top + 23.f, R.W - 40.f, Doomed, Bad, 26.f);
		}
		if (Item.Press > 0.f && !Env.bPhotosensitive) { C.Box(R, StallWhite.WithA(0.1f * Item.Press)); }
	}
	// Le prix : une plaquette de laiton sous la carte, qui reste après la vente
	const FBSMenuLayer Tagged(C, In);
	const FBSMenuRect Tag{R.X + 10.f, TagTop, R.W - 20.f, TagH};
	C.Glow(Tag, 12.f, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
	BSMenuDraw::Matter(C, Tag, EBSMatter::Brass, 0.72f + 0.28f * Item.Glow);
	if (Item.Glow > 0.f) { C.Frame(Tag, 2.f, BSMenuTint::GoldLight.WithA(0.9f * Item.Glow)); }
	const int32 Percent = FMath::RoundToInt(static_cast<float>(Row.Discount * 100.0));
	if (Row.bSold)
	{
		C.Text(Cx, Tag.Y + 45.f, Item.Note, BSMenuDraw::Title(30.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Center));
		return;
	}
	const FBSMenuTextStyle Cost = BSMenuDraw::Number(32.f, Item.bEnabled ? BSMenuTint::GoldLight : BSMenuTint::Soft);
	const FString Price = BS_SAY("%s or", BSMenuFormat::GroupDigits(Row.Price));
	C.Text(Tag.X + 26.f, Tag.Y + 36.f, Price, Cost);
	if (Percent > 0)
	{
		C.Text(Tag.Right() - 26.f, Tag.Y + 36.f, FString(TEXT("−")) + FString::FromInt(Percent) + FString(BSLangue::PercentSign()),
			BSMenuDraw::Strong(24.f, BSMenuTint::GoldLight).Aligned(EBSMenuAlign::Right));
	}
	C.TextFit(Tag.X + 26.f, Tag.Y + 59.f, Tag.W - 52.f, Item.Note.IsEmpty() ? BS_TR("Acheter") : Item.Note, BSMenuDraw::Body(18.f, BSMenuTint::Ink));
}

void FBSMerchantScreen::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMerchantScreenDetail;
	const float In = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.2f);
	// Son étal, lui derrière : les textes se rangent de part et d'autre du chapeau
	BSMenuDraw::Place(C, TEXT("etal.jpg"), 0.48f, 1.f, In);
	// Les deux coins du haut s'éteignent sous les mots, sans bord
	C.Glow({-160.f, -160.f, 480.f + 160.f, 160.f + 150.f}, 150.f, StallNight.WithA(0.94f * In));
	C.Glow({Width - 270.f, -160.f, 270.f + 160.f, 160.f + 150.f}, 150.f, StallNight.WithA(0.94f * In));
	C.Gradient({0.f, 900.f, Width, 180.f}, false, {{0.f, StallNight.WithA(0.f)}, {0.5f, StallNight.WithA(0.82f * In)}, {1.f, StallNight.WithA(0.92f * In)}});
	{
		const FBSMenuLayer Head(C, In);
		const float Room = Width * 0.5f - 210.f - StallEdge;
		C.TextFit(StallEdge, 104.f, Room, BS_TR("Marchand Louche"), BSMenuDraw::Title(56.f), 36.f);
		// Le boniment suit l'article regardé : il peut mentir, jamais les chiffres
		const int32 Row = RowOf(Page.FocusId());
		const FString Patter = View.Rows.IsValidIndex(Row) && !View.Rows[Row].bSold && !View.Rows[Row].Pitch.IsEmpty()
			? BS_SAY("« %s »", BSLangue::Tr(View.Rows[Row].Pitch)) : BS_TR("« Prends ton temps, la vague t'attend. »");
		C.Paragraph(StallEdge, 150.f, FMath::Min(Room, 470.f), Patter, BSMenuDraw::Body(22.f, BSMenuTint::Soft), 30.f, 4);
		const float Right = Width - StallEdge;
		C.Text(Right, 104.f, BSMenuFormat::GroupDigits(View.Gold), BSMenuDraw::Number(56.f, BSMenuTint::GoldLight).Aligned(EBSMenuAlign::Right));
		C.Text(Right, 142.f, BS_TR("or dans ta bourse"), BSMenuDraw::Body(22.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Right));
	}
	const float ArtTall = ArtFor(C, View.Rows);
	for (int32 I = 0; I < View.Rows.Num() && I < Page.Items.Num(); ++I) { PaintRow(C, Page.Items[I], View.Rows[I], I, ArtTall); }
	const FBSMenuItem& Close = Page.Items.Last();
	BSMenuDraw::Item(C, Close, Page.Focus == Page.Items.Num() - 1, Time);
	const float Left = StatusS - (Time - StatusAt);
	if (!Status.IsEmpty() && Left > 0.f)
	{
		const FBSMenuLayer Fade(C, FMath::Min(Left / 0.4f, 1.f));
		C.Text(Width * 0.5f, 958.f, Status, BSMenuDraw::Strong(24.f, bStatusBad ? BSMenuTint::Ink : BSMenuTint::GoldLight).Aligned(EBSMenuAlign::Center));
	}
	const float X = BSMenuDraw::KeyHintRight(C, Width - StallEdge, 1020.f, View.CloseKey[Env.bPad ? 1 : 0], BS_TR("Reprendre"));
	BSMenuDraw::KeyHintRight(C, X - 36.f, 1020.f, Env.bPad ? TEXT("A") : TEXT("Entrée"), BS_TR("Acheter"));
}
