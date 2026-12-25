#include "UI/Hud/BSRunHudBoard.h"

#include "UI/BSComfort.h"
#include "UI/Hud/BSRunHudStats.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuPause.h"

namespace BSRunHudBoardDetail
{
	constexpr FBSMenuColor Ink{0.027f, 0.035f, 0.051f, 1.f};
	constexpr FBSMenuColor BoardWhite{1.f, 1.f, 1.f, 1.f};
	constexpr float IconSide = 24.f;
	constexpr float ItemSide = 44.f;
	constexpr int32 MaxItems = 7;
	constexpr float FeedRow = 66.f;

	float FeedTextW(float ScreenW) { return FMath::Clamp(ScreenW * 0.25f - 68.f, 260.f, 430.f); }

	/** Barre d'un ennemi, dessinée au-dessus du point donné. */
	FBSMenuRect FoeBar(const FBSRunHudFoe& F)
	{
		const float K = FMath::Clamp(F.Near, 0.45f, 1.f);
		const float W = F.bElite ? 132.f * FMath::Max(K, 0.7f) : FMath::Max(96.f * K, 80.f);
		const float H = F.bElite ? 9.f : FMath::Max(8.f * K, 7.f);
		return FBSMenuRect{F.X - W * 0.5f, F.Y - H, W, H};
	}
	/** Vie au-dessus de 60 % : le vert de la fiche et de la pause. */
	constexpr FBSMenuColor Fit60{0.62f, 0.86f, 0.58f, 1.f};

	/** Texte clair sur le décor : une plaque d'encre qui s'efface sur les bords, sans cadre. */
	void Plate(IBSMenuCanvas& C, const FBSMenuRect& R, float A)
	{
		C.Gradient(R, true, {{0.f, Ink.WithA(0.72f * A)}, {0.7f, Ink.WithA(0.5f * A)}, {1.f, Ink.WithA(0.f)}});
	}

	/** Image contenue dans R, proportions gardées. */
	void Fit(IBSMenuCanvas& C, const FString& Path, const FBSMenuRect& R, float A)
	{
		const FBSMenuPoint Size = C.ImageSize(Path);
		if (Size.X <= 0.f || Size.Y <= 0.f) { return; }
		const float K = FMath::Min(R.W / Size.X, R.H / Size.Y);
		C.Image(Path, {R.X + (R.W - Size.X * K) * 0.5f, R.Y + (R.H - Size.Y * K) * 0.5f, Size.X * K, Size.Y * K}, {0.f, 0.f, 1.f, 1.f}, BoardWhite.WithA(A));
	}

	/** Emblème dans sa case : fond d'encre, filet et trait bas à la couleur de la rareté. */
	void Emblem(IBSMenuCanvas& C, const FBSRunHudItem& Item, const FBSMenuRect& R)
	{
		const FBSMenuColor Tint = BSMenuRarity::Color(Item.Rarity);
		C.Box(R.Grow(2.f), Ink.WithA(0.8f));
		Fit(C, Item.Emblem, R, Item.IsAsh() ? 0.3f : 1.f);
		C.Frame(R, 1.f, Tint.WithA(0.45f));
		C.Box({R.X, R.Bottom() - 3.f, R.W, 3.f}, Tint);
	}

	/** Un effet entier qui tient sur une ligne : la phrase, sinon son premier gain chiffré ; vide si rien ne tient. */
	FString Brief(const IBSMenuCanvas& C, const FString& Text, const FBSMenuTextStyle& Style, float W)
	{
		if (C.TextWidth(Text, Style) <= W) { return Text; }
		const TCHAR* P = *Text;
		int32 From = 0;
		for (int32 I = 0; I <= Text.Len(); ++I)
		{
			const bool bEnd = I == Text.Len();
			const bool bStop = !bEnd && P[I] == '.' && (I + 1 == Text.Len() || P[I + 1] == ' ');
			const bool bComma = !bEnd && P[I] == ',' && P[I + 1] == ' ' && P[From] == '+';
			if (!bEnd && !bStop && !bComma) { continue; }
			const FString Part = Text.Mid(From, I - From);
			if (!Part.IsEmpty() && C.TextWidth(Part, Style) <= W) { return Part; }
			From = I + 2;
			if (From >= Text.Len()) { break; }
		}
		return FString();
	}

	/** 1 au début, 0 après S secondes, en douceur. */
	float Fall(float Age, float S)
	{
		const float T = FMath::Clamp(1.f - Age / FMath::Max(S, 0.01f), 0.f, 1.f);
		return T * T;
	}

	float InOut(float Age, float InS, float Life, float OutS)
	{
		return FMath::Clamp(Age / InS, 0.f, 1.f) * FMath::Clamp((Life - Age) / OutS, 0.f, 1.f);
	}
}

void FBSRunHudBoard::Configure(const FBSRunHudTuning& InTuning, const FBSMenuTexts& InTexts)
{
	Tuning = InTuning;
	Texts = InTexts;
}

void FBSRunHudBoard::Restart()
{
	bStarted = false;
	SinceLevel = SinceOffers = OverflowAge = 100.f;
	ItemsHold = 0.f;
	ItemsAlpha = 1.f;
	Clock = 0.f;
	Feed.Reset();
	Counters.Reset();
	ItemCounts.Reset();
	Trails.Reset();
}

void FBSRunHudBoard::Update(const FBSRunHudView& InView, float Dt)
{
	const float Target = static_cast<float>(FMath::Max(InView.Level, 1)) + FMath::Clamp(InView.XpShare, 0.f, 0.999f);
	if (!bStarted || Target < Shown - 0.0005f)
	{
		// Début de partie, reprise ou niveau remis à zéro : aucune fausse montée de niveau
		Shown = Target;
	}
	else if (Target > Shown)
	{
		// Rattrapage vif, qui franchit chaque niveau sans en sauter le remplissage
		const int32 Before = ShownLevel();
		Shown = FMath::Min(Shown + FMath::Max((Target - Shown) * 7.f, 0.35f) * Dt, Target);
		if (ShownLevel() > Before) { SinceLevel = 0.f; }
	}
	Clock += Dt;
	SinceLevel += Dt;
	OverflowAge += Dt;
	KeysLeft = FMath::Max(KeysLeft - Dt, 0.f);
	SinceOffers = bStarted && InView.Offers > View.Offers ? 0.f : SinceOffers + Dt;

	const auto Track = [this, Dt](TArray<FCounter>& Known, const FString& Id, int32 Count, bool bFromZero)
	{
		for (FCounter& K : Known)
		{
			if (K.Id == Id)
			{
				K.Since = Count > K.Count ? 0.f : K.Since + Dt;
				K.Count = Count;
				return;
			}
		}
		FCounter K;
		K.Id = Id;
		K.Count = Count;
		K.Since = bStarted && bFromZero ? 0.f : 100.f;
		Known.Add(K);
	};
	for (const FBSRunHudResource& R : InView.Resources) { Track(Counters, R.Id, R.Count, true); }
	// Signée ou consommée, la dette bat : ce compte ne fait que monter
	if (InView.Debts > 0) { Track(Counters, TEXT("dette"), 2 * InView.Debts - InView.DebtsLeft, true); }
	for (const FBSRunHudItem& I : InView.Items) { Track(ItemCounts, I.Id, I.Count, true); }
	// En combat, la rangée d'objets laisse la place ; un gain ou le calme la ramène
	bool bGained = false;
	for (const FCounter& K : ItemCounts) { bGained = bGained || K.Since <= 0.f; }
	ItemsHold = bGained || !InView.bFight ? Tuning.ItemsHoldS : ItemsHold - Dt;
	const float Fade = Dt / FMath::Max(Tuning.ItemsFadeS, 0.01f);
	ItemsAlpha = FMath::Clamp(ItemsAlpha + (ItemsHold > 0.f ? Fade : -Fade), 0.f, 1.f);

	for (int32 I = Feed.Num() - 1; I >= 0; --I)
	{
		Feed[I].Age += Dt;
		if (Feed[I].Age >= Tuning.FeedLifeS) { Feed.RemoveAt(I); }
	}

	// Traînées des ennemis : la perte reste blanche un court instant, puis rejoint la vie
	for (FTrail& T : Trails) { T.bSeen = false; }
	for (const FBSRunHudFoe& F : InView.Foes)
	{
		FTrail* Mine = nullptr;
		for (FTrail& T : Trails)
		{
			if (T.Key == F.Key) { Mine = &T; }
		}
		if (!Mine)
		{
			FTrail New;
			New.Key = F.Key;
			New.Shown = F.bElite ? F.Health : 1.f;
			New.Last = New.Shown;
			New.Hold = 0.12f;
			Trails.Add(New);
			Mine = &Trails.Last();
		}
		Mine->bSeen = true;
		Mine->Since = F.Health < Mine->Last - 0.0005f ? 0.f : Mine->Since + Dt;
		if (Mine->Since <= 0.f) { Mine->Hold = 0.12f; }
		Mine->Last = F.Health;
		Mine->Hold -= Dt;
		if (Mine->Hold <= 0.f) { Mine->Shown -= FMath::Max((Mine->Shown - F.Health) * 9.f, 0.25f) * Dt; }
		Mine->Shown = FMath::Max(Mine->Shown, F.Health);
		// Une barre posée sur le héros s'efface presque : il se lit d'abord
		FBSMenuRect Bar = BSRunHudBoardDetail::FoeBar(F);
		if (F.bElite && !F.Title.IsEmpty())
		{
			// Ses affixes, écrits au-dessus, débordent souvent de la barre
			const float Tw = FMath::Max(11.f * static_cast<float>(F.Title.Len()) + 20.f, Bar.W);
			Bar = FBSMenuRect{F.X - Tw * 0.5f, Bar.Y - 27.f, Tw, Bar.H + 27.f};
		}
		const FBSMenuRect Me = InView.Hero.Grow(Tuning.HeroMarginPx);
		const bool bOver = InView.Hero.W > 0.f && Bar.X < Me.Right() && Bar.Right() > Me.X && Bar.Y < Me.Bottom() && Bar.Bottom() > Me.Y;
		Mine->Veil = bOver ? FMath::Max(Mine->Veil - Tuning.FoeFadePerS * Dt, Tuning.FoeFaded) : FMath::Min(Mine->Veil + Tuning.FoeFadePerS * Dt, 1.f);
	}
	for (int32 I = Trails.Num() - 1; I >= 0; --I)
	{
		if (!Trails[I].bSeen) { Trails.RemoveAt(I); }
	}
	View = InView;
	bStarted = true;
}

void FBSRunHudBoard::ShowKeys(float S, float FadeS, float Top)
{
	KeysLeft = S + FadeS;
	KeysFadeS = FadeS;
	KeysTop = Top;
}

void FBSRunHudBoard::PushItem(const FBSRunHudItem& Item)
{
	FFeed New;
	New.Item = Item;
	Feed.Insert(New, 0);
	while (Feed.Num() > Tuning.FeedMax) { Feed.RemoveAt(Feed.Num() - 1); }
}

void FBSRunHudBoard::PushOverflow(int32 Xp)
{
	// Plusieurs débordements d'affilée se cumulent en une ligne
	OverflowXp = OverflowAge < Tuning.OverflowS ? OverflowXp + Xp : Xp;
	OverflowAge = 0.f;
}

float FBSRunHudBoard::FoeVeil(uint32 Key) const
{
	for (const FTrail& T : Trails)
	{
		if (T.Key == Key) { return T.Veil; }
	}
	return 1.f;
}

float FBSRunHudBoard::SinceCount(const FString& Id) const
{
	for (const FCounter& K : Counters)
	{
		if (K.Id == Id) { return K.Since; }
	}
	return 100.f;
}

float FBSRunHudBoard::ShownShare() const
{
	// Un niveau, une ressource ou un objet de plus se voit toujours, même au calme
	float Since = FMath::Min(SinceLevel, OverflowAge);
	for (const FCounter& K : Counters) { Since = FMath::Min(Since, K.Since); }
	for (const FCounter& K : ItemCounts) { Since = FMath::Min(Since, K.Since); }
	return FMath::Max(Calm, FMath::Clamp(Tuning.ItemsHoldS - Since, 0.f, 1.f)) * Still;
}

// --- Dessin ---------------------------------------------------------------------------------------------------------

void FBSRunHudBoard::Paint(IBSMenuCanvas& C, float Alpha, float Zoom) const
{
	if (!bStarted || Alpha <= 0.005f) { return; }
	const float K = FMath::Max(Zoom, 0.1f);
	const FBSMenuLayer Fade(C, Alpha);
	if (!View.bQuiet)
	{
		// Le bas gauche grandit depuis le coin, comme la vie
		FBSRunHudZoom Low(C, K, 0.f, IBSMenuCanvas::Height * (1.f - K));
		PaintProgress(Low);
		PaintItems(Low);
		PaintFeed(Low);
	}
	FBSRunHudZoom High(C, K, 0.f, 0.f);
	const float Under = PaintAllies(High);
	PaintKeys(High, FMath::Max(Under, KeysTop));
}

void FBSRunHudBoard::PaintProgress(IBSMenuCanvas& C) const
{
	using namespace BSRunHudBoardDetail;
	const float X = Tuning.Left;
	const float Y = Tuning.BarTop + 33.f;
	const float Flash = Fall(SinceLevel, View.bPhotosensitive ? 0.3f : 0.7f);
	const FBSMenuLayer Quiet(C, ShownShare());
	Plate(C, {X - 14.f, Y + 6.f, Tuning.BarW + 260.f, 40.f}, 1.f);
	// XP : trait d'acier sous la vie, tranche claire au bout ; tout le trait s'allume au passage d'un niveau
	const FBSMenuRect Bar{X, Y, Tuning.BarW, 6.f};
	C.Box(Bar.Grow(2.f), Ink.WithA(0.82f));
	const float W = Bar.W * ShownXp();
	if (W > 0.5f) { C.Box({Bar.X, Bar.Y, W, Bar.H}, BSMenuTint::Steel); }
	if (W > 3.f) { C.Box({Bar.X + W - 3.f, Bar.Y - 1.f, 3.f, Bar.H + 2.f}, BSMenuTint::SteelLight); }
	if (Flash > 0.f)
	{
		C.Box(Bar, BoardWhite.WithA(Flash * (View.bPhotosensitive ? 0.4f : 0.9f)));
		if (!View.bPhotosensitive) { C.Glow(Bar, 16.f, BSMenuTint::Steel.WithA(0.5f * Flash)); }
	}
	const float Base = Y + 34.f;
	FBSMenuTextStyle Rank = BSMenuDraw::Strong(22.f, BSMenuTint::Ink);
	Rank.Shadow = 2.f;
	const FString Level = FString(TEXT("Niveau ")) + FString::FromInt(ShownLevel());
	C.Text(X, Base, Level, Rank, View.bReduceMotion ? 1.f : 1.f + 0.25f * Flash);
	float At = X + C.TextWidth(Level, Rank) + 30.f;
	for (const FBSRunHudResource& R : View.Resources)
	{
		const float Pulse = Fall(SinceCount(R.Id), 0.35f);
		const float Side = IconSide * (View.bReduceMotion ? 1.f : 1.f + 0.3f * Pulse);
		Fit(C, R.Icon, {At + (IconSide - Side) * 0.5f, Base - 7.f - Side * 0.5f, Side, Side}, 1.f);
		At += IconSide + 7.f;
		FBSMenuTextStyle Count = BSMenuDraw::Number(20.f, Pulse > 0.01f ? BoardWhite : BSMenuTint::Ink);
		Count.Shadow = 2.f;
		const FString Text = BSMenuFormat::GroupDigits(R.Count);
		C.Text(At, Base, Text, Count);
		At += C.TextWidth(Text, Count) + 20.f;
	}
	if (View.Debts > 0)
	{
		// Dette de la Faille : le nombre de coups mortels encore effacés ; soldée, le sceau s'éteint et reste à sa place
		const float Pulse = Fall(SinceCount(TEXT("dette")), 0.8f);
		const bool bLive = View.DebtsLeft > 0;
		const float Side = IconSide * (View.bReduceMotion ? 1.15f : 1.15f + 0.5f * Pulse);
		Fit(C, TEXT("../../unreal/BestSlayer/Data/forge/dette.png"), {At + (IconSide - Side) * 0.5f, Base - 7.f - Side * 0.5f, Side, Side}, bLive ? 1.f : FMath::Max(0.35f, Pulse));
		At += IconSide + 9.f;
		FBSMenuTextStyle Count = bLive ? BSMenuDraw::Number(20.f, Pulse > 0.01f ? BoardWhite : BSMenuTint::Ink) : BSMenuDraw::Body(18.f, BSMenuTint::Dim);
		Count.Shadow = 2.f;
		const FString Text = bLive ? FString::FromInt(View.DebtsLeft) : FString(TEXT("soldée"));
		C.Text(At, Base, Text, Count);
		At += C.TextWidth(Text, Count) + 20.f;
	}
	if (OverflowAge < Tuning.OverflowS)
	{
		// À côté de ce qu'il change : l'XP et les ressources, jamais dans la pile des objets
		const FBSMenuLayer L(C, InOut(OverflowAge, 0.15f, Tuning.OverflowS, 0.4f));
		FBSMenuTextStyle Say = BSMenuDraw::Strong(20.f, BSMenuTint::Ink);
		Say.Shadow = 2.f;
		const FString Line = FString(TEXT("Plein : +")) + FString::FromInt(OverflowXp) + FString(TEXT(" XP"));
		C.Box({At, Base - 23.f, C.TextWidth(Line, Say) + 20.f, 33.f}, Ink.WithA(0.82f)); // lisible aussi sur un sol clair
		C.Text(At + 10.f, Base, Line, Say);
	}
}

void FBSRunHudBoard::PaintItems(IBSMenuCanvas& C) const
{
	using namespace BSRunHudBoardDetail;
	const float X0 = Tuning.Left; // la place laissée par la vie, partie près du héros
	const float Y = Tuning.BarTop + 13.f - ItemSide * 0.5f;
	float X = X0;
	// Le repère des offres reste à sa place, avec ou sans la rangée : l'œil sait où le trouver
	PaintOffer(C, X0, Y - 24.f);
	if (ItemsAlpha <= 0.005f) { return; }
	const FBSMenuLayer Row(C, ItemsAlpha * ShownShare());
	const int32 Places = FMath::Clamp(FMath::FloorToInt((C.Width() * 0.5f - Tuning.HeroHalfW - X0 + 8.f) / (ItemSide + 8.f)), 1, MaxItems);
	const int32 Shown7 = View.Items.Num() > Places ? Places - 1 : View.Items.Num();
	// Les plus rares d'abord (l'appelant trie) : ce sont eux qui décident de la façon de jouer
	for (int32 I = 0; I < Shown7; ++I)
	{
		const FBSRunHudItem& Item = View.Items[I];
		float Pop = 0.f;
		for (const FCounter& K : ItemCounts)
		{
			if (K.Id == Item.Id) { Pop = Fall(K.Since, 0.45f); }
		}
		const FBSMenuRect R{X, Y, ItemSide, ItemSide};
		Emblem(C, Item, View.bReduceMotion ? R : R.Grow(6.f * Pop));
		if (Pop > 0.01f) { C.Box(R, BoardWhite.WithA(0.5f * Pop * (View.bPhotosensitive ? 0.3f : 1.f))); }
		if (Item.Count > 1)
		{
			const FString N = FString(TEXT("×")) + FString::FromInt(Item.Count);
			const FBSMenuTextStyle S = BSMenuDraw::Number(20.f, BSMenuTint::Ink).Aligned(EBSMenuAlign::Right);
			const float W = C.TextWidth(N, S);
			C.Box({R.Right() - W - 6.f, R.Y, W + 6.f, 20.f}, Ink.WithA(0.88f));
			C.Text(R.Right() - 3.f, R.Y + 16.f, N, S);
		}
		X += ItemSide + 8.f;
	}
	if (View.Items.Num() > Shown7)
	{
		const FBSMenuRect R{X, Y, ItemSide, ItemSide};
		C.Box(R, Ink.WithA(0.8f));
		C.Frame(R, 1.f, BSMenuTint::Steel.WithA(0.35f));
		C.Text(X + ItemSide * 0.5f, Y + 29.f, FString(TEXT("+")) + FString::FromInt(View.Items.Num() - Shown7), BSMenuDraw::Number(20.f).Aligned(EBSMenuAlign::Center));
	}
}

void FBSRunHudBoard::PaintOffer(IBSMenuCanvas& C, float X, float Base) const
{
	using namespace BSRunHudBoardDetail;
	if (View.Offers <= 0) { return; }
	const FBSMenuLayer Aside(C, Still);
	const bool bInsist = View.Offers >= Tuning.InsistFrom;
	// Beaucoup d'offres oubliées : un rappel toutes les dix secondes ; sans battement en mode photosensible
	const float Cycle = FMath::Fmod(Clock, FMath::Max(Tuning.InsistEveryS, 1.f));
	const float Call = FMath::Max(Fall(SinceOffers, 0.8f), bInsist ? Fall(Cycle, 0.8f) : 0.f) * (View.bPhotosensitive ? 0.35f : 1.f);
	const FString Label = FString(View.Offers > 1 ? TEXT("OFFRES ×") : TEXT("OFFRE ×")) + FString::FromInt(View.Offers);
	FBSMenuTextStyle Style = BSMenuDraw::Strong(bInsist ? 24.f : 21.f, BSMenuTint::GoldLight);
	Style.Shadow = 2.f;
	const float KeyW = View.OfferKey.IsEmpty() ? 0.f : BSMenuDraw::KeyWidth(C, View.OfferKey) + 14.f;
	const float W = 26.f + C.TextWidth(Label, Style) + KeyW + 16.f;
	const FBSMenuRect R{X - 10.f, Base - 27.f, W + 10.f, 38.f};
	C.Box(R, Ink.WithA(0.82f));
	C.Box({R.X, R.Y, 3.f, R.H}, BSMenuTint::Gold);
	if (Call > 0.01f)
	{
		C.Glow(R, 22.f, BSMenuTint::Gold.WithA(0.45f * Call));
		C.Box(R, BSMenuTint::GoldLight.WithA(0.28f * Call));
	}
	if (View.BossOffers > 0)
	{
		// Une étoile à la place des cartes : une récompense de boss attend parmi elles
		const float Cx = X + 11.f;
		const float Cy = Base - 8.f;
		C.Poly({FBSMenuPoint{Cx, Cy - 13.f}, FBSMenuPoint{Cx + 4.f, Cy}, FBSMenuPoint{Cx, Cy + 13.f}, FBSMenuPoint{Cx - 4.f, Cy}}, BSMenuTint::GoldLight);
		C.Poly({FBSMenuPoint{Cx - 11.f, Cy}, FBSMenuPoint{Cx, Cy - 4.f}, FBSMenuPoint{Cx + 11.f, Cy}, FBSMenuPoint{Cx, Cy + 4.f}}, BSMenuTint::GoldLight);
	}
	else
	{
		// Deux cartes qui se chevauchent : l'offre se reconnaît sans lire
		C.Frame({X + 3.f, Base - 17.f, 11.f, 16.f}, 1.5f, BSMenuTint::Gold);
		C.Box({X + 8.f, Base - 14.f, 11.f, 16.f}, BSMenuTint::GoldLight);
	}
	// Ce qu'il faut savoir avant de les ouvrir, sur une ligne au-dessus
	FString More = View.BossOffers > 0 ? FString(TEXT("dont ")) + FString::FromInt(View.BossOffers) + FString(TEXT(" de boss")) : FString();
	if (View.Rerolls >= 0)
	{
		const FString Left = View.Rerolls == 0 ? FString(TEXT("aucune relance")) : FString::FromInt(View.Rerolls) + FString(View.Rerolls > 1 ? TEXT(" relances") : TEXT(" relance"));
		More = More.IsEmpty() ? Left : More + FString(TEXT("  ·  ")) + Left;
	}
	if (!More.IsEmpty())
	{
		FBSMenuTextStyle Small = BSMenuDraw::Strong(20.f, BSMenuTint::Ink);
		Small.Shadow = 2.f;
		C.Box({R.X, R.Y - 28.f, C.TextWidth(More, Small) + 24.f, 26.f}, Ink.WithA(0.72f));
		C.Text(R.X + 12.f, R.Y - 9.f, More, Small);
	}
	C.Text(X + 28.f, Base, Label, Style);
	if (KeyW > 0.f) { BSMenuDraw::Key(C, X + 28.f + C.TextWidth(Label, Style) + 12.f, Base - 0.5f, View.OfferKey); }
}

FBSMenuRect FBSRunHudBoard::FeedBox(float ScreenW, float Zoom) const
{
	using namespace BSRunHudBoardDetail;
	const int32 Lines = View.bQuiet ? 0 : (View.bFight ? FMath::Min(Feed.Num(), 1) : Feed.Num());
	if (Lines == 0) { return FBSMenuRect{}; }
	const float K = FMath::Max(Zoom, 0.1f);
	const float Low = IBSMenuCanvas::Height * (1.f - K);
	const float Tall = FeedRow * static_cast<float>(Lines);
	return FBSMenuRect{(Tuning.Left - 4.f) * K, Low + (Tuning.BarTop - 224.f - Tall) * K, (FeedTextW(ScreenW / K) + 90.f) * K, Tall * K};
}

void FBSRunHudBoard::PaintFeed(IBSMenuCanvas& C) const
{
	using namespace BSRunHudBoardDetail;
	// Au-dessus des messages de la partie : le plus récent en bas, les anciens montent
	float Bottom = Tuning.BarTop - 224.f;
	// Jamais jusqu'au héros : un quart de l'écran, un seul effet court ; la fiche dit tout
	const float TextW = FeedTextW(C.Width());
	// En plein combat, le dernier gain seul
	for (int32 I = 0; I < Feed.Num() && (I < 1 || !View.bFight); ++I)
	{
		const FFeed& F = Feed[I];
		const FString Effect = Brief(C, F.Item.Description, BSMenuDraw::Body(20.f), TextW);
		const float RowH = FeedRow;
		const float In = BSMenuDraw::Ease(F.Age, 0.f, 0.22f);
		const FBSMenuLayer L(C, InOut(F.Age, 0.12f, Tuning.FeedLifeS, Tuning.FeedFadeS), View.bReduceMotion ? 0.f : -36.f * (1.f - In));
		const float Y = Bottom - RowH;
		Bottom = Y;
		const FBSMenuColor Tint = BSMenuRarity::Color(F.Item.Rarity);
		Plate(C, {Tuning.Left - 4.f, Y, TextW + 90.f, RowH - 8.f}, 1.15f);
		C.Box({Tuning.Left - 4.f, Y, 3.f, RowH - 8.f}, Tint);
		Emblem(C, F.Item, {Tuning.Left + 5.f, Y + 5.f, 48.f, 48.f});
		const float X = Tuning.Left + 68.f;
		FString Name = F.Item.Name;
		if (F.Item.Count > 1) { Name = Name + FString(TEXT("  ×")) + FString::FromInt(F.Item.Count); }
		C.TextFit(X, Y + (Effect.IsEmpty() ? 35.f : 23.f), TextW, Name, BSMenuDraw::Strong(20.f, Tint));
		if (!Effect.IsEmpty()) { C.Text(X, Y + 47.f, Effect, BSMenuDraw::Body(20.f, BSMenuTint::Ink.WithA(0.9f))); }
	}
}

void FBSRunHudBoard::PaintKeys(IBSMenuCanvas& C, float Y) const
{
	using namespace BSRunHudBoardDetail;
	const float A = KeysShown();
	if (A <= 0.005f || View.Keys.Num() == 0) { return; }
	const FBSMenuLayer Fade(C, A);
	constexpr float Row = 34.f;
	const FBSMenuTextStyle Say = BSMenuDraw::Body(20.f, BSMenuTint::Ink);
	const auto Wide = [&C](const FBSRunHudKeyRow& K)
	{
		float W = 0.f;
		for (const FString& Name : K.Keys) { W += BSMenuDraw::KeyWidth(C, Name) + 6.f; }
		return W;
	};
	float KeysW = 0.f;
	float LabelW = 0.f;
	for (const FBSRunHudKeyRow& K : View.Keys)
	{
		KeysW = FMath::Max(KeysW, Wide(K));
		LabelW = FMath::Max(LabelW, C.TextWidth(K.Label, Say));
	}
	const FBSMenuRect R{Tuning.Left - 14.f, Y, KeysW + LabelW + 46.f, Row * static_cast<float>(View.Keys.Num()) + 20.f};
	C.Box(R, Ink.WithA(0.72f));
	C.Box({R.X, R.Y, 3.f, R.H}, BSMenuTint::Steel.WithA(0.7f));
	for (int32 I = 0; I < View.Keys.Num(); ++I)
	{
		// Touches calées à droite, gestes à gauche d'une même colonne : l'œil descend tout droit
		const float Base = R.Y + 33.f + Row * static_cast<float>(I);
		float X = Tuning.Left + 4.f + KeysW - Wide(View.Keys[I]);
		for (const FString& Name : View.Keys[I].Keys)
		{
			BSMenuDraw::Key(C, X, Base, Name);
			X += BSMenuDraw::KeyWidth(C, Name) + 6.f;
		}
		C.Text(Tuning.Left + KeysW + 14.f, Base, View.Keys[I].Label, Say);
	}
}

float FBSRunHudBoard::PaintAllies(IBSMenuCanvas& C) const
{
	using namespace BSRunHudBoardDetail;
	const float X = Tuning.Left;
	float Y = 40.f;
	for (const FBSRunHudAlly& A : View.Allies)
	{
		const bool bUp = A.State == EBSRunHudAlly::Up;
		const float Dim = bUp ? 1.f : 0.5f;
		const FBSMenuRect Face{X, Y, 52.f, 52.f};
		Plate(C, {X - 6.f, Y - 6.f, 330.f, 64.f}, 1.f);
		C.Box(Face, A.Ground);
		C.Image(A.Art, Face, A.FaceUv, FBSMenuColor{Dim, Dim, Dim, 1.f});
		C.Box({Face.X - 6.f, Face.Y, 4.f, Face.H}, A.Color);
		C.Frame(Face, 1.f, A.Color.WithA(0.7f));
		const float Tx = Face.Right() + 14.f;
		C.TextFit(Tx, Y + 18.f, 170.f, A.Name.IsEmpty() ? BSRunHudFormat::Named(Texts.Get(TEXT("hud.ally.name")), {FString(TEXT("slot")), FString::FromInt(A.Slot), FString(TEXT("hero")), A.Hero}) : A.Name, BSMenuDraw::Strong(20.f, A.Color));
		const float Rx = Tx + 236.f;
		if (A.State != EBSRunHudAlly::Away)
		{
			C.Text(Rx, Y + 18.f, BSRunHudFormat::Named(Texts.Get(TEXT("hud.ally.level")), {FString(TEXT("level")), FString::FromInt(A.Level)}), BSMenuDraw::Body(20.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Right));
		}
		const FBSMenuRect Bar{Tx, Y + 27.f, 236.f, 7.f};
		if (bUp)
		{
			C.Box(Bar.Grow(1.5f), Ink.WithA(0.85f));
			C.Frame(Bar.Grow(2.f), 1.f, BoardWhite.WithA(0.22f));
			// Vie basse d'un ami : la barre passe au rouge (même règle que le héros), sans autre signal qui détournerait du combat
			C.Box({Bar.X, Bar.Y, Bar.W * FMath::Clamp(A.Health, 0.f, 1.f), Bar.H}, A.Health < 0.3f ? BSMenuTint::Red : (A.Health <= 0.6f ? BSMenuTint::Ink : Fit60));
			if (A.Offers > 0)
			{
				// Les deux cartes du repère « Offres »
				C.Frame({Tx, Y + 41.f, 8.f, 12.f}, 1.f, BSMenuTint::Gold);
				C.Box({Tx + 4.f, Y + 43.f, 8.f, 12.f}, BSMenuTint::GoldLight);
				C.Text(Tx + 18.f, Y + 54.f, FString(TEXT("×")) + FString::FromInt(A.Offers), BSMenuDraw::Number(20.f, BSMenuTint::GoldLight));
			}
		}
		else if (A.State == EBSRunHudAlly::Reviving)
		{
			C.Box(Bar.Grow(1.5f), Ink.WithA(0.85f));
			C.Box({Bar.X, Bar.Y, Bar.W * FMath::Clamp(A.Revive, 0.f, 1.f), Bar.H}, A.Color);
			C.Text(Tx, Y + 53.f, BSRunHudFormat::Named(Texts.Get(TEXT("hud.ally.reviving")), {FString(TEXT("percent")), FString::FromInt(FMath::RoundToInt(A.Revive * 100.f))}), BSMenuDraw::Body(20.f, BSMenuTint::Ink));
		}
		else
		{
			FString Line = Texts.Get(TEXT("hud.ally.absent"));
			if (A.State == EBSRunHudAlly::Down)
			{
				Line = A.Seconds > 0.f ? BSRunHudFormat::Named(Texts.Get(TEXT("hud.ally.down")), {FString(TEXT("seconds")), FString::FromInt(FMath::CeilToInt(A.Seconds))}) : Texts.Get(TEXT("hud.ally.revive_only"));
			}
			C.Text(Tx, Y + 45.f, Line, BSMenuDraw::Strong(20.f, A.State == EBSRunHudAlly::Down ? BSMenuTint::Red : BSMenuTint::Dim));
		}
		Y += 74.f;
	}
	return Y;
}

void FBSRunHudBoard::PaintFoes(IBSMenuCanvas& C, float Alpha) const
{
	using namespace BSRunHudBoardDetail;
	if (Alpha <= 0.005f) { return; }
	const FBSMenuLayer L(C, Alpha);
	// Deux passes : les Élites restent au-dessus de la foule
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FBSRunHudFoe& F : View.Foes)
		{
			if (F.bElite != (Pass == 1)) { continue; }
			const FTrail* Mine = nullptr;
			for (const FTrail& T : Trails)
			{
				if (T.Key == F.Key) { Mine = &T; }
			}
			const FBSMenuRect R = FoeBar(F);
			const FBSMenuLayer Clear(C, Mine ? Mine->Veil : 1.f); // presque effacée quand elle couvre le héros
			C.Box(R.Grow(4.f), Ink.WithA(0.55f)); // détachée d'un décor orangé ou d'un sol clair
			C.Box(R.Grow(2.f), Ink.WithA(0.92f));
			if (!F.bElite) { C.Frame(R.Grow(2.f), 1.f, BoardWhite.WithA(0.24f)); } // la part perdue se voit aussi dans le noir
			if (Mine && Mine->Shown > F.Health + 0.002f) { C.Box({R.X, R.Y, R.W * FMath::Clamp(Mine->Shown, 0.f, 1.f), R.H}, BoardWhite); }
			const FBSMenuColor Fill = F.bElite ? F.Tint : BSMenuTint::Red;
			C.Box({R.X, R.Y, R.W * FMath::Clamp(F.Health, 0.f, 1.f), R.H}, Fill);
			C.Box({R.X, R.Y, R.W * FMath::Clamp(F.Health, 0.f, 1.f), FMath::Max(R.H * 0.3f, 1.5f)}, BoardWhite.WithA(0.28f));
			if (Mine && Mine->Since < 0.12f) { C.Box(R, BoardWhite.WithA(View.bPhotosensitive ? 0.2f : 0.55f * (1.f - Mine->Since / 0.12f))); }
			if (F.bElite)
			{
				C.Frame(R.Grow(3.f), 1.f, F.Tint.WithA(0.8f));
				FBSMenuTextStyle Name = BSMenuDraw::Strong(BSComfort::Grown(20.f), F.Tint).Aligned(EBSMenuAlign::Center);
				Name.Shadow = 2.f;
				const float Tw = C.TextWidth(F.Title, Name) + 20.f;
				C.Gradient({F.X - Tw * 0.5f, R.Y - 7.f - Name.Px, Tw, Name.Px + 3.f}, true, {{0.f, Ink.WithA(0.f)}, {0.15f, Ink.WithA(0.8f)}, {0.85f, Ink.WithA(0.8f)}, {1.f, Ink.WithA(0.f)}});
				C.Text(F.X, R.Y - 9.f, F.Title, Name);
			}
		}
	}
}
