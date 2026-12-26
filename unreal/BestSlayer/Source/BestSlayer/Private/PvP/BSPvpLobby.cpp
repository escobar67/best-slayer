#include "PvP/BSPvpLobby.h"

#include "UI/BSComfort.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSKeyGlyph.h"

namespace BSPvpLobbyImpl
{
	constexpr FBSMenuColor Ink{0.929f, 0.902f, 0.839f, 1.f};
	constexpr FBSMenuColor White{1.f, 1.f, 1.f, 1.f};
	constexpr FBSMenuColor Black{0.f, 0.f, 0.f, 1.f};
	constexpr FBSMenuColor Night{0.02f, 0.025f, 0.035f, 1.f};
	/** Un étendard par joueur, deux par camp, l'un sous l'autre : haut et bas passent de l'un à l'autre, gauche et droite changent le héros. */
	constexpr float FlagTop = 278.f;
	constexpr float FlagH = 306.f;
	constexpr float FlagStep = 330.f;
	constexpr float FlagHead = 210.f;
	/** Part gagnée par une aide quand le joueur agrandit les textes : elle garde sa marge à droite. */
	float HintGrown(float Px) { return BSComfort::Grown(Px, BSComfort::Get().TextScale) / Px; }
	float FlagW(float W) { return W < 1600.f ? 484.f : 504.f; }
	/** Pastille d'un héros dans la bande de choix. */
	constexpr float FlagFace = 40.f;

	/** Texte espacé comme une gravure ; rend sa largeur. */
	float Engraved(IBSPvpCanvas& C, float X, float Top, const FString& Text, EBSMenuFont Font, float Px, float Gap, const FBSMenuColor& Color, EBSMenuAlign Align = EBSMenuAlign::Left, float AreaW = 0.f)
	{
		C.SetLetterGap(Gap);
		C.Text(X, Top, Text, Font, Px, Color, Align, AreaW);
		const float W = C.DrawnWidth(Text, Font, Px);
		C.SetLetterGap(0.f);
		return W;
	}
	float EngravedWidth(IBSPvpCanvas& C, const FString& Text, EBSMenuFont Font, float Px, float Gap)
	{
		C.SetLetterGap(Gap);
		const float W = C.DrawnWidth(Text, Font, Px);
		C.SetLetterGap(0.f);
		return W;
	}
}

TArray<FString> BSPvpLobbyModel::Options(int32 Slot, const TArray<FString>& Heroes, const TArray<FString>& Playable)
{
	if (Slot == 1) { return Playable.Num() > 0 ? Playable : Heroes; }
	TArray<FString> Out{Random()};
	for (const FString& H : Heroes) { Out.Add(H); }
	return Out;
}

FString BSPvpLobbyModel::Cycle(const FString& Current, int32 Slot, int32 Step, const TArray<FString>& Heroes, const TArray<FString>& Playable)
{
	const TArray<FString> List = Options(Slot, Heroes, Playable);
	const int32 N = List.Num();
	if (N == 0) { return Current; }
	for (int32 I = 0; I < N; ++I) { if (List[I] == Current) { return List[(((I + Step) % N) + N) % N]; } }
	return List[0];
}

FString BSPvpLobbyModel::Join(const TArray<FString>& Choices)
{
	FString Out;
	for (int32 I = 0; I < Choices.Num(); ++I)
	{
		if (I > 0) { Out = Out + TEXT(","); }
		Out = Out + Choices[I];
	}
	return Out;
}

TArray<FString> BSPvpLobbyModel::Read(const FString& Text, const TArray<FString>& Heroes)
{
	TArray<FString> Out;
	int32 From = 0;
	for (int32 I = 0; I <= Text.Len(); ++I)
	{
		if (I < Text.Len() && Text.Mid(I, 1) != TEXT(",")) { continue; }
		const FString Id = Text.Mid(From, I - From);
		From = I + 1;
		if (Id != Random() && !Heroes.Contains(Id)) { return TArray<FString>(); }
		Out.Add(Id);
	}
	return Out.Num() == 4 ? Out : TArray<FString>();
}

bool BSPvpLobbyModel::Hold(TArray<FBSPvpSeat>& Seats, const FString& People, int32 Mine)
{
	TArray<int32> Held;
	for (int32 I = 0; I < People.Len(); ++I)
	{
		const FString One = People.Mid(I, 1);
		if (I % 2 == 1)
		{
			if (One != TEXT(",")) { return false; }
			continue;
		}
		int32 Slot = 0;
		for (int32 N = 1; N <= 4; ++N) { if (One == FString::FromInt(N)) { Slot = N; } }
		if (Slot == 0 || Held.Contains(Slot)) { return false; }
		Held.Add(Slot);
	}
	if (!Held.Contains(Mine)) { return false; }
	for (FBSPvpSeat& Seat : Seats)
	{
		Seat.bLocal = Seat.Slot == Mine;
		Seat.bBot = !Held.Contains(Seat.Slot);
	}
	return true;
}

int32 BSPvpLobbyModel::Pick(int64 Seed, int32 Slot, int32 Count)
{
	// Même mélange que Godot : entiers de 64 bits, produit qui déborde sans erreur
	int64 X = (Seed & 0x7fffffff) * 31 + static_cast<int64>(Slot) * 7919;
	X = static_cast<int64>(static_cast<uint64>(X ^ (X >> 13)) * 1274126177ull);
	X = X ^ (X >> 16);
	const int64 N = FMath::Max(Count, 1);
	return static_cast<int32>(((X % N) + N) % N);
}

TArray<FBSPvpSeat> BSPvpLobbyModel::Resolve(const TArray<FString>& Choices, int64 Seed, const TArray<FString>& Heroes)
{
	TArray<FString> Taken;
	for (const FString& Id : Choices) { if (Id != Random()) { Taken.Add(Id); } }
	TArray<FBSPvpSeat> Out;
	for (int32 Slot = 1; Slot <= 4; ++Slot)
	{
		FBSPvpSeat& Seat = Out.AddDefaulted_GetRef();
		Seat.Slot = Slot;
		Seat.bLocal = Slot == 1;
		Seat.bBot = Slot != 1;
		Seat.HeroId = Choices.IsValidIndex(Slot - 1) ? Choices[Slot - 1] : Random();
		if (Seat.HeroId != Random()) { continue; }
		TArray<FString> Pool;
		for (const FString& H : Heroes) { if (!Taken.Contains(H)) { Pool.Add(H); } }
		if (Pool.Num() == 0) { Pool = Heroes; }
		Seat.HeroId = Pool.Num() > 0 ? Pool[Pick(Seed, Slot, Pool.Num())] : FString();
		Taken.Add(Seat.HeroId);
	}
	return Out;
}

FBSPvpLobbyConfig FBSPvpLobbyConfig::Load(const IBSPvpNumbers& Hud)
{
	FBSPvpLobbyConfig C;
	const FString Root = TEXT("pvp_menus.lobby.");
	const auto F = [&Hud, &Root](const TCHAR* Key, float& InOut) { double V = 0.0; if (Hud.Number(Root + FString(Key), V)) { InOut = static_cast<float>(V); } };
	const auto Tint = [&Hud, &Root](const TCHAR* Key, FBSMenuColor& InOut) { FString V; if (Hud.Text(Root + FString(Key), V)) { InOut = BSPvpDraw::Hex(V, InOut); } };
	F(TEXT("title_px"), C.TitlePx);
	F(TEXT("kicker_px"), C.KickerPx);
	F(TEXT("rule_px"), C.RulePx);
	F(TEXT("who_px"), C.WhoPx);
	F(TEXT("name_px"), C.NamePx);
	F(TEXT("name_small_px"), C.NameSmallPx);
	F(TEXT("role_px"), C.RolePx);
	F(TEXT("label_px"), C.LabelPx);
	F(TEXT("bust_px"), C.BustPx);
	F(TEXT("margin_px"), C.MarginPx);
	F(TEXT("hold_s"), C.HoldS);
	F(TEXT("fuse_w"), C.FuseW);
	F(TEXT("team_px"), C.TeamPx);
	F(TEXT("stage.ignite_s"), C.IgniteS);
	Tint(TEXT("team_colors.mine"), C.Mine);
	Tint(TEXT("team_colors.theirs"), C.Theirs);
	return C;
}

FBSPvpLobby::FBSPvpLobby(const FBSPvpLobbyConfig& InCfg, const FBSMenuTexts& InTexts, const TArray<FBSPvpHeroCard>& InHeroes, const FString& LocalHero,
	int64 InSeed, const TArray<FString>& InChoices)
	: Cfg(InCfg), Texts(&InTexts), Heroes(InHeroes), Choices(InChoices), Seed(InSeed)
{
	for (const FBSPvpHeroCard& H : Heroes)
	{
		Ids.Add(H.Id);
		if (H.bPlayable) { Playable.Add(H.Id); }
	}
	if (Choices.Num() != 4) { Choices = {LocalHero, BSPvpLobbyModel::Random(), BSPvpLobbyModel::Random(), BSPvpLobbyModel::Random()}; }
	if (Playable.Num() > 0 && !Playable.Contains(Choices[0])) { Choices[0] = Playable.Contains(LocalHero) ? LocalHero : Playable[0]; }
}

const FBSPvpHeroCard* FBSPvpLobby::CardOf(const FString& Id) const
{
	for (const FBSPvpHeroCard& H : Heroes) { if (H.Id == Id) { return &H; } }
	return nullptr;
}

TArray<FBSPvpSeat> FBSPvpLobby::Seats() const { return BSPvpLobbyModel::Resolve(Choices, Seed, Ids); }

TArray<FString> FBSPvpLobby::TakeSounds()
{
	const TArray<FString> Out = Sounds;
	Sounds.Reset();
	return Out;
}

void FBSPvpLobby::Cycle(int32 Slot, int32 Step)
{
	if (bIgniting || Slot < 1 || Slot > 4) { return; }
	Choices[Slot - 1] = BSPvpLobbyModel::Cycle(Choices[Slot - 1], Slot, Step, Ids, Playable);
	Sounds.Add(TEXT("pvp_lobby_swap"));
}

void FBSPvpLobby::MoveFocus(int32 Step)
{
	if (bIgniting || bHolding) { return; }
	// « Lancer » et « Retour » sont côte à côte : un seul cran dans le parcours vertical
	const int32 At = FMath::Min(Focus, static_cast<int32>(FocusLaunch));
	Focus = (((At + Step) % 5) + 5) % 5;
}

void FBSPvpLobby::Side(int32 Step)
{
	if (bIgniting || bHolding) { return; }
	if (Focus < 4) { Cycle(SlotOf(Focus), Step); }
	else { Focus = Focus == FocusLaunch ? FocusBack : FocusLaunch; }
}

void FBSPvpLobby::Accept(bool bPressed, bool bStart)
{
	if (bIgniting) { return; }
	if (!bPressed)
	{
		bHolding = false;
		return;
	}
	if (bStart) { Focus = FocusLaunch; }
	if (Focus == FocusLaunch) { bHolding = true; }
	else if (Focus == FocusBack) { Cancel(); }
	else { Focus = FocusLaunch; }
}

void FBSPvpLobby::Cancel()
{
	if (!bIgniting)
	{
		bHolding = false;
		Hold = 0.f;
		bClosed = true;
	}
}

int32 FBSPvpLobby::ItemAt(const IBSPvpCanvas& C, const FBSMenuPoint& P) const
{
	const auto In = [&P](const FBSMenuRect& R) { return P.X >= R.X && P.X <= R.Right() && P.Y >= R.Y && P.Y <= R.Bottom(); };
	// Les chevrons du tissu choisi dépassent de ses bords
	if (Focus >= 0 && Focus < 4)
	{
		const FBSMenuRect R = PlateRect(C.Width(), Focus);
		if (In({R.X - 44.f, R.Y, R.W + 88.f, R.H})) { return Focus; }
	}
	for (int32 I = 0; I < 4; ++I) { if (In(PlateRect(C.Width(), I))) { return I; } }
	return In(FuseRect(C.Width())) ? static_cast<int32>(FocusLaunch) : (In(BackRect(C)) ? static_cast<int32>(FocusBack) : -1);
}

void FBSPvpLobby::Click(const IBSPvpCanvas& C, const FBSMenuPoint& P, bool bPressed)
{
	if (!bPressed) { bHolding = false; return; }
	const int32 Item = ItemAt(C, P);
	if (Item < 0 || bIgniting) { return; }
	Focus = Item;
	if (Item < 4)
	{
		// Un visage choisit ce héros, le chevron de gauche recule, le reste de la plaque avance
		for (const FSpot& Spot : Spots)
		{
			if (P.X < Spot.Rect.X || P.X > Spot.Rect.Right() || P.Y < Spot.Rect.Y || P.Y > Spot.Rect.Bottom()) { continue; }
			if (Spot.Hero.IsEmpty()) { Cycle(SlotOf(Item), -1); }
			else if (Choices[SlotOf(Item) - 1] != Spot.Hero)
			{
				Choices[SlotOf(Item) - 1] = Spot.Hero;
				Sounds.Add(TEXT("pvp_lobby_swap"));
			}
			return;
		}
		Cycle(SlotOf(Item), 1);
	}
	else { Accept(true); }
}

void FBSPvpLobby::Update(float Dt)
{
	TimeS += Dt;
	if (bIgniting)
	{
		IgniteAge += Dt;
		bLaunched = bLaunched || IgniteAge >= (bMotion ? Cfg.IgniteS : 0.25f);
		return;
	}
	if (bHolding)
	{
		Hold = FMath::Min(1.f, Hold + Dt / FMath::Max(Cfg.HoldS, 0.1f));
		FuseTick -= Dt;
		if (FuseTick <= 0.f)
		{
			FuseTick = 0.42f;
			Sounds.Add(TEXT("pvp_lobby_fuse"));
		}
		if (Hold >= 1.f)
		{
			bIgniting = true;
			bHolding = false;
			Sounds.Add(TEXT("pvp_lobby_horn"));
		}
		return;
	}
	FuseTick = 0.f;
	Hold = FMath::Max(Hold - Dt * 2.5f, 0.f);
}

FBSMenuRect FBSPvpLobby::PlateRect(float W, int32 Item) const
{
	using namespace BSPvpLobbyImpl;
	const float Fw = FlagW(W);
	return FBSMenuRect{Item >= 2 ? W - Cfg.MarginPx - Fw : Cfg.MarginPx, FlagTop + FlagStep * static_cast<float>(Item % 2), Fw, FlagH};
}

FBSMenuRect FBSPvpLobby::FuseRect(float W) const
{
	return FBSMenuRect{W * 0.5f - Cfg.FuseW * 0.5f, IBSPvpCanvas::Height - 150.f, Cfg.FuseW, 104.f};
}

FBSMenuRect FBSPvpLobby::BackRect(const IBSPvpCanvas& C) const
{
	const float Cap = BSPvpDraw::KeycapWidth(C, Texts->Get(bPad ? TEXT("end.pad_hub") : TEXT("end.key_hub")), 16.f);
	const float W = Cap + 10.f + C.TextWidth(Texts->Get(TEXT("menu.back")), EBSMenuFont::Body, Cfg.LabelPx) * BSPvpLobbyImpl::HintGrown(Cfg.LabelPx);
	return FBSMenuRect{C.Width() - Cfg.MarginPx - W, IBSPvpCanvas::Height - 52.f, W, 32.f};
}

void FBSPvpLobby::DrawColumn(IBSPvpCanvas& C, bool bRight) const
{
	using namespace BSPvpLobbyImpl;
	const FBSMenuColor Accent = bRight ? Cfg.Theirs : Cfg.Mine;
	const FBSMenuRect P = PlateRect(C.Width(), bRight ? 2 : 0);
	BSPvpDraw::OnMenus(C, [&](IBSMenuCanvas& Menu)
	{
		const FBSMenuTextStyle Head = BSMenuDraw::Title(32.f, BSPvpDraw::Mix(Accent, White, 0.45f)).Aligned(bRight ? EBSMenuAlign::Right : EBSMenuAlign::Left);
		Menu.Text(bRight ? P.Right() : P.X, FlagHead + 34.f, Texts->Get(bRight ? TEXT("pvp.lobby.team_theirs") : TEXT("pvp.lobby.team_mine")), Head);
	});
}

/** L'étendard d'un joueur : son héros détouré du côté du bord, son nom de l'autre ; choisi, il s'éclaire et montre les héros possibles. */
void FBSPvpLobby::DrawPlate(IBSPvpCanvas& C, int32 Item) const
{
	using namespace BSPvpLobbyImpl;
	const int32 Slot = SlotOf(Item);
	const bool bRight = Item >= 2;
	const bool bLocal = Slot == 1;
	const bool bOn = Item == Focus && !bIgniting;
	const FBSMenuColor Accent = bRight ? Cfg.Theirs : Cfg.Mine;
	const FBSMenuRect R = PlateRect(C.Width(), Item);
	const FBSPvpHeroCard* Card = CardOf(Choices[Slot - 1]);
	const TArray<FString> List = BSPvpLobbyModel::Options(Slot, Ids, Playable);
	const float Strip = FlagFace * static_cast<float>(List.Num()) + 5.f * static_cast<float>(FMath::Max(List.Num() - 1, 0));
	const float ArtW = R.W * 0.47f;
	const float ArtMid = bRight ? R.Right() - ArtW * 0.5f : R.X + ArtW * 0.5f;
	const float SayW = R.W - ArtW - 54.f;
	const float SayX = bRight ? R.X + 48.f : R.Right() - 48.f - SayW; // le tissu commence à une trentaine de pixels de sa barre
	const EBSMenuAlign Align = bRight ? EBSMenuAlign::Right : EBSMenuAlign::Left;
	const float At = bRight ? SayX + SayW : SayX;
	BSPvpDraw::OnMenus(C, [&](IBSMenuCanvas& Menu)
	{
		const float K = bOn ? 0.62f : 0.5f;
		if (bOn) { Menu.Glow(R.Grow(-10.f), 40.f, Accent.WithA(0.34f)); }
		BSMenuDraw::Banner(Menu, R, FBSMenuColor{Accent.R * K, Accent.G * K, Accent.B * K, 1.f}, 1.f, Item % 2 == 1);
		if (Card != nullptr && !Card->Cut.IsEmpty())
		{
			const float Tall = FMath::Min(R.H - 22.f, (ArtW + 56.f) / FMath::Max(Card->CutRatio, 0.1f));
			const float Wide = Tall * Card->CutRatio;
			const float Lit = bOn ? 1.f : 0.8f;
			Menu.Image(Card->Cut, {ArtMid - Wide * 0.5f, R.Y + R.H - 40.f - Tall, Wide, Tall}, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{Lit, Lit, Lit, 1.f});
		}
		else { Menu.Text(ArtMid, R.Y + 198.f, FString(TEXT("?")), BSMenuDraw::Title(170.f, BSPvpDraw::Mix(Accent, White, 0.4f).WithA(0.8f)).Aligned(EBSMenuAlign::Center)); }
		// Le tissu s'assombrit sous les mots, du bon côté seulement
		const FBSMenuColor Dark = Black.WithA(0.4f);
		// Ses bords retiennent aussi un texte agrandi : il reste sur le tissu. Le plein commence avant la première lettre, sinon un mot court se
		// croirait enfermé dans le fondu et garderait sa petite taille
		const float ShadeW = R.W - ArtW;
		const FBSMenuRect Shade{bRight ? R.X + 30.f : R.Right() - 30.f - ShadeW, R.Y + 14.f, ShadeW, R.H - 62.f};
		if (bRight) { Menu.Gradient(Shade, true, {{0.f, Dark.WithA(0.f)}, {0.05f, Dark}, {0.88f, Dark}, {1.f, Dark.WithA(0.f)}}); }
		else { Menu.Gradient(Shade, true, {{0.f, Dark.WithA(0.f)}, {0.12f, Dark}, {0.95f, Dark}, {1.f, Dark.WithA(0.f)}}); }
		const FBSMenuTextStyle Small = BSMenuDraw::Body(20.f, Ink).Aligned(Align);
		// Textes agrandis : chaque ligne prend sa place, et la règle du héros passe à la ligne plutôt que de quitter le tissu
		const float Big = HintGrown(20.f);
		Menu.TextFit(At, R.Y + 50.f, SayW, Texts->Get(bLocal ? TEXT("pvp.lobby.you") : (bRight ? TEXT("pvp.lobby.enemy_bot") : TEXT("pvp.lobby.ally_bot"))), Small, 18.f);
		const FString Told = Card != nullptr ? Card->Name : Texts->Get(TEXT("pvp.lobby.random"));
		FBSMenuTextStyle Name = BSMenuDraw::Title(36.f, White).Aligned(Align);
		// Un nom long se resserre pour tenir entier sur deux lignes, il ne perd jamais son dernier mot
		while (Name.Px > 26.f && Menu.Wrap(Told, Name, SayW).Num() > 2) { Name.Px -= 1.f; }
		const TArray<FString> Rows = Menu.Wrap(Told, Name, SayW);
		float Y = R.Y + 92.f + 12.f * (Big - 1.f);
		for (int32 I = 0; I < Rows.Num() && I < 2; ++I, Y += 37.f) { Menu.TextFit(At, Y, SayW, Rows[I], Name, 24.f); }
		(void)Menu.Paragraph(At, Y - 5.f + 16.f * (Big - 1.f), SayW / Big, Card != nullptr ? Card->Role : Texts->Get(TEXT("pvp.lobby.random_role")), Small, 25.f * Big, 2);
	});
	if (!bOn) { return; }
	// Deux chevrons aux bords du tissu : gauche et droite changent de héros
	const float My = R.Y + R.H * 0.44f;
	Spots.Add(FSpot{FBSMenuRect{R.X - 40.f, My - 34.f, 52.f, 68.f}, FString()});
	for (const float Dir : {-1.f, 1.f})
	{
		const float Tip = Dir < 0.f ? R.X - 30.f : R.Right() + 30.f;
		C.Outline(TArray<FBSMenuPoint>{FBSMenuPoint{Tip - Dir * 13.f, My - 18.f}, FBSMenuPoint{Tip, My}, FBSMenuPoint{Tip - Dir * 13.f, My + 18.f}}, 4.f, White, false);
	}
	// Bande des héros possibles : l'actuel éclairé, « ? » pour aléatoire
	const float Y = R.Y + R.H - 104.f;
	const float X0 = bRight ? SayX + SayW - Strip : SayX;
	for (int32 I = 0; I < List.Num(); ++I)
	{
		const bool bCurrent = List[I] == Choices[Slot - 1];
		const FBSMenuRect B{X0 + (FlagFace + 5.f) * static_cast<float>(I), Y, FlagFace, FlagFace};
		Spots.Add(FSpot{B, List[I]});
		C.Rect(B, FBSMenuColor::Hex(0x0D0F14));
		const FBSPvpHeroCard* Other = CardOf(List[I]);
		if (Other != nullptr && !Other->Art.IsEmpty()) { C.ImageUv(Other->Art, B, Other->Bust, bCurrent ? 1.f : 0.6f); }
		else
		{
			const FString Mark = Other != nullptr ? Other->Name.Mid(0, 1) : FString(TEXT("?"));
			C.Text(B.X, B.Y + FlagFace * 0.17f, Mark, EBSMenuFont::Title, FlagFace * 0.55f, Ink.WithA(bCurrent ? 1.f : 0.75f), EBSMenuAlign::Center, B.W);
		}
		C.Outline(TArray<FBSMenuPoint>{FBSMenuPoint{B.X, B.Y}, FBSMenuPoint{B.Right(), B.Y}, FBSMenuPoint{B.Right(), B.Bottom()}, FBSMenuPoint{B.X, B.Bottom()}}, bCurrent ? 2.f : 1.f, bCurrent ? White : Ink.WithA(0.3f));
	}
}

void FBSPvpLobby::DrawFuse(IBSPvpCanvas& C) const
{
	using namespace BSPvpLobbyImpl;
	const FBSMenuRect R = FuseRect(C.Width());
	const bool bActive = Focus == FocusLaunch || bIgniting;
	const float Cy = R.Y + 20.f;
	constexpr float Lamp = 26.f;
	const float X0 = R.X + Lamp + 14.f;
	const float X1 = R.Right() - Lamp - 14.f;
	const FBSMenuColor Lit = BSPvpDraw::Mix(Cfg.Mine, White, 0.35f);
	const auto At = [Cy](float X) { return FBSMenuPoint{X, Cy}; };
	// Corde au repos : deux brins décalés d'un pixel
	C.Line(At(X0), At(X1), 2.f, Ink.WithA(bActive ? 0.42f : 0.2f));
	C.Line(FBSMenuPoint{X0, Cy - 1.f}, FBSMenuPoint{X1, Cy - 1.f}, 1.f, Black.WithA(0.5f));
	const float Head = FMath::Lerp(X0, X1, FMath::Clamp(Hold, 0.f, 1.f));
	if (Hold > 0.001f)
	{
		C.Line(At(X0), At(Head), 16.f, Lit.WithA(0.1f));
		C.LineTo(At(FMath::Max(X0, Head - 160.f)), At(Head), 10.f, Lit.WithA(0.f), Lit.WithA(0.3f));
		C.LineTo(At(X0), At(Head), 3.5f, Lit.WithA(0.4f), White);
		// Étincelle qui vacille en tête, braises qui en jaillissent
		const float Flick = 0.75f + 0.25f * FMath::Sin(TimeS * 41.f) * FMath::Sin(TimeS * 17.f);
		C.Halo(At(Head), 34.f * Flick, Lit.WithA(0.7f));
		C.Disc(At(Head), 4.f, White);
		for (int32 K = 0; K < 7; ++K)
		{
			const float Kf = static_cast<float>(K);
			const float Life = FMath::Fmod(TimeS * 2.6f + Kf * 0.29f, 1.f);
			const float Angle = -PI * 0.5f + FMath::Sin(Kf * 2.3f) * 1.3f;
			const float Far = 4.f + 26.f * Life;
			C.Disc(FBSMenuPoint{Head - 10.f * Life + FMath::Cos(Angle) * Far, Cy + FMath::Sin(Angle) * Far}, 1.6f * (1.f - Life) + 0.4f, FBSMenuColor{1.f, 0.97f, 0.9f, 0.85f * (1.f - Life)});
		}
	}
	for (const bool bMine : {true, false})
	{
		const float Energy = bMine ? (bActive ? 1.f : 0.7f) : 0.55f + 0.45f * Hold;
		const FBSMenuColor Color = bMine ? Cfg.Mine : Cfg.Theirs;
		const FBSMenuRect L{bMine ? R.X + 4.f : R.Right() - 4.f - Lamp, Cy - Lamp * 0.62f, Lamp, Lamp * 1.24f};
		C.Halo(FBSMenuPoint{L.X + L.W * 0.5f, Cy}, 44.f, Color.WithA(0.3f * Energy));
		BSPvpDraw::TeamShape(C, bMine, L, BSPvpDraw::Mix(Color, White, 0.12f).WithA(0.95f * Energy));
	}
	// « Maintiens [Entrée] pour allumer la mèche »
	const float Px = Cfg.LabelPx + 3.f;
	const FString Before = Texts->Get(TEXT("pvp.lobby.hold"));
	const FString After = Texts->Get(TEXT("pvp.lobby.light_fuse"));
	const FString Key = Texts->Get(bPad ? TEXT("end.pad_replay") : TEXT("end.key_replay"));
	const FBSPvpPalette Pal;
	const float Wa = EngravedWidth(C, Before, EBSMenuFont::Label, Px, 0.f);
	const float Wk = BSPvpDraw::KeycapWidth(C, Key, 18.f);
	const float Wb = EngravedWidth(C, After, EBSMenuFont::Label, Px, 0.f);
	const float Total = Wa + Wk + Wb + 28.f;
	const float X = C.Width() * 0.5f - Total * 0.5f;
	const float Y = R.Y + 56.f;
	const FBSMenuColor Say = Ink.WithA(bActive ? 0.92f : 0.6f);
	Engraved(C, X, Y, Before, EBSMenuFont::Label, Px, 0.f, Say);
	const bool bDown = bHolding || bIgniting;
	BSPvpDraw::Keycap(C, X + Wa + 14.f, Y + (Px * 1.26f - BSPvpDraw::KeycapHeight(18.f)) * 0.5f + (bDown ? 1.f : 0.f), Key, 18.f, Pal, 1.f, bDown ? &Lit : nullptr);
	Engraved(C, X + Wa + Wk + 28.f, Y, After, EBSMenuFont::Label, Px, 0.f, Say);
}

void FBSPvpLobby::Draw(IBSPvpCanvas& C) const
{
	Spots.Reset();
	using namespace BSPvpLobbyImpl;
	BSKeyGlyph::SetPadShown(bPad);
	const float W = C.Width();
	constexpr float H = IBSPvpCanvas::Height;
	// Pendant le plan de lancement, l'interface s'efface devant la plongée de la caméra
	const float Fade = bIgniting && bMotion ? FMath::Clamp(1.f - IgniteAge / 0.35f, 0.f, 1.f) : 1.f;
	C.SetLayer(Fade, 0.f);
	C.RectV(FBSMenuRect{0.f, H * 0.55f, W, H * 0.45f}, Night.WithA(0.f), Night.WithA(0.82f));
	C.RectH(FBSMenuRect{0.f, 0.f, W * 0.34f, H}, Night.WithA(0.55f), Night.WithA(0.f));
	C.RectH(FBSMenuRect{W * 0.7f, 0.f, W * 0.3f, H}, Night.WithA(0.f), Night.WithA(0.5f));
	C.RectV(FBSMenuRect{0.f, 0.f, W, H * 0.2f}, Night.WithA(0.45f), Night.WithA(0.f));

	const float M = Cfg.MarginPx;
	Engraved(C, M, 48.f, BSMenuFormat::Upper(Texts->Get(TEXT("pvp.lobby.kicker"))), EBSMenuFont::Label, Cfg.KickerPx + 2.f, 5.f, Ink.WithA(0.7f));
	Engraved(C, M, 48.f + Cfg.KickerPx * 1.5f, Texts->Get(TEXT("pvp.lobby.title")), EBSMenuFont::Title, Cfg.TitlePx, 0.f, Ink);
	C.Text(M, 48.f + Cfg.KickerPx * 1.5f + Cfg.TitlePx * 1.22f, Texts->Get(TEXT("pvp.lobby.subtitle")), EBSMenuFont::Body, Cfg.RulePx, Ink.WithA(0.78f));
	DrawColumn(C, false);
	DrawColumn(C, true);
	for (int32 I = 0; I < 4; ++I) { DrawPlate(C, I); }
	DrawFuse(C);

	// Aides en bas à droite, l'une sur l'autre : changer de héros, retour
	const FBSPvpPalette Pal;
	const FBSMenuRect Back = BackRect(C);
	const bool bBack = Focus == FocusBack;
	const float TextY = (32.f - Cfg.LabelPx * 1.26f) * 0.5f;
	const float CapY = (32.f - BSPvpDraw::KeycapHeight(16.f)) * 0.5f;
	const float Kw = BSPvpDraw::Keycap(C, Back.X, Back.Y + CapY, Texts->Get(bPad ? TEXT("end.pad_hub") : TEXT("end.key_hub")), 16.f, Pal, 1.f, bBack ? &Ink : nullptr);
	C.Text(Back.X + Kw + 10.f, Back.Y + TextY, Texts->Get(TEXT("menu.back")), EBSMenuFont::Body, Cfg.LabelPx, bBack ? Ink : Ink.WithA(0.82f));
	const FString Swap = Texts->Get(TEXT("pvp.lobby.hint_hero"));
	const float SwapX = W - M - C.TextWidth(Swap, EBSMenuFont::Body, Cfg.LabelPx) * HintGrown(Cfg.LabelPx);
	const float RowY = Back.Y - 38.f;
	C.Text(SwapX, RowY + TextY, Swap, EBSMenuFont::Body, Cfg.LabelPx, Ink.WithA(0.82f));
	// Deux flèches dessinées : les polices du jeu n'ont pas ce signe
	const FBSMenuRect Cap{SwapX - 10.f - 44.f, RowY + CapY, 44.f, BSPvpDraw::KeycapHeight(16.f)};
	BSPvpDraw::Plate(C, Cap, 4.f, Pal);
	for (const float Dir : {-1.f, 1.f})
	{
		const float Tip = Cap.X + Cap.W * 0.5f + Dir * 13.f;
		const float Cy = Cap.Y + Cap.H * 0.5f;
		C.Outline(TArray<FBSMenuPoint>{FBSMenuPoint{Tip - Dir * 5.f, Cy - 5.f}, FBSMenuPoint{Tip, Cy}, FBSMenuPoint{Tip - Dir * 5.f, Cy + 5.f}}, 2.f, Ink, false);
	}
	C.SetLayer(1.f, 0.f);
	if (bIgniting)
	{
		// Éclair du lancement, léger en mode photosensible
		const float Peak = bPhoto ? 0.18f : 0.55f;
		const float A = IgniteAge < 0.08f ? Peak * IgniteAge / 0.08f : Peak * FMath::Clamp(1.f - (IgniteAge - 0.08f) / 0.3f, 0.f, 1.f);
		C.Rect(FBSMenuRect{0.f, 0.f, W, H}, BSPvpDraw::Mix(Cfg.Mine, White, 0.6f).WithA(A));
	}
	C.Flush();
}
