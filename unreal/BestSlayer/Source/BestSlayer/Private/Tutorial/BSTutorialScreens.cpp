#include "Tutorial/BSTutorialScreens.h"
#include "UI/Menus/BSKeyGlyph.h"

namespace BSTutorialScreensDetail
{
	using namespace BSMenuTint;

	static FBSMenuColor RiftTint() { return BSTutorial::LessonColor(EBSTutorialLesson::Rift); }

	/** Entrée d'un panneau (0..1). */
	static float Enter(const FBSMenuEnv& Env, float Time) { return Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.2f); }

	static FBSMenuItem Close(const FBSMenuTexts& Texts, const FBSMenuEnv& Env, const FBSMenuRect& R)
	{
		FBSMenuItem It;
		It.Id = TEXT("close");
		It.Label = Texts.Get(TEXT("tuto.close"));
		It.Kind = EBSMenuItemKind::Button;
		It.Tag = Env.bPad ? TEXT("B") : TEXT("Échap");
		It.Rect = R;
		return It;
	}

	/** Coupe « a   ·   b   ·   c » en morceaux. */
	static TArray<FString> SplitDots(const FString& Text)
	{
		TArray<FString> Out;
		const FString Sep(TEXT("   ·   "));
		int32 From = 0;
		for (int32 I = 0; I + Sep.Len() <= Text.Len(); ++I)
		{
			if (Text.Mid(I, Sep.Len()) == Sep)
			{
				Out.Add(Text.Mid(From, I - From));
				From = I + Sep.Len();
				I = From - 1;
			}
		}
		Out.Add(Text.Mid(From, Text.Len() - From));
		return Out;
	}

	/** Remplace la première occurrence de From. */
	static FString Swap(const FString& Text, const TCHAR* From, const FString& To)
	{
		const FString Old(From);
		for (int32 I = 0; I + Old.Len() <= Text.Len(); ++I)
		{
			if (Text.Mid(I, Old.Len()) == Old)
			{
				return Text.Mid(0, I) + To + Text.Mid(I + Old.Len(), Text.Len() - I - Old.Len());
			}
		}
		return Text;
	}

	static int32 RarityTier(const FString& Rarity) { return FMath::Clamp(6 - BSMenuRarity::Order(Rarity), 0, 6); }
}

// ------------------------------------------------------------------------------------------- Par-dessus le jeu

void FBSTutorialOverlay::OnTick(float Dt)
{
	FlashAge += Dt;
	HitAge += Dt;
	BannerAge += Dt;
	ComboAge += Dt;
	Danger.Tick(Dt);
}

void FBSTutorialOverlay::NoteDone(const FString& GoalId)
{
	FlashId = GoalId;
	FlashAge = 0.f;
	HitAge = 99.f;
	if (Model.IsComplete())
	{
		BannerAge = 0.f;
	}
}

void FBSTutorialOverlay::Paint(IBSMenuCanvas& C) const
{
	using namespace BSTutorialScreensDetail;
	const float Zoom = FMath::Clamp(Scale, 0.8f, 1.3f);
	Danger.PaintUnder(C, Env);
	const float BannerIn = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(BannerAge, 0.f, 0.35f);
	const float Banner = BannerAge < BannerS ? BannerIn * FMath::Clamp((BannerS - BannerAge) / 0.6f, 0.f, 1.f) : 0.f;
	{
		const FBSMenuLayer Seen(C, Opacity);
		// Le bandeau de fin est seul à parler : les noms s'effacent dessous, puis reviennent
		const FBSMenuLayer Layer(C, 1.f - Banner);
		BSTrainingDraw::Labels(C, Labels, Env.bPad, Catalog.StationMarginPx, Zoom);
	}
	float CueY = 990.f;
	{
		const FBSMenuLayer Seen(C, Opacity);
		PaintGuide(C);
		BSTrainingDraw::Crosshair(C, Aim, Hero.Spread);
		BSTrainingDraw::Around(C, *this, Zoom);
		const FString Asked = WantedPiece();
		BSTrainingDraw::Vitals(C, *this, Zoom, Danger.Melee, false, Asked, Asked.IsEmpty() ? FString() : Catalog.T(Asked == FString(TEXT("ultimate")) ? FString(TEXT("tuto.key.ult")) : FString(TEXT("tuto.key.")) + Asked));
		FBSTrainingScaled Low(C, Zoom, IBSMenuCanvas::Height);
		CueY = PaintKeys(Low);
		FBSTrainingScaled High(C, Zoom, 0.f);
		const FBSMenuLayer Plate(High, 1.f - Banner); // le bandeau dit déjà la réussite
		PaintPlate(High);
	}
	// Reproche, technique et réussite gardent toute leur force : l'opacité du HUD ne les efface pas
	FBSTrainingScaled Cues(C, Zoom, IBSMenuCanvas::Height);
	const float CueX = KeysRoom(C.Width(), Zoom) * 0.5f;
	if (ComboAge < ComboS && HitAge >= CueS && !Combo.IsEmpty())
	{
		// Juste au-dessus des touches, comme dans Godot : ni les pieds ni la zone ne sont couverts. Même endroit que le reproche, qui passe avant elle
		const FBSMenuLayer Layer(Cues, FMath::Clamp((ComboS - ComboAge) / 0.25f, 0.f, 1.f));
		BSTrainingDraw::Ribbon(Cues, CueY, Combo, BSMenuDraw::Strong(26.f), SteelLight, CueX);
	}
	if (HitAge < CueS)
	{
		const FBSMenuLayer Layer(Cues, FMath::Clamp((CueS - HitAge) / 0.4f, 0.f, 1.f));
		BSTrainingDraw::Ribbon(Cues, CueY, BSTutorial::MissedPhrase(Catalog.Texts, Env.bPad), BSMenuDraw::Strong(28.f), Danger.Melee, CueX);
	}
	if (BannerAge < BannerS)
	{
		const FBSMenuLayer Layer(C, Banner, 0.f, -16.f * (1.f - BannerIn));
		BSTrainingDraw::Ribbon(C, 350.f, BSTutorial::Phrase(Catalog.Texts, TEXT("tuto.done")), BSMenuDraw::Title(76.f, GoldLight), Gold);
	}
}

FBSMenuColor FBSTutorialOverlay::LessonTint(const FString& GoalId) const
{
	const EBSTutorialLesson Lesson = BSTutorial::LessonOf(GoalId);
	return Lesson == EBSTutorialLesson::Danger ? Danger.Melee : BSTutorial::LessonColor(Lesson); // rouge vu par ce joueur
}

void FBSTutorialOverlay::PaintPlate(IBSMenuCanvas& C) const
{
	using namespace BSTutorialScreensDetail;
	const bool bAll = Model.IsComplete();
	const bool bFlash = IsFlashing();
	const FBSTutorialGoal* Goal = bFlash ? Model.Goal(FlashId) : Model.Current();
	const FBSTutorialGoal* Next = Model.Current();
	const FBSMenuColor Tint = bAll && !bFlash ? GoldLight : (Goal != nullptr ? LessonTint(Goal->Id) : SteelLight);
	const float Pad = 28.f;

	// La consigne donne la largeur du bandeau, bornée : il ne mange jamais le champ de vision
	const FBSMenuTextStyle Line = BSMenuDraw::Strong(28.f, bFlash || bAll ? Tint : Ink);
	FString Text = bAll && !bFlash ? BSTutorial::Phrase(Catalog.Texts, TEXT("tuto.done")) : (Goal != nullptr ? Catalog.T(Goal->Label) : FString());
	const TArray<FString> Keys = !bFlash && Goal != nullptr ? BSTutorial::KeyNames(Goal->Actions, Env.bPad) : TArray<FString>();
	if (bFlash || bAll)
	{
		Text = FString(TEXT("✓  ")) + Text;
	}
	const float KeyW = Keys.Num() > 0 ? BSTrainingDraw::KeysWidth(C, Keys) + 14.f : 0.f;
	const float W = FMath::Clamp(KeyW + C.TextWidth(Text, Line) + 2.f * Pad, 560.f, 760.f);
	TArray<FString> Where;
	if (bAll && !bFlash)
	{
		// La touche affichée est celle que le joueur tient, et « à gauche » n'est vrai que tant qu'il n'a pas tourné
		FString Text0 = Catalog.T(TEXT("tuto.where"));
		Text0 = Swap(Text0, TEXT(" (à gauche)"), FString());
		Text0 = Swap(Text0, TEXT(" (à droite)"), FString());
		Text0 = Swap(Swap(Text0, TEXT(" (left)"), FString()), TEXT(" (right)"), FString());
		Where = SplitDots(Env.bPad ? Swap(Swap(Text0, TEXT("Échap"), TEXT("Start")), TEXT("Esc"), TEXT("Start")) : Text0);
	}
	const FBSMenuTextStyle Small = BSMenuDraw::Body(20.f, Soft);
	const FBSMenuRect R{36.f, 32.f, W, 122.f + (Where.Num() > 0 ? 8.f + 30.f * static_cast<float>(Where.Num()) : 0.f)};
	BSMenuDraw::Panel(C, R, Tint, 0.76f);
	const float Glow = bFlash ? FMath::Clamp(1.f - FlashAge / 0.6f, 0.f, 1.f) : 0.f;
	if (Glow > 0.f && !Env.bReduceMotion)
	{
		C.Gradient({R.X + 3.f, R.Y, R.W - 3.f, R.H}, true, {{0.f, Tint.WithA(0.34f * Glow)}, {1.f, Tint.WithA(0.f)}});
	}
	C.TextFit(R.X + Pad, R.Y + 34.f, W - 2.f * Pad,
		BSMenuFormat::Upper(FBSMenuTexts::Fill(BSTutorial::Phrase(Catalog.Texts, TEXT("tuto.checklist_title")), {Hero.Name, FString::FromInt(Model.NumDone()), FString::FromInt(Model.Num())})),
		BSMenuDraw::Label(18.f, Dim));

	// Un cran par action : allumé, il prend la couleur de ce que l'action enseigne
	const int32 Num = FMath::Max(Model.Num(), 1);
	const float Gap = 5.f;
	const float Cell = (W - 2.f * Pad - Gap * static_cast<float>(Num - 1)) / static_cast<float>(Num);
	for (int32 I = 0; I < Model.Num(); ++I)
	{
		const FBSTutorialGoal& G = Model.GetGoals()[I];
		const FBSMenuColor Notch = LessonTint(G.Id);
		const FBSMenuRect N{R.X + Pad + (Cell + Gap) * static_cast<float>(I), R.Y + 48.f, Cell, 6.f};
		C.Box(N, FBSMenuColor{0.f, 0.f, 0.f, 0.5f});
		C.Box(N, Notch.WithA(G.bDone ? 0.95f : 0.2f));
		if (!G.bDone && G.Progress > 0.f && G.Amount > 0.f)
		{
			C.Box({N.X, N.Y, N.W * FMath::Clamp(G.Progress / G.Amount, 0.f, 1.f), N.H}, Notch.WithA(0.7f));
		}
		if (G.bDone && bFlash && G.Id == FlashId && Glow > 0.f)
		{
			C.Glow(N, 14.f, Notch.WithA(0.8f * Glow));
		}
		if (Next != nullptr && Next->Id == G.Id)
		{
			C.Box({N.X, N.Bottom() + 4.f, N.W, 2.f}, Notch.WithA(0.9f));
		}
	}

	float X = R.X + Pad;
	const float Base = R.Y + 98.f;
	if (Keys.Num() > 0)
	{
		X = BSTrainingDraw::Keys(C, X, Base - 1.f, Keys) + 14.f;
	}
	C.TextFit(X, Base, R.Right() - Pad - X, Text, Line, 20.f);
	for (int32 I = 0; I < Where.Num(); ++I)
	{
		C.TextFit(R.X + Pad, R.Y + 138.f + 30.f * static_cast<float>(I), W - 2.f * Pad, Where[I], Small, 18.f);
	}
	const float Hint = R.Bottom() + 34.f;
	const FString Menu(Env.bPad ? TEXT("Start") : TEXT("Échap"));
	BSMenuDraw::Key(C, R.X, Hint, Menu);
	C.Text(R.X + BSMenuDraw::KeyWidth(C, Menu) + 12.f, Hint, Catalog.T(TEXT("tuto.key.pause")), BSMenuDraw::Body(19.f));
}

FString FBSTutorialOverlay::WantedPiece() const
{
	const FBSTutorialGoal* Goal = IsFlashing() ? nullptr : Model.Current();
	for (const TCHAR* Piece : {TEXT("dash"), TEXT("skill"), TEXT("ultimate")})
	{
		if (Goal != nullptr && Goal->Actions.Contains(FString(Piece))) { return FString(Piece); }
	}
	return FString();
}

float FBSTutorialOverlay::KeysRoom(float ScreenW, float Zoom)
{
	return BSTrainingDraw::HeroRoom(ScreenW, Zoom).X / Zoom - 24.f;
}

float FBSTutorialOverlay::PaintKeys(IBSMenuCanvas& C) const
{
	using namespace BSTutorialScreensDetail;
	struct FCell
	{
		TArray<FString> Keys;
		FString Label;
		float KeyW = 0.f;
		float W = 0.f;
		bool bWanted = false;
	};
	const FBSTutorialGoal* Goal = IsFlashing() ? nullptr : Model.Current();
	const FBSMenuTextStyle Style = BSMenuDraw::Body(19.f, Soft);
	TArray<FCell> Cells;
	const float Gap = 30.f;
	for (const FBSTutorialKeyRow& Row : Config.Keys)
	{
		const FString First = Row.Actions.Num() > 0 ? Row.Actions[0] : FString();
		// Esquive, compétence et ultime ont leur plaque et leur touche sous la lame, comme en partie
		if (First == FString(TEXT("dash")) || First == FString(TEXT("skill")) || First == FString(TEXT("ultimate"))) { continue; }
		FCell Cell;
		Cell.Keys = BSTutorial::KeyNames(Row.Actions, Env.bPad);
		Cell.Label = Catalog.T(Row.Label);
		Cell.KeyW = BSTrainingDraw::KeysWidth(C, Cell.Keys);
		Cell.W = Cell.KeyW + 10.f + C.TextWidth(Cell.Label, Style);
		if (Goal != nullptr)
		{
			for (const FString& Action : Goal->Actions)
			{
				Cell.bWanted = Cell.bWanted || Row.Actions.Contains(Action);
			}
		}
		Cells.Add(Cell);
	}
	if (Cells.Num() == 0)
	{
		return 990.f;
	}
	// À gauche du héros, en autant de rangées qu'il faut : le texte garde sa taille et rien ne passe sous la lame
	const float Room = KeysRoom(C.Width() * FMath::Clamp(Scale, 0.8f, 1.3f), FMath::Clamp(Scale, 0.8f, 1.3f)) - 48.f;
	TArray<int32> Starts;
	float Used = 0.f;
	for (int32 I = 0; I < Cells.Num(); ++I)
	{
		if (I == 0 || Used + Gap + Cells[I].W > Room)
		{
			Starts.Add(I);
			Used = Cells[I].W;
		}
		else { Used += Gap + Cells[I].W; }
	}
	const int32 Rows = Starts.Num();
	const FBSMenuTextStyle Lit = Style.Tint(Ink);
	for (int32 RowI = 0; RowI < Rows; ++RowI)
	{
		const int32 From = Starts[RowI];
		const int32 To = RowI + 1 < Rows ? Starts[RowI + 1] : Cells.Num();
		float RowW = 0.f;
		for (int32 I = From; I < To; ++I)
		{
			RowW += Cells[I].W + (I > From ? Gap : 0.f);
		}
		const float Base = IBSMenuCanvas::Height - 34.f - 48.f * static_cast<float>(Rows - 1 - RowI);
		float X = 48.f;
		C.Gradient({0.f, Base - 29.f, X + RowW + 70.f, 46.f}, true, {{0.f, InkGround.WithA(0.68f)}, {0.85f, InkGround.WithA(0.68f)}, {1.f, InkGround.WithA(0.f)}});
		for (int32 I = From; I < To; ++I)
		{
			const FCell& Cell = Cells[I];
			if (Cell.bWanted)
			{
				C.Gradient({X - 12.f, Base - 29.f, Cell.W + 24.f, 46.f}, false, {{0.f, SteelLight.WithA(0.04f)}, {1.f, SteelLight.WithA(0.2f)}});
				C.Box({X - 12.f, Base + 15.f, Cell.W + 24.f, 2.f}, SteelLight.WithA(0.95f));
			}
			BSTrainingDraw::Keys(C, X, Base, Cell.Keys);
			C.Text(X + Cell.KeyW + 10.f, Base, Cell.Label, Cell.bWanted ? Lit : Style);
			X += Cell.W + Gap;
		}
	}
	return 990.f - 48.f * static_cast<float>(Rows - 1);
}

void FBSTutorialOverlay::PaintGuide(IBSMenuCanvas& C) const
{
	using namespace BSTutorialScreensDetail;
	const FBSTutorialGoal* Goal = Model.Current();
	if (!Guide.bOn || Goal == nullptr || IsFlashing())
	{
		return;
	}
	const FBSMenuColor Tint = LessonTint(Goal->Id);
	const float Margin = 74.f;
	const float Zoom = FMath::Clamp(Scale, 0.8f, 1.3f);
	const float W = C.Width();
	const bool bSeen = Guide.bInFront && Guide.Anchor.X >= Margin && Guide.Anchor.X <= W - Margin && Guide.Anchor.Y >= 220.f && Guide.Anchor.Y <= 880.f;
	const FString Far = FString::FromInt(FMath::Max(FMath::RoundToInt(Guide.Distance), 1)) + FString(TEXT(" m"));
	if (bSeen)
	{
		// Au-dessus du nom de la station, sans le toucher
		const float Y = Guide.Anchor.Y - 52.f * Zoom;
		C.Text(Guide.Anchor.X, Y, FString(TEXT("◆")), BSMenuDraw::Strong(30.f * Zoom, Tint).Aligned(EBSMenuAlign::Center));
		C.Text(Guide.Anchor.X + 22.f * Zoom, Y - 2.f, Far, BSMenuDraw::Number(FMath::Max(20.f * Zoom, 18.f), Ink));
		return;
	}
	// Hors champ : au bord, du côté où se tourner
	const bool bRight = Guide.Anchor.X > W * 0.5f;
	const float X = bRight ? W - Margin : Margin;
	const float Y = FMath::Clamp(Guide.bInFront ? Guide.Anchor.Y : 540.f, 320.f, 780.f);
	const FBSMenuRect R{X - 46.f * Zoom, Y - 40.f * Zoom, 92.f * Zoom, 80.f * Zoom};
	C.Gradient(R, true, {{0.f, InkGround.WithA(bRight ? 0.f : 0.8f)}, {1.f, InkGround.WithA(bRight ? 0.8f : 0.f)}});
	C.Text(X, Y + 2.f, FString(bRight ? TEXT("›") : TEXT("‹")), BSMenuDraw::Strong(56.f * Zoom, Tint).Aligned(EBSMenuAlign::Center));
	C.Text(X, Y + 30.f * Zoom, Far, BSMenuDraw::Number(FMath::Max(20.f * Zoom, 18.f), Ink).Aligned(EBSMenuAlign::Center));
}

// ------------------------------------------------------------------------------------------- Forge et Faille

FBSMenuRect FBSTutorialInfo::Frame() const
{
	const float W = FMath::Min(1080.f, Width - 96.f);
	const float H = 104.f + 118.f * static_cast<float>(Lines.Num()) + 118.f;
	return FBSMenuRect{(Width - W) * 0.5f, (IBSMenuCanvas::Height - H) * 0.5f, W, H};
}

void FBSTutorialInfo::Rebuild()
{
	const FBSMenuRect R = Frame();
	Page.Set({BSTutorialScreensDetail::Close(Texts, Env, {R.Right() - 56.f - 220.f, R.Bottom() - 84.f, 220.f, 52.f})}, TEXT("close"));
}

void FBSTutorialInfo::PaintSign(IBSMenuCanvas& C, const FString& Line, const FBSMenuRect& R) const
{
	using namespace BSTutorialScreensDetail;
	const auto Is = [&Line](const TCHAR* Key) { return Line == FString(Key); };
	const FBSMenuRect Full{0.f, 0.f, 1.f, 1.f};
	const float Mid = R.X + R.W * 0.5f;
	const float Cy = R.Y + R.H * 0.5f;
	const auto Pic = [&C, &Full, Cy](const TCHAR* Path, float Cx, float Side)
	{
		const FBSMenuPoint S = C.ImageSize(Path);
		const float Wide = S.Y > 0.f ? Side * S.X / S.Y : Side;
		C.Image(Path, {Cx - Wide * 0.5f, Cy - Side * 0.5f, Wide, Side}, Full, FBSMenuColor{});
	};
	if (Is(TEXT("tuto.forge.what")))
	{
		const TCHAR* Piece = Hero == FString(TEXT("fantassin")) ? TEXT("v3/forge_fantassin_lame.png")
			: (Hero == FString(TEXT("breche")) ? TEXT("v3/forge_breche_blindage.png") : (Hero == FString(TEXT("demain_9")) ? TEXT("v3/forge_demain_9_tempo.png") : TEXT("v3/forge_severe_braise.png")));
		Pic(Piece, Mid, 92.f);
	}
	else if (Is(TEXT("tuto.forge.when")))
	{
		// Le bandeau doré, tel qu'il s'annonce en haut à droite
		const FBSMenuRect Screen{Mid - 56.f, Cy - 32.f, 112.f, 64.f};
		C.Box(Screen, FBSMenuColor{0.f, 0.f, 0.f, 0.5f});
		C.Frame(Screen, 1.f, Steel.WithA(0.45f));
		C.Box({Screen.Right() - 54.f, Screen.Y + 8.f, 46.f, 12.f}, Gold);
		C.Glow({Screen.Right() - 54.f, Screen.Y + 8.f, 46.f, 12.f}, 12.f, Gold.WithA(0.4f));
	}
	else if (Is(TEXT("tuto.forge.how")))
	{
		const FString Key = BSTutorial::KeyName(TEXT("interact"), Env.bPad);
		const float Tall = FMath::Min(56.f, 56.f * R.W / FMath::Max(BSKeyGlyph::Width(C, Key, 56.f), 1.f));
		BSKeyGlyph::Draw(C, Mid - BSKeyGlyph::Width(C, Key, Tall) * 0.5f, Cy, Key, Tall);
	}
	else if (Is(TEXT("tuto.forge.cost")))
	{
		Pic(TEXT("astral/res_or.png"), Mid - 26.f, 66.f);
		Pic(TEXT("astral/res_ferrite.png"), Mid + 28.f, 66.f);
	}
	else if (Is(TEXT("tuto.rift.what")))
	{
		// Un portail debout : voile violet, bords vifs
		const FBSMenuRect Slit{Mid - 22.f, Cy - 44.f, 44.f, 88.f};
		C.Glow(Slit, 22.f, RiftTint().WithA(0.45f));
		C.Gradient(Slit, false, {{0.f, RiftTint().WithA(0.2f)}, {0.5f, RiftTint().WithA(0.95f)}, {1.f, RiftTint().WithA(0.2f)}});
		C.Gradient({Slit.X + 14.f, Slit.Y + 8.f, 16.f, Slit.H - 16.f}, false,
			{{0.f, FBSMenuColor{1.f, 0.95f, 1.f, 0.f}}, {0.5f, FBSMenuColor{1.f, 0.95f, 1.f, 0.9f}}, {1.f, FBSMenuColor{1.f, 0.95f, 1.f, 0.f}}});
	}
	else if (Is(TEXT("tuto.rift.risk")))
	{
		// La vague d'après monte d'un cran
		for (int32 I = 0; I < 4; ++I)
		{
			const float H = 16.f + 16.f * static_cast<float>(I);
			C.Box({Mid - 46.f + 25.f * static_cast<float>(I), Cy + 34.f - H, 18.f, H}, I == 3 ? Red : Steel.WithA(0.35f));
		}
	}
	else if (Is(TEXT("tuto.rift.reward")))
	{
		Pic(TEXT("astral/res_or.png"), Mid - 32.f, 62.f);
		Pic(TEXT("astral/res_poussiere.png"), Mid + 26.f, 78.f);
	}
}

void FBSTutorialInfo::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSTutorialScreensDetail;
	const float K = Enter(Env, Time);
	const bool bRift = Topic == ETopic::Rift;
	const FBSMenuLayer Layer(C, K, 0.f, 14.f * (1.f - K));
	const FBSMenuRect R = Frame();
	const FBSMenuColor Accent = bRift ? RiftTint() : Gold;
	BSTrainingDraw::Shell(C, R, K, T(bRift ? TEXT("tuto.rift_title") : TEXT("tuto.forge_title")), Accent);
	const float SignW = 132.f;
	const float X = R.X + 56.f + SignW + 32.f;
	const FString Key = BSTutorial::SpokenKey(TEXT("interact"), Env.bPad);
	const FBSMenuTextStyle Style = BSMenuDraw::Body(24.f, Ink);
	for (int32 I = 0; I < Lines.Num(); ++I)
	{
		const float Y = R.Y + 112.f + 118.f * static_cast<float>(I);
		const float In = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.08f + 0.07f * static_cast<float>(I), 0.24f);
		const FBSMenuLayer Row(C, In, 18.f * (1.f - In));
		if (I > 0)
		{
			C.Box({R.X + 56.f, Y, R.W - 112.f, 1.f}, Steel.WithA(0.14f));
		}
		PaintSign(C, Lines[I], {R.X + 56.f, Y + 4.f, SignW, 110.f});
		const FString Text = FBSMenuTexts::Fill(BSTutorial::Phrase(Texts, Lines[I]), {Key});
		const float Room = R.Right() - 56.f - X;
		const int32 Rows = C.Wrap(Text, Style, Room).Num();
		C.Paragraph(X, Y + 67.f - 16.f * static_cast<float>(Rows - 1), Room, Text, Style, 32.f, 3);
	}
	DrawItems(C);
}

// ------------------------------------------------------------------------------------------- Fin de la leçon

FBSMenuRect FBSTutorialEnd::Frame() const
{
	const float W = FMath::Min(1120.f, Width - 96.f);
	return FBSMenuRect{(Width - W) * 0.5f, 270.f, W, 540.f};
}

void FBSTutorialEnd::Rebuild()
{
	const FBSMenuRect R = Frame();
	const auto Button = [this](const TCHAR* Id, const FString& Label, float X, float W, float Y)
	{
		FBSMenuItem It;
		It.Id = Id;
		It.Label = Label;
		It.Kind = EBSMenuItemKind::Button;
		It.Rect = {X, Y, W, 60.f};
		return It;
	};
	const float Gap = 20.f;
	const float W = (R.W - 112.f - 2.f * Gap) / 3.f;
	const float X = R.X + 56.f;
	const float Y = R.Bottom() - 108.f;
	Page.Set({Button(TEXT("home"), Texts.Get(TEXT("pause.back_home")), X, W, Y), Button(TEXT("wardrobe"), BS_TR("Autre héros"), X + W + Gap, W, Y),
		Button(TEXT("close"), BS_TR("Rester ici"), X + 2.f * (W + Gap), W, Y)}, TEXT("close")); // un saut de trop ne doit pas quitter le mode
}

void FBSTutorialEnd::OnAccept(const FBSMenuItem& Item)
{
	if (Item.Id == TEXT("close"))
	{
		OnBack();
		return;
	}
	Sound(EBSMenuSound::Accept);
	Emit(Item.Id);
}

void FBSTutorialEnd::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSTutorialScreensDetail;
	const float K = Enter(Env, Time);
	const FBSMenuLayer Layer(C, K, 0.f, 14.f * (1.f - K));
	const FBSMenuRect R = Frame();
	BSTrainingDraw::Shell(C, R, K, BSTutorial::Phrase(Texts, TEXT("tuto.done")), Gold);
	const FBSMenuRect Face{R.X + 56.f, R.Y + 140.f, 250.f, 250.f};
	float X = Face.X;
	if (const FBSMenuHero* H = Catalog.Hero(Hero))
	{
		C.Box(Face, H->Ground);
		C.Image(H->Art, Face, H->FaceUv, FBSMenuColor{});
		C.Frame(Face, 1.f, Steel.WithA(0.35f));
		C.Box({Face.X, Face.Bottom() - 4.f, Face.W, 4.f}, H->Color);
		X = Face.Right() + 40.f;
	}
	// Les actions apprises, chacune avec le cran de sa leçon : ils s'allument l'un après l'autre
	const TArray<FBSTutorialGoal>& Goals = Model.GetGoals();
	const int32 Rows = FMath::Max((Goals.Num() + 1) / 2, 1);
	const float ColW = (R.Right() - 56.f - X) * 0.5f;
	for (int32 I = 0; I < Goals.Num(); ++I)
	{
		const EBSTutorialLesson Lesson = BSTutorial::LessonOf(Goals[I].Id);
		const FBSMenuColor Tint = Lesson == EBSTutorialLesson::Danger ? DangerTint : BSTutorial::LessonColor(Lesson);
		const float In = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.15f + 0.06f * static_cast<float>(I), 0.25f);
		const float Cx = X + ColW * static_cast<float>(I / Rows);
		const float Y = Face.Y + 250.f / static_cast<float>(Rows) * static_cast<float>(I % Rows);
		C.Box({Cx, Y + 10.f, 6.f, 30.f}, Tint.WithA(0.2f + 0.75f * In));
		if (In > 0.f && In < 1.f) { C.Glow({Cx, Y + 10.f, 6.f, 30.f}, 14.f, Tint.WithA(0.7f * (1.f - In))); }
		C.TextFit(Cx + 20.f, Y + 33.f, ColW - 36.f, Texts.Get(Goals[I].Label), BSMenuDraw::Body(22.f, Ink.WithA(0.35f + 0.65f * In)), 18.f);
	}
	DrawItems(C);
}

// ------------------------------------------------------------------------------------------- Autel des cartes

void FBSTutorialCards::Rebuild()
{
	TArray<FBSMenuItem> Items;
	const float Num = static_cast<float>(FMath::Max(Cards.Num(), 1));
	const float Gap = 36.f;
	const float W = FMath::Min(340.f, (Width - 96.f - Gap * (Num - 1.f)) / Num);
	float X = (Width - W * Num - Gap * (Num - 1.f)) * 0.5f;
	for (const FBSMenuPicked& Card : Cards)
	{
		FBSMenuItem It;
		It.Id = FString(TEXT("card.")) + Card.Id;
		It.Label = Card.Name;
		It.Kind = EBSMenuItemKind::Custom;
		It.Rect = {X, 372.f, W, 500.f};
		It.bEnabled = Chosen.IsEmpty();
		It.Note = Card.Description;
		Items.Add(It);
		X += W + Gap;
	}
	Items.Add(BSTutorialScreensDetail::Close(Texts, Env, {Width * 0.5f - 120.f, 938.f, 240.f, 52.f}));
	Page.Set(Items, Cards.Num() > 0 ? FString(TEXT("card.")) + Cards[Cards.Num() / 2].Id : FString(TEXT("close")));
}

void FBSTutorialCards::OnTick(float Dt)
{
	if (Chosen.IsEmpty() || bClosed)
	{
		return;
	}
	ChosenAge += Dt;
	if (ChosenAge >= (Env.bReduceMotion ? 0.25f : LeaveS))
	{
		bClosed = true;
		Emit(TEXT("close"));
	}
}

void FBSTutorialCards::OnAccept(const FBSMenuItem& Item)
{
	const FString Prefix(TEXT("card."));
	if (!Item.Id.StartsWith(Prefix))
	{
		OnBack();
		return;
	}
	Chosen = Item.Id.Mid(Prefix.Len(), Item.Id.Len() - Prefix.Len());
	Sound(EBSMenuSound::Accept);
	Emit(TEXT("card"), Chosen);
}

void FBSTutorialCards::OnBack()
{
	Sound(EBSMenuSound::Back);
	Emit(TEXT("close"));
}

void FBSTutorialCards::PaintCard(IBSMenuCanvas& C, const FBSMenuPicked& Card, const FBSMenuItem& Item, int32 Index) const
{
	using namespace BSTutorialScreensDetail;
	const bool bTaken = !Chosen.IsEmpty() && Card.Id == Chosen;
	const float Gone = Chosen.IsEmpty() || bTaken ? 0.f : FMath::Clamp(ChosenAge / 0.25f, 0.f, 1.f);
	const float In = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.1f + 0.08f * static_cast<float>(Index), 0.32f);
	const float G = bTaken ? 1.f : Item.Glow;
	const FBSMenuLayer Layer(C, In * (1.f - 0.85f * Gone), 0.f, 40.f * (1.f - In) - (Env.bReduceMotion ? 0.f : 12.f * G) + 30.f * Gone);
	const FBSMenuRect R = Item.Rect;
	const FBSMenuColor Tint = BSMenuRarity::Color(Card.Rarity);
	if (G > 0.01f)
	{
		C.Glow(R, 34.f, Tint.WithA(0.42f * G));
	}
	C.Box(R, InkGround.WithA(0.96f));
	C.Gradient(R, false, {{0.f, Tint.WithA(0.16f + 0.1f * G)}, {0.55f, Tint.WithA(0.02f)}, {1.f, Tint.WithA(0.08f)}});
	C.Frame(R, 2.f, Tint.WithA(0.6f + 0.4f * G));
	C.Frame(R.Grow(-8.f), 1.f, Tint.WithA(0.25f));
	const float Mid = R.X + R.W * 0.5f;
	const float Art = 184.f;
	C.Image(Card.Emblem, {Mid - Art * 0.5f, R.Y + 26.f, Art, Art}, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
	// Rareté : losanges, puis le mot
	const int32 Tier = RarityTier(Card.Rarity);
	BSMenuDraw::Pips(C, Mid - 58.f, R.Y + 246.f, Tier, 6, Tint);
	C.Text(Mid, R.Y + 274.f, BSMenuFormat::Upper(BSMenuRarity::Name(Card.Rarity)), BSMenuDraw::Label(18.f, Tint).Aligned(EBSMenuAlign::Center));
	const float Inner = R.W - 48.f;
	const FBSMenuTextStyle Name = BSMenuDraw::Title(33.f);
	const float NameW = FMath::Min(C.TextWidth(Card.Name, Name), Inner);
	C.TextFit(Mid - NameW * 0.5f, R.Y + 324.f, Inner, Card.Name, Name, 24.f);
	const FBSMenuTextStyle Text = BSMenuDraw::Body(21.f, Soft).Aligned(EBSMenuAlign::Center);
	C.Paragraph(Mid, R.Y + 364.f, Inner, Card.Description, Text, 29.f, 4);
	if (bTaken)
	{
		const float Flash = Env.bReduceMotion ? 0.f : FMath::Clamp(1.f - ChosenAge / 0.3f, 0.f, 1.f);
		C.Box(R, FBSMenuColor{1.f, 1.f, 1.f, (Env.bPhotosensitive ? 0.12f : 0.4f) * Flash});
	}
}

void FBSTutorialCards::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSTutorialScreensDetail;
	const float K = Enter(Env, Time);
	C.Box({0.f, 0.f, Width, IBSMenuCanvas::Height}, InkGround.WithA(0.8f * K));
	{
		const FBSMenuLayer Layer(C, K, 0.f, 14.f * (1.f - K));
		C.Text(Width * 0.5f, 150.f, T(TEXT("tuto.cards_title")), BSMenuDraw::Title(64.f).Aligned(EBSMenuAlign::Center));
		C.Gradient({Width * 0.5f - 300.f, 176.f, 600.f, 1.f}, true, {{0.f, Gold.WithA(0.f)}, {0.5f, Gold}, {1.f, Gold.WithA(0.f)}});
		const FBSMenuTextStyle Style = BSMenuDraw::Body(24.f, Ink).Aligned(EBSMenuAlign::Center);
		float Y = 222.f;
		for (const FString& Line : Lines)
		{
			Y = C.Paragraph(Width * 0.5f, Y, FMath::Min(1040.f, Width - 160.f), BSTutorial::CardPhrase(Texts, Line, bReserve, Env.bPad), Style, 33.f, 2) + 6.f;
		}
	}
	for (int32 I = 0; I < Cards.Num() && I < Page.Items.Num(); ++I)
	{
		PaintCard(C, Cards[I], Page.Items[I], I);
	}
	if (Chosen.IsEmpty())
	{
		DrawItems(C);
	}
}

// ------------------------------------------------------------------------------------------- Vestiaire

void FBSTutorialWardrobe::Rebuild()
{
	TArray<FBSMenuItem> Items;
	const float Num = static_cast<float>(FMath::Max(Catalog.Heroes.Num(), 1));
	const float Gap = 24.f;
	const float W = FMath::Min(360.f, (Width - 144.f - Gap * (Num - 1.f)) / Num);
	float X = (Width - W * Num - Gap * (Num - 1.f)) * 0.5f;
	for (const FBSMenuHero& H : Catalog.Heroes)
	{
		FBSMenuItem It;
		It.Id = FString(TEXT("hero.")) + H.Id;
		It.Label = H.Name;
		It.Kind = EBSMenuItemKind::Custom;
		It.Rect = {X, 236.f, W, 640.f};
		It.bEnabled = !H.bLocked;
		It.Note = H.bLocked ? H.LockText : H.Role;
		It.bOn = H.Id == Current;
		Items.Add(It);
		X += W + Gap;
	}
	Items.Add(BSTutorialScreensDetail::Close(Texts, Env, {Width * 0.5f - 120.f, 938.f, 240.f, 52.f}));
	Page.Set(Items, FString(TEXT("hero.")) + Current);
}

void FBSTutorialWardrobe::OnAccept(const FBSMenuItem& Item)
{
	const FString Prefix(TEXT("hero."));
	const FString Id = Item.Id.StartsWith(Prefix) ? Item.Id.Mid(Prefix.Len(), Item.Id.Len() - Prefix.Len()) : Current;
	if (Id == Current)
	{
		OnBack();
		return;
	}
	Sound(EBSMenuSound::HeroLock);
	Emit(TEXT("hero"), Id);
}

void FBSTutorialWardrobe::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSTutorialScreensDetail;
	const float K = Enter(Env, Time);
	C.Box({0.f, 0.f, Width, IBSMenuCanvas::Height}, InkGround.WithA(0.84f * K));
	const FBSMenuLayer Layer(C, K, 0.f, 14.f * (1.f - K));
	C.Text(Width * 0.5f, 142.f, BS_TR("Vestiaire"), BSMenuDraw::Title(64.f).Aligned(EBSMenuAlign::Center));
	C.Text(Width * 0.5f, 188.f, BS_TR("Changer de héros recommence la liste d'actions."), BSMenuDraw::Body(22.f).Aligned(EBSMenuAlign::Center));
	for (int32 I = 0; I < Catalog.Heroes.Num() && I < Page.Items.Num(); ++I)
	{
		const FBSMenuHero& H = Catalog.Heroes[I];
		const FBSMenuItem& It = Page.Items[I];
		const FBSMenuRect& R = It.Rect;
		const float G = It.Glow;
		const float Lit = H.bLocked ? 0.3f : 0.62f + 0.38f * FMath::Max(G, It.bOn ? 0.5f : 0.f);
		if (G > 0.01f)
		{
			C.Glow(R, 26.f, SteelLight.WithA(0.26f * G));
		}
		// Le fond du peintre suit la lumière de l'illustration : aucune couture sur les côtés
		C.Box(R, FBSMenuColor{H.Ground.R * Lit, H.Ground.G * Lit, H.Ground.B * Lit, 1.f});
		// En pied, cadré par la largeur, les bottes au ras du nom
		const FBSMenuPoint Size = C.ImageSize(H.Art);
		if (Size.X > 0.f && H.ArtUv.H > 0.f)
		{
			const float ArtH = R.H - 118.f;
			const float ArtW = ArtH * (H.ArtUv.W * Size.X) / (H.ArtUv.H * Size.Y);
			const float Cut = FMath::Min(R.W / ArtW, 1.f);
			const float DrawW = ArtW * Cut;
			C.Image(H.Art, {R.X + (R.W - DrawW) * 0.5f, R.Y + 8.f, DrawW, ArtH}, {H.ArtUv.X + H.ArtUv.W * (1.f - Cut) * 0.5f, H.ArtUv.Y, H.ArtUv.W * Cut, H.ArtUv.H},
				FBSMenuColor{Lit, Lit, Lit, 1.f});
			// Comme à l'accueil : débris des voisins de la planche et bords coupés fondus dans le fond du peintre
			const FBSMenuColor Back{H.Ground.R * Lit, H.Ground.G * Lit, H.Ground.B * Lit, 1.f};
			const float Left = R.X + (R.W - DrawW) * 0.5f;
			const float FullLeft = Left - ArtW * (1.f - Cut) * 0.5f;
			const float Kx = ArtW / H.ArtUv.W;
			const float Ky = ArtH / H.ArtUv.H;
			for (const FBSMenuRect& Part : H.HideUv)
			{
				const float From = FullLeft + (Part.X - H.ArtUv.X) * Kx;
				const float HideL = FMath::Max(From, R.X);
				const float HideR = FMath::Min(From + Part.W * Kx, R.Right());
				if (HideR - HideL < 1.f)
				{
					continue;
				}
				const float Ramp = FMath::Min(22.f * ArtH / 965.f / (HideR - HideL), 0.4f);
				C.Gradient({HideL, R.Y + 8.f + (Part.Y - H.ArtUv.Y) * Ky, HideR - HideL, Part.H * Ky}, true,
					{{0.f, Back.WithA(0.f)}, {Ramp, Back}, {1.f - Ramp, Back}, {1.f, Back.WithA(0.f)}});
			}
			const float Feather = DrawW * 0.12f;
			C.Gradient({Left - 1.f, R.Y + 8.f, Feather, ArtH}, true, {{0.f, Back}, {1.f, Back.WithA(0.f)}});
			C.Gradient({Left + DrawW - Feather + 1.f, R.Y + 8.f, Feather, ArtH}, true, {{0.f, Back.WithA(0.f)}, {1.f, Back}});
		}
		C.Gradient({R.X, R.Bottom() - 260.f, R.W, 160.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.92f)}});
		C.Box({R.X, R.Bottom() - 100.f, R.W, 100.f}, InkGround.WithA(0.92f));
		C.Frame(R, G > 0.5f ? 2.f : 1.f, G > 0.01f ? SteelLight.WithA(0.3f + 0.7f * G) : Steel.WithA(0.25f));
		C.Box({R.X, R.Bottom() - 4.f, R.W, 4.f}, H.Color.WithA(0.45f + 0.55f * G));
		const float Mid = R.X + R.W * 0.5f;
		const FBSMenuTextStyle Name = BSMenuDraw::Title(36.f);
		const float NameW = FMath::Min(C.TextWidth(H.Name, Name), R.W - 32.f);
		C.TextFit(Mid - NameW * 0.5f, R.Bottom() - 62.f, R.W - 32.f, H.Name, Name, 24.f);
		const FBSMenuTextStyle Role = BSMenuDraw::Body(19.f, Soft);
		const float RoleW = FMath::Min(C.TextWidth(It.Note, Role), R.W - 32.f);
		C.TextFit(Mid - RoleW * 0.5f, R.Bottom() - 28.f, R.W - 32.f, It.Note, Role);
		if (It.bOn)
		{
			const FString Tag = BS_TR("Actuel");
			const FBSMenuTextStyle Style = BSMenuDraw::Strong(18.f, InkGround);
			const float TagW = C.TextWidth(Tag, Style) + 24.f;
			C.Box({R.X, R.Y, TagW, 32.f}, SteelLight);
			FBSMenuTextStyle Flat = Style;
			Flat.Shadow = 0.f;
			C.Text(R.X + 12.f, R.Y + 22.f, Tag, Flat);
		}
	}
	DrawItems(C);
}
