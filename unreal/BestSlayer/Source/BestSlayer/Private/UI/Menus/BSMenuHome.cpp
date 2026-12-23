#include "UI/Menus/BSMenuHome.h"

#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuSeed.h"

namespace BSMenuHomeDetail
{
	/** « Deux réapparitions. La partie… » : la première phrase tient dans une case, le reste se lit dessous. */
	FString FirstSentence(const FString& Text)
	{
		for (int32 I = 0; I + 1 < Text.Len(); ++I)
		{
			if (Text.Mid(I, 2) == FString(TEXT(". ")))
			{
				return Text.Mid(0, I);
			}
		}
		return Text;
	}

	using namespace BSMenuTint;

	constexpr float Margin = 132.f;
	constexpr float MenuW = 470.f;
	constexpr float LaunchFadeS = 0.4f;
	constexpr float SlideS = 0.42f;
	constexpr float CrossS = 0.26f;

	FBSMenuItem Make(const TCHAR* Id, const FString& Label, EBSMenuItemKind Kind, const FBSMenuRect& R)
	{
		FBSMenuItem It;
		It.Id = Id;
		It.Label = Label;
		It.Kind = Kind;
		It.Rect = R;
		return It;
	}

	bool Is(const FString& Id, const TCHAR* Name)
	{
		return Id == FString(Name);
	}

	/** Emblème peint de la pièce : emblem_<héros>.png pour l'attaque, puis _skill, _passive, _ultimate. */
	FString Emblem(const FString& Hero, const FString& Piece)
	{
		return FString(TEXT("cards/emblem_")) + Hero + FString(TEXT("_")) + Piece + FString(TEXT(".png"));
	}
}

FBSMenuHome::FBSMenuHome(const FBSMenuCatalog& InCatalog, const FBSMenuProfile& InProfile, EBSMenuHomePhase Start)
	: FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog), Profile(InProfile), Launch(InProfile.Last), Phase(Start), FirstPhase(Start)
{
	// Dernière partie choisie ; ce qui n'existe plus ou n'est pas encore jouable retombe sur la valeur du jeu
	const int32 H = Catalog.HeroIndex(Launch.Hero);
	HeroIndex = H >= 0 && !Catalog.Heroes[H].bLocked ? H : 0;
	Launch.Hero = Catalog.Heroes[HeroIndex].Id;
	auto Pick = [](const TArray<FBSMenuChoice>& List, const FString& Wanted, const FString& Default)
	{
		FString First;
		for (const FString& Id : TArray<FString>{Wanted, Default})
		{
			for (const FBSMenuChoice& C : List)
			{
				if (!C.bLocked && First.IsEmpty())
				{
					First = C.Id;
				}
				if (C.Id == Id && !C.bLocked)
				{
					return Id;
				}
			}
		}
		return First;
	};
	Launch.Map = Pick(Catalog.Maps, Launch.Map, Catalog.DefaultMap);
	Launch.Mode = Pick(Catalog.Modes, Launch.Mode, Catalog.DefaultMode);
	Launch.Difficulty = Pick(Catalog.Difficulties, Launch.Difficulty, Catalog.DefaultDifficulty);
	// Une graine ne se garde jamais d'une partie à l'autre : elle serait rejouée sans que le joueur le sache
	Launch.SeedText = FString();
	Launch.Seed = 0;
}

void FBSMenuHome::Rebuild()
{
	TArray<FBSMenuItem> Items;
	FString Default;
	if (Phase == EBSMenuHomePhase::Main)
	{
		BuildMain(Items);
		Default = !Profile.CanResume() ? (Profile.Games > 0 || Catalog.HiddenEntries.Contains(TEXT("tutorial")) ? TEXT("play") : TEXT("tutorial")) : TEXT("resume");
	}
	else if (Phase == EBSMenuHomePhase::Hero)
	{
		BuildHero(Items);
		Default = FString(TEXT("hero:")) + CurrentHero().Id;
	}
	else
	{
		BuildSetup(Items);
		Default = TEXT("launch");
	}
	Page.Set(Items, Default);
}

void FBSMenuHome::BuildMain(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuHomeDetail;
	auto Shown = [this](const TCHAR* Id) { return !Catalog.HiddenEntries.Contains(FString(Id)); };
	float Y = 352.f;
	auto Entry = [&](const TCHAR* Id, const FString& Label, const FString& Note = FString())
	{
		if (Shown(Id))
		{
			FBSMenuItem It = Make(Id, Label, EBSMenuItemKind::Entry, {Margin - 24.f, Y, MenuW, Note.IsEmpty() ? 58.f : 78.f});
			It.Note = Note;
			Out.Add(It);
			Y += It.Rect.H + 4.f;
		}
	};
	if (!Profile.Suspended.IsEmpty())
	{
		const auto NameIn = [](const TArray<FBSMenuChoice>& Choices, const FString& Wanted)
		{
			for (const FBSMenuChoice& C : Choices)
			{
				if (C.Id == Wanted) { return C.Label; }
			}
			return FString();
		};
		const FString Place = NameIn(Catalog.Maps, Profile.SuspendedMap);
		const FString Level = NameIn(Catalog.Difficulties, Profile.SuspendedDifficulty);
		FBSMenuItem It = Make(TEXT("resume"), TEXT("Reprendre la partie"), EBSMenuItemKind::Entry, {Margin - 24.f, Y, MenuW, 78.f});
		It.Note = Profile.Suspended;
		It.More = !Profile.CanResume() ? Profile.SuspendedWhy
			: Place + (Place.IsEmpty() || Level.IsEmpty() ? FString() : FString(TEXT("  ·  "))) + Level;
		It.bEnabled = Profile.CanResume();
		It.Rect.H += It.More.IsEmpty() ? 0.f : 24.f;
		Out.Add(It);
		Y += It.Rect.H + 4.f;
	}
	Entry(TEXT("play"), T(TEXT("menu.new_game")));
	Entry(TEXT("tutorial"), T(TEXT("menu.tutorial")));
	Entry(TEXT("hub"), T(TEXT("menu.hub")));
	Entry(TEXT("options"), T(TEXT("pause.options")));
	Entry(TEXT("quit"), T(TEXT("pause.quit")));
	// Entrées secondaires, deux par ligne sous un filet
	Y += 34.f;
	int32 Column = 0;
	auto Minor = [&](const TCHAR* Id, const FString& Label, const FString& Tag = FString())
	{
		if (Shown(Id))
		{
			FBSMenuItem It = Make(Id, Label, EBSMenuItemKind::Minor, {Margin - 24.f + 264.f * static_cast<float>(Column % 2), Y + 50.f * static_cast<float>(Column / 2), 252.f, 46.f});
			It.Tag = Tag;
			Out.Add(It);
			++Column;
		}
	};
	Minor(TEXT("court"), T(TEXT("menu.court")));
	Minor(TEXT("credits"), T(TEXT("menu.credits")));
	Minor(TEXT("practice"), T(TEXT("menu.practice")), T(TEXT("menu.practice_tag")));
}

void FBSMenuHome::BuildHero(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuHomeDetail;
	const float H = IsNarrow() ? 148.f : 104.f;
	float Y = 540.f - (H + 10.f) * 0.5f * static_cast<float>(Catalog.Heroes.Num());
	for (const FBSMenuHero& Hero : Catalog.Heroes)
	{
		FBSMenuItem It = Make(TEXT(""), Hero.Name, EBSMenuItemKind::Custom, {72.f, Y, ListRight() - 72.f, H});
		It.Id = FString(TEXT("hero:")) + Hero.Id;
		It.Note = Hero.bLocked ? Hero.LockText : Hero.Role;
		It.bOn = Hero.Id == CurrentHero().Id;
		Out.Add(It);
		Y += H + 10.f;
	}
	const FBSMenuRect S = SheetRect();
	FBSMenuItem Choose = Make(TEXT("choose"), CurrentHero().bLocked ? CurrentHero().LockText : FString(TEXT("Choisir")), EBSMenuItemKind::Primary,
		{S.X + 32.f, 948.f, S.W - 64.f, 68.f});
	Choose.bEnabled = !CurrentHero().bLocked;
	Out.Add(Choose);
}

void FBSMenuHome::BuildSetup(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuHomeDetail;
	const float W = FMath::Min(900.f, Width - 640.f);
	const float X = Width - 72.f - W;
	const float Gap = 14.f;
	const float TileW = (W - Gap) * 0.5f;
	const float TileH = 160.f;
	for (int32 I = 0; I < Catalog.Maps.Num(); ++I)
	{
		const FBSMenuChoice& M = Catalog.Maps[I];
		FBSMenuItem It = Make(TEXT(""), M.Label, EBSMenuItemKind::Custom,
			{X + (TileW + Gap) * static_cast<float>(I % 2), 186.f + (TileH + Gap) * static_cast<float>(I / 2), TileW, TileH});
		It.Id = FString(TEXT("map:")) + M.Id;
		It.Note = FString(TEXT("Bientôt disponible")) + (M.Tag.IsEmpty() ? FString() : FString(TEXT("  ·  ")) + M.Tag);
		It.bEnabled = !M.bLocked;
		It.bOn = M.Id == Launch.Map;
		Out.Add(It);
	}
	auto Segments = [&](const TCHAR* Prefix, const TArray<FBSMenuChoice>& List, const FString& Chosen, float Y)
	{
		const float N = static_cast<float>(FMath::Max(List.Num(), 1));
		const float SW = (W - Gap * (N - 1.f)) / N;
		for (int32 I = 0; I < List.Num(); ++I)
		{
			FBSMenuItem It = Make(TEXT(""), List[I].Label, EBSMenuItemKind::Segment, {X + (SW + Gap) * static_cast<float>(I), Y, SW, 74.f});
			It.Id = FString(Prefix) + List[I].Id;
			It.Note = List[I].bLocked ? FString(TEXT("Bientôt disponible")) : FirstSentence(List[I].Sub);
			It.bEnabled = !List[I].bLocked;
			It.bOn = List[I].Id == Chosen;
			Out.Add(It);
		}
	};
	Segments(TEXT("mode:"), Catalog.Modes, Launch.Mode, 574.f);
	Segments(TEXT("difficulty:"), Catalog.Difficulties, Launch.Difficulty, 700.f);
	FBSMenuItem Seed = Make(TEXT("seed"), T(TEXT("menu.seed")), EBSMenuItemKind::Field, {X, 868.f, W, 50.f});
	Seed.Value = Launch.SeedText;
	Seed.Note = T(TEXT("hub.vide_au_hasard_code"));
	Seed.bOn = bTyping;
	Out.Add(Seed);
	FBSMenuItem Go2 = Make(TEXT("launch"), FString(TEXT("Lancer la partie")), EBSMenuItemKind::Primary, {X, 948.f, W, 68.f});
	Out.Add(Go2);
}

void FBSMenuHome::Go(EBSMenuHomePhase Next)
{
	EndTyping();
	Phase = Next;
	PhaseT = Env.bReduceMotion ? 10.f : 0.f;
	bCombos = false;
	const FString Return = Next == EBSMenuHomePhase::Main ? FString(TEXT("play")) : FString();
	Page.Items.Reset();
	Page.Focus = -1;
	Rebuild();
	if (!Return.IsEmpty())
	{
		Page.SetFocus(Return);
	}
}

void FBSMenuHome::ShowHero(int32 Index)
{
	if (Index == HeroIndex || !Catalog.Heroes.IsValidIndex(Index))
	{
		return;
	}
	LastHeroIndex = HeroIndex;
	HeroIndex = Index;
	HeroT = Env.bReduceMotion ? 1.f : 0.f;
	Rebuild();
	Sound(EBSMenuSound::HeroFocus);
}

void FBSMenuHome::OnTick(float Dt)
{
	PhaseT += Dt;
	HeroT = FMath::Min(HeroT + Dt / BSMenuHomeDetail::CrossS, 1.f);
	const float Goal = Phase == EBSMenuHomePhase::Setup ? 1.f : 0.f;
	const float Step = Env.bReduceMotion || Phase == EBSMenuHomePhase::Main ? 1.f : Dt / BSMenuHomeDetail::SlideS;
	Slide = Slide < Goal ? FMath::Min(Slide + Step, Goal) : FMath::Max(Slide - Step, Goal);
	if (LaunchT >= 0.f)
	{
		const bool bBefore = LaunchT < BSMenuHomeDetail::LaunchFadeS;
		LaunchT += Dt;
		if (bBefore && LaunchT >= BSMenuHomeDetail::LaunchFadeS)
		{
			Emit(TEXT("launch"));
		}
	}
}

void FBSMenuHome::OnFocus(const FBSMenuItem& Item)
{
	if (Item.Id.StartsWith(TEXT("hero:")))
	{
		ShowHero(Catalog.HeroIndex(Item.Id.Mid(5, Item.Id.Len() - 5)));
		return;
	}
	if (bTyping && !BSMenuHomeDetail::Is(Item.Id, TEXT("seed")))
	{
		EndTyping();
	}
	Sound(EBSMenuSound::Focus);
}

bool FBSMenuHome::OnInput(EBSMenuInput In)
{
	// L'entrée en scène ne fait jamais attendre : la première commande la termine et agit
	bIntroSkipped = true;
	if (LaunchT >= 0.f)
	{
		return true;
	}
	if (bTyping)
	{
		if (In == EBSMenuInput::Accept || In == EBSMenuInput::Back)
		{
			EndTyping();
			Sound(EBSMenuSound::Accept);
			return true;
		}
		if (In == EBSMenuInput::Erase)
		{
			if (Launch.SeedText.Len() > 0)
			{
				Launch.SeedText = Launch.SeedText.Mid(0, Launch.SeedText.Len() - 1);
				bSeedOk = true;
				Rebuild();
			}
			return true;
		}
		if (In == EBSMenuInput::Up || In == EBSMenuInput::Down)
		{
			EndTyping();
			return false;
		}
		return true;
	}
	if (Phase == EBSMenuHomePhase::Hero && In == EBSMenuInput::Details)
	{
		bCombos = !bCombos;
		Sound(EBSMenuSound::Mode);
		return true;
	}
	return false;
}

void FBSMenuHome::Typed(const FString& Text)
{
	if (!bTyping)
	{
		return;
	}
	Launch.SeedText = (Launch.SeedText + Text).Mid(0, 40);
	bSeedOk = true;
	Rebuild();
}

void FBSMenuHome::EndTyping()
{
	if (!bTyping)
	{
		return;
	}
	bTyping = false;
	bSeedOk = BSMenuSeed::Parse(Launch.SeedText).bOk;
	Rebuild();
}

void FBSMenuHome::OnAccept(const FBSMenuItem& Item)
{
	using namespace BSMenuHomeDetail;
	const FString& Id = Item.Id;
	auto After = [&Id](int32 N) { return Id.Mid(N, Id.Len() - N); };
	if (Is(Id, TEXT("play")))
	{
		Sound(EBSMenuSound::Accept);
		Go(EBSMenuHomePhase::Hero);
	}
	else if (Id.StartsWith(TEXT("hero:")) || Is(Id, TEXT("choose")))
	{
		if (Id.StartsWith(TEXT("hero:")))
		{
			// Un clic sur un autre héros le montre ; un second clic le choisit
			const int32 Index = Catalog.HeroIndex(After(5));
			if (Index != HeroIndex)
			{
				ShowHero(Index);
				return;
			}
		}
		if (CurrentHero().bLocked)
		{
			Sound(EBSMenuSound::Refuse);
			return;
		}
		Launch.Hero = CurrentHero().Id;
		Sound(EBSMenuSound::HeroLock);
		if (bWardrobe)
		{
			Emit(TEXT("wear_hero"), Launch.Hero);
			return;
		}
		Go(EBSMenuHomePhase::Setup);
	}
	else if (Id.StartsWith(TEXT("map:")))
	{
		Launch.Map = After(4);
		Sound(EBSMenuSound::Mode);
		Rebuild();
	}
	else if (Id.StartsWith(TEXT("mode:")))
	{
		Launch.Mode = After(5);
		Sound(EBSMenuSound::Mode);
		Rebuild();
	}
	else if (Id.StartsWith(TEXT("difficulty:")))
	{
		Launch.Difficulty = After(11);
		Sound(EBSMenuSound::Mode);
		Rebuild();
	}
	else if (Is(Id, TEXT("seed")))
	{
		bTyping = true;
		Sound(EBSMenuSound::Accept);
		Rebuild();
	}
	else if (Is(Id, TEXT("launch")))
	{
		const FBSMenuSeedResult Seed = BSMenuSeed::Parse(Launch.SeedText);
		bSeedOk = Seed.bOk;
		if (!Seed.bOk)
		{
			Sound(EBSMenuSound::Refuse);
			Page.SetFocus(TEXT("seed"));
			return;
		}
		Launch.Seed = Seed.Master;
		if (Profile.CanResume())
		{
			Ask(FString(TEXT("Lancer une nouvelle partie ?")), T(TEXT("hub.la_partie_suspendue_sera")), T(TEXT("hub.lancer_quand_meme")), T(TEXT("confirm.cancel")), {TEXT("launch.force"), FString()});
			return;
		}
		StartLaunch();
	}
	else
	{
		Sound(EBSMenuSound::Accept);
		Emit(Id);
	}
}

void FBSMenuHome::OnConfirmed(const FBSMenuEvent& E)
{
	if (E.Id == FString(TEXT("launch.force")))
	{
		StartLaunch();
		return;
	}
	Events.Add(E);
}

void FBSMenuHome::StartLaunch()
{
	Sound(EBSMenuSound::HeroLock);
	LaunchT = 0.f;
}

void FBSMenuHome::OnBack()
{
	if (Phase == EBSMenuHomePhase::Main)
	{
		return;
	}
	Sound(EBSMenuSound::Back);
	if (Phase == FirstPhase)
	{
		Emit(TEXT("close"));
		return;
	}
	Go(Phase == EBSMenuHomePhase::Setup ? EBSMenuHomePhase::Hero : EBSMenuHomePhase::Main);
}

float FBSMenuHome::EntryAlpha(int32 Index) const
{
	if (bIntroSkipped || Env.bReduceMotion || Env.bPhotosensitive)
	{
		return 1.f;
	}
	return BSMenuDraw::Ease(PhaseT, 0.12f + 0.045f * static_cast<float>(Index), 0.2f);
}

void FBSMenuHome::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuHomeDetail;
	if (Phase == EBSMenuHomePhase::Main)
	{
		PaintMain(C);
	}
	else
	{
		PaintArt(C);
		if (Phase == EBSMenuHomePhase::Hero)
		{
			PaintHero(C);
		}
		else
		{
			PaintSetup(C);
		}
	}
	PaintHints(C);
	if (LaunchT >= 0.f)
	{
		C.Box({0.f, 0.f, C.Width(), IBSMenuCanvas::Height}, FBSMenuColor{0.f, 0.f, 0.f, FMath::Min(LaunchT / LaunchFadeS, 1.f)});
	}
}

void FBSMenuHome::PaintMain(IBSMenuCanvas& C) const
{
	using namespace BSMenuHomeDetail;
	const float W = C.Width();
	C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, InkGround);
	// Très lent recul de la peinture : l'écran respire sans rien faire bouger sous le texte
	const float Breath = Env.bReduceMotion ? 0.f : 0.5f - 0.5f * FMath::Cos(Time * 0.09f);
	const float Over = 26.f * Breath;
	C.ImageCover(TEXT("astral/bg_accueil.jpg"), {-Over, -Over * 0.6f, W + 2.f * Over, IBSMenuCanvas::Height + 1.2f * Over}, {0.62f, 0.5f}, FBSMenuColor{});
	C.Gradient({0.f, 0.f, W * 0.52f, IBSMenuCanvas::Height}, true,
		{{0.f, InkGround.WithA(0.9f)}, {0.5f, InkGround.WithA(0.66f)}, {1.f, InkGround.WithA(0.f)}});
	C.Gradient({0.f, 820.f, W, 260.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.82f)}});
	const float Logo = bIntroSkipped || Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(PhaseT, 0.f, 0.35f);
	{
		const FBSMenuLayer Layer(C, Logo);
		C.Image(TEXT("astral/title.png"), {Margin - 28.f, 112.f, 560.f, 187.f}, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
	}
	float RuleY = 0.f;
	for (int32 I = 0; I < Page.Items.Num(); ++I)
	{
		const FBSMenuItem& It = Page.Items[I];
		const float A = EntryAlpha(I);
		const FBSMenuLayer Layer(C, A, -14.f * (1.f - A));
		BSMenuDraw::Item(C, It, I == Page.Focus, Time);
		if (It.Kind == EBSMenuItemKind::Minor && RuleY <= 0.f)
		{
			RuleY = It.Rect.Y - 18.f;
			BSMenuDraw::Rule(C, Margin, RuleY, 516.f, Steel.WithA(0.4f));
		}
	}
	const float Foot = 1080.f - 26.f;
	if (Profile.Games > 0)
	{
		const FString Line = Texts.Format(TEXT("menu.parties_victoires_eliminations_meilleur"),
			{FString::FromInt(Profile.Games), FString::FromInt(Profile.Victories), BSMenuFormat::GroupDigits(Profile.Kills), BSMenuFormat::ClockOrDash(Profile.BestTime),
				FString::FromInt(Profile.BestLevel)});
		C.Text(Margin, Foot, Line, BSMenuDraw::Body(18.f, Dim));
	}
}

void FBSMenuHome::PaintArt(IBSMenuCanvas& C) const
{
	using namespace BSMenuHomeDetail;
	const float W = C.Width();
	const float SlideK = BSMenuDraw::Ease(Slide, 0.f, 1.f);
	auto Backdrop = [&](const FBSMenuHero& H, float Alpha)
	{
		const FBSMenuLayer Layer(C, Alpha);
		// Le fond de studio du tableau s'étend à tout l'écran : aucun bord d'image visible
		C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, H.Ground);
		// Lumière du héros derrière lui, très basse : elle dit sa couleur sans repeindre l'écran
		const FBSMenuPoint Size = C.ImageSize(H.Art);
		if (Size.X <= 0.f || H.ArtUv.H <= 0.f)
		{
			return;
		}
		const float Aspect = (H.ArtUv.W * Size.X) / (H.ArtUv.H * Size.Y);
		// Entre la liste et la fiche, bords fondus compris : le portrait rapetisse plutôt que de passer sous un texte
		constexpr float FeatherShare = 0.09f;
		const float SheetLeft = SheetRect().X;
		const float Room = SheetLeft + 24.f - ListRight();
		const float FullW = IBSMenuCanvas::Height * Aspect;
		const float Fit = FMath::Min(Room / (FullW * (1.f - 2.f * FeatherShare)), IsNarrow() ? 0.86f : 1.f); // étroit : la tête reste sous le titre
		const float Scale = Fit + (1.f - Fit) * SlideK;
		const float ArtH = IBSMenuCanvas::Height * Scale;
		const float ArtW = ArtH * Aspect;
		const float Center = ListRight() + Room * 0.5f;
		const float SetupCenter = FMath::Min(FullW * 0.5f + 24.f, (W - 72.f - FMath::Min(900.f, W - 640.f)) * 0.5f);
		const float X = Center + (SetupCenter - Center) * SlideK - ArtW * 0.5f + 24.f * (1.f - Alpha) - 40.f * SlideK * FMath::Clamp((1800.f - W) / 200.f, 0.f, 1.f);
		// Posé sur le même sol : c'est le haut qui descend
		const FBSMenuRect R{X, IBSMenuCanvas::Height - ArtH, ArtW, ArtH};
		C.Image(H.Art, R, H.ArtUv, FBSMenuColor{});
		for (const FBSMenuRect& Part : H.HideUv)
		{
			const float Kx = R.W / H.ArtUv.W;
			const float Ky = R.H / H.ArtUv.H;
			const FBSMenuRect Hide{R.X + (Part.X - H.ArtUv.X) * Kx, R.Y + (Part.Y - H.ArtUv.Y) * Ky, Part.W * Kx, Part.H * Ky};
			const float Ramp = FMath::Min(22.f * R.H / 965.f / Hide.W, 0.4f);
			C.Gradient(Hide, true, {{0.f, H.Ground.WithA(0.f)}, {Ramp, H.Ground}, {1.f - Ramp, H.Ground}, {1.f, H.Ground.WithA(0.f)}});
		}
		const float Feather = ArtW * FeatherShare;
		if (Scale < 1.f) { C.Gradient({R.X - 1.f, R.Y - 1.f, ArtW + 2.f, ArtH * 0.05f}, false, {{0.f, H.Ground}, {1.f, H.Ground.WithA(0.f)}}); }
		C.Gradient({R.X - 1.f, R.Y, Feather, ArtH}, true, {{0.f, H.Ground}, {1.f, H.Ground.WithA(0.f)}});
		C.Gradient({R.Right() - Feather + 1.f, R.Y, Feather, ArtH}, true, {{0.f, H.Ground.WithA(0.f)}, {1.f, H.Ground}});
	};
	if (LastHeroIndex >= 0 && HeroT < 1.f)
	{
		Backdrop(Catalog.Heroes[LastHeroIndex], 1.f);
	}
	Backdrop(CurrentHero(), BSMenuDraw::Ease(HeroT, 0.f, 1.f));
	// Vignette : les bords portent le texte, le héros reste en pleine lumière
	C.Gradient({0.f, 0.f, W * 0.34f, IBSMenuCanvas::Height}, true, {{0.f, InkGround.WithA(0.72f * (1.f - 0.5f * SlideK))}, {1.f, InkGround.WithA(0.f)}});
	C.Gradient({W * 0.52f, 0.f, W * 0.48f, IBSMenuCanvas::Height}, true, {{0.f, InkGround.WithA(0.f)}, {0.5f, InkGround.WithA(0.72f)}, {1.f, InkGround.WithA(0.86f)}});
	C.Gradient({0.f, 800.f, W, 280.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.78f)}});
	// Réglages : le nom du héros se pose sur ses bottes, il lui faut un sol sombre
	// (sur toute la largeur : arrêté en chemin, il laisserait une couture sous la colonne de droite)
	C.Gradient({0.f, 800.f, W, 120.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.6f * SlideK)}});
	C.Box({0.f, 920.f, W, 160.f}, InkGround.WithA(0.6f * SlideK));
	const float In = BSMenuDraw::Ease(PhaseT, 0.f, 0.3f);
	if (FirstPhase == EBSMenuHomePhase::Main && Phase == EBSMenuHomePhase::Hero && In < 1.f)
	{
		C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, InkGround.WithA(1.f - In));
	}
}

void FBSMenuHome::PaintHero(IBSMenuCanvas& C) const
{
	using namespace BSMenuHomeDetail;
	const float A = BSMenuDraw::Ease(PhaseT, 0.05f, 0.3f);
	{
		const FBSMenuLayer Layer(C, A, -24.f * (1.f - A));
		C.Text(72.f, 118.f, FString(TEXT("Choix du héros")), BSMenuDraw::Title(52.f));
		for (const FBSMenuItem& It : Page.Items)
		{
			if (It.Kind != EBSMenuItemKind::Custom)
			{
				continue;
			}
			const FBSMenuHero& H = Catalog.Heroes[Catalog.HeroIndex(It.Id.Mid(5, It.Id.Len() - 5))];
			const FBSMenuRect& R = It.Rect;
			const float On = It.bOn ? 1.f : 0.f;
			const float G = FMath::Max(It.Glow, On);
			C.Box(R, InkGround.WithA(0.42f + 0.2f * G));
			C.Gradient(R, true, {{0.f, H.Color.WithA(0.16f * G)}, {1.f, H.Color.WithA(0.f)}});
			C.Frame(R, 1.f, Steel.WithA(0.12f + 0.3f * G));
			C.Box({R.X, R.Y, 3.f, R.H}, H.Color.WithA(0.3f + 0.65f * G));
			if (IsNarrow())
			{
				// Vignette : le visage plein cadre, le nom posé en bas, sur deux lignes s'il le faut
				C.Image(H.Art, {R.X + 3.f, R.Y + 1.f, R.W - 4.f, R.H - 2.f}, H.FaceUv, FBSMenuColor{1.f, 1.f, 1.f, H.bLocked ? 0.4f : 0.62f + 0.38f * G});
				C.Gradient({R.X + 3.f, R.Y + R.H * 0.4f, R.W - 4.f, R.H * 0.6f - 1.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.95f)}});
				const FBSMenuTextStyle Name = BSMenuDraw::Strong(20.f, Ink.WithA(0.75f + 0.25f * G));
				const int32 Rows = FMath::Min(C.Wrap(H.Name, Name, R.W - 24.f).Num(), 2);
				C.Paragraph(R.X + 14.f, R.Bottom() - 14.f - 23.f * static_cast<float>(Rows - 1), R.W - 24.f, H.Name, Name, 23.f, 2);
				if (It.bOn) { C.Frame(R, 2.f, SteelLight.WithA(0.9f)); }
				continue;
			}
			C.Image(H.Art, {R.X + 3.f, R.Y + 1.f, R.H - 2.f, R.H - 2.f}, H.FaceUv, FBSMenuColor{1.f, 1.f, 1.f, H.bLocked ? 0.35f : 0.62f + 0.38f * G});
			C.TextFit(R.X + R.H + 20.f, R.Y + 50.f, R.W - R.H - 32.f, H.Name, BSMenuDraw::Title(35.f, Ink.WithA(0.72f + 0.28f * G)), 24.f);
			C.TextFit(R.X + R.H + 20.f, R.Y + 78.f, R.W - R.H - 32.f, It.Note, BSMenuDraw::Body(18.f, H.bLocked ? Steel : Dim));
		}
	}
	const float S = BSMenuDraw::Ease(PhaseT, 0.12f, 0.32f);
	const FBSMenuLayer Layer(C, S, 36.f * (1.f - S));
	PaintSheet(C, SheetRect());
	for (const FBSMenuItem& It : Page.Items)
	{
		BSMenuDraw::Item(C, It, false, Time);
	}
}

void FBSMenuHome::PaintSheet(IBSMenuCanvas& C, const FBSMenuRect& R) const
{
	using namespace BSMenuHomeDetail;
	const FBSMenuHero& H = CurrentHero();
	const float X = R.X + 32.f;
	const float W = R.W - 64.f;
	const float Swap = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(HeroT, 0.f, 1.f);
	const FBSMenuLayer Layer(C, 0.25f + 0.75f * Swap, 14.f * (1.f - Swap));
	C.TextFit(X, 128.f, W, H.Name, BSMenuDraw::Title(88.f), 48.f);
	C.TextFit(X, 178.f, W, H.Style, BSMenuDraw::Body(21.f, Soft));
	BSMenuDraw::Pips(C, X, 214.f, H.Difficulty, 3, H.Color);
	C.Text(X + 72.f, 214.f, H.DifficultyText, BSMenuDraw::Strong(20.f, Soft));
	// Trois jauges : la part du meilleur héros du roster
	const float CellW = (W - 40.f) / 3.f;
	for (int32 I = 0; I < H.Stats.Num(); ++I)
	{
		const float SX = X + (CellW + 20.f) * static_cast<float>(I);
		C.Text(SX, 258.f, H.Stats[I].Label, BSMenuDraw::Body(18.f, Dim));
		C.Text(SX + CellW, 258.f, H.Stats[I].Value, BSMenuDraw::Number(20.f).Aligned(EBSMenuAlign::Right));
		BSMenuDraw::Bar(C, {SX, 270.f, CellW, 6.f}, H.Stats[I].Ratio * Swap, H.Color.WithA(0.9f));
	}
	float Y = 322.f;
	if (bCombos)
	{
		BSMenuDraw::Section(C, X, Y, W, T(TEXT("pause.combos")));
		Y += 44.f;
		for (const FBSMenuCombo& Combo : H.Combos)
		{
			if (Y > 890.f)
			{
				break;
			}
			C.TextFit(X, Y, W, Combo.Name, BSMenuDraw::Title(28.f), 22.f);
			C.TextFit(X, Y + 27.f, W, Combo.Input, BSMenuDraw::Strong(19.f, Steel));
			Y = C.Paragraph(X, Y + 53.f, W, Combo.Effect, BSMenuDraw::Body(19.f, Soft), 25.f, 2) + 18.f;
		}
		return;
	}
	BSMenuDraw::Section(C, X, Y, W, FString(TEXT("Kit")));
	Y += 18.f;
	for (const FBSMenuKitPiece& Piece : H.Kit)
	{
		C.Box({X, Y, 64.f, 64.f}, FBSMenuColor{0.f, 0.f, 0.f, 0.4f});
		C.Image(Emblem(H.Id, Piece.Piece), {X + 2.f, Y + 2.f, 60.f, 60.f}, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
		C.Frame({X, Y, 64.f, 64.f}, 1.f, H.Color.WithA(0.45f));
		const float TX = X + 84.f;
		C.TextFit(TX, Y + 25.f, W - 84.f - 118.f, Piece.Name, BSMenuDraw::Title(29.f), 22.f);
		C.Text(X + W, Y + 24.f, Piece.Label, BSMenuDraw::Body(18.f, Dim).Aligned(EBSMenuAlign::Right));
		const float End = C.Paragraph(TX, Y + 52.f, W - 84.f, Piece.Text, BSMenuDraw::Body(19.f, Soft), 25.f, 4);
		Y = FMath::Max(End + 6.f, Y + 92.f);
	}
}

void FBSMenuHome::PaintSetup(IBSMenuCanvas& C) const
{
	using namespace BSMenuHomeDetail;
	const float A = BSMenuDraw::Ease(PhaseT, 0.08f, 0.34f);
	const FBSMenuHero& H = CurrentHero();
	{
		const FBSMenuLayer Layer(C, A);
		C.TextFit(72.f, 958.f, Width - 72.f - FMath::Min(900.f, Width - 640.f) - 112.f, H.Name, BSMenuDraw::Title(76.f), 40.f);
		C.Text(74.f, 996.f, H.Style, BSMenuDraw::Body(21.f, Soft));
	}
	const FBSMenuLayer Layer(C, A, 40.f * (1.f - A));
	const FBSMenuItem* LaunchItem = Page.Find(TEXT("launch"));
	if (LaunchItem == nullptr)
	{
		return;
	}
	const float X = LaunchItem->Rect.X;
	const float W = LaunchItem->Rect.W;
	C.Text(X, 118.f, FString(TEXT("Préparer la partie")), BSMenuDraw::Title(52.f));
	BSMenuDraw::Section(C, X, 168.f, W, T(TEXT("menu.map")));
	BSMenuDraw::Section(C, X, 560.f, W, T(TEXT("menu.mode")));
	BSMenuDraw::Section(C, X, 686.f, W, T(TEXT("menu.difficulty")));
	BSMenuDraw::Section(C, X, 854.f, W, bSeedOk ? T(TEXT("menu.seed")) : FString(TEXT("Code incomplet ou mal recopié")));
	// La phrase entière de la difficulté regardée, sinon de la difficulté choisie
	FString Shown = Launch.Difficulty;
	if (Page.FocusId().StartsWith(TEXT("difficulty:")))
	{
		Shown = Page.FocusId().Mid(11, Page.FocusId().Len() - 11);
	}
	for (const FBSMenuChoice& D : Catalog.Difficulties)
	{
		// La case montre déjà la première phrase : la ligne ne sert que s'il y en a une seconde
		if (D.Id == Shown && FirstSentence(D.Sub).Len() + 1 < D.Sub.Len())
		{
			C.TextFit(X, 806.f, W, D.Sub, BSMenuDraw::Body(19.f, Soft));
		}
	}
	for (const FBSMenuItem& It : Page.Items)
	{
		if (It.Kind != EBSMenuItemKind::Custom)
		{
			BSMenuDraw::Item(C, It, false, Time);
			continue;
		}
		const FBSMenuChoice* M = Catalog.Map(It.Id.Mid(4, It.Id.Len() - 4));
		if (M == nullptr)
		{
			continue;
		}
		const FBSMenuRect& R = It.Rect;
		const float G = It.Glow;
		C.Box(R, InkGround);
		const float Lit = !It.bEnabled ? 0.3f : (It.bOn ? 1.f : 0.6f + 0.25f * G);
		C.ImageCover(M->Art, R, {0.5f, 0.5f}, FBSMenuColor{Lit, Lit, Lit, 1.f});
		C.Gradient({R.X, R.Y + R.H * 0.35f, R.W, R.H * 0.65f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.92f)}});
		const FString Line = It.bEnabled ? M->Sub : It.Note;
		const FBSMenuTextStyle Small = BSMenuDraw::Body(18.f, It.bEnabled ? Soft : Steel);
		const int32 Rows = FMath::Min(C.Wrap(Line, Small, R.W - 36.f).Num(), 3);
		const float Top = R.Bottom() - 16.f - 22.f * static_cast<float>(Rows - 1);
		C.TextFit(R.X + 18.f, Top - 25.f, R.W - 36.f, M->Label, BSMenuDraw::Title(31.f, Ink.WithA(It.bEnabled ? 1.f : 0.65f)), 24.f);
		C.Paragraph(R.X + 18.f, Top, R.W - 36.f, Line, Small, 22.f, 3);
		C.Frame(R, 1.f, Steel.WithA(0.2f + 0.4f * G));
		if (It.bOn)
		{
			C.Frame(R, 2.f, SteelLight.WithA(0.95f));
			C.Box({R.X, R.Bottom() - 4.f, R.W, 4.f}, SteelLight);
		}
		if (It.Press > 0.f)
		{
			C.Box(R, FBSMenuColor{1.f, 1.f, 1.f, 0.15f * It.Press});
		}
	}
}

void FBSMenuHome::PaintHints(IBSMenuCanvas& C) const
{
	using namespace BSMenuHomeDetail;
	const float Y = 1080.f - 26.f;
	float X = Phase == EBSMenuHomePhase::Hero ? SheetRect().Right() - 32.f : C.Width() - 72.f;
	const FString Ok = Env.bPad ? T(TEXT("menu.hint_key_pad")) : T(TEXT("menu.hint_key_keyboard"));
	if (Phase != EBSMenuHomePhase::Hero || !CurrentHero().bLocked)
	{
		X = BSMenuDraw::KeyHintRight(C, X, Y, Ok, T(TEXT("menu.hint_confirm"))) - 28.f;
	}
	if (Phase != EBSMenuHomePhase::Main)
	{
		X = BSMenuDraw::KeyHintRight(C, X, Y, FString(Env.bPad ? TEXT("B") : TEXT("Échap")), T(TEXT("menu.back"))) - 28.f;
	}
	if (Phase == EBSMenuHomePhase::Hero)
	{
		BSMenuDraw::KeyHintRight(C, X, Y, FString(Env.bPad ? TEXT("Y") : TEXT("Tab")), bCombos ? FString(TEXT("Kit")) : T(TEXT("pause.combos")));
	}
	if (Phase == EBSMenuHomePhase::Main && !Profile.Version.IsEmpty())
	{
		C.Text(X, Y, Profile.Version, BSMenuDraw::Body(18.f, Dim.WithA(0.75f)).Aligned(EBSMenuAlign::Right));
	}
}

void FBSMenuCredits::Rebuild()
{
	FBSMenuItem Close;
	Close.Id = TEXT("close");
	Close.Label = T(TEXT("menu.back"));
	Close.Kind = EBSMenuItemKind::Button;
	Close.Tag = Env.bPad ? TEXT("B") : TEXT("Échap");
	Close.Rect = {Width - 72.f - 240.f, 70.f, 240.f, 56.f};
	Page.Set({Close}, TEXT("close"));
}

void FBSMenuCredits::ScrollBy(float Px)
{
	Target = FMath::Clamp(Target + Px, 0.f, FMath::Max(ContentHeight - 800.f, 0.f));
}

bool FBSMenuCredits::OnInput(EBSMenuInput In)
{
	if (In == EBSMenuInput::Up || In == EBSMenuInput::Down)
	{
		ScrollBy(In == EBSMenuInput::Down ? 160.f : -160.f);
		return true;
	}
	return false;
}

void FBSMenuCredits::OnWheel(float Delta)
{
	ScrollBy(-120.f * Delta);
}

void FBSMenuCredits::OnTick(float Dt)
{
	Scroll = Env.bReduceMotion ? Target : Scroll + (Target - Scroll) * FMath::Min(Dt * 14.f, 1.f);
}

void FBSMenuCredits::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuTint;
	const float W = C.Width();
	C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, InkGround);
	C.ImageCover(TEXT("astral/bg_accueil.jpg"), {0.f, 0.f, W, IBSMenuCanvas::Height}, {0.62f, 0.5f}, FBSMenuColor{1.f, 1.f, 1.f, 0.35f});
	C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, InkGround.WithA(0.45f));
	const float X = 132.f;
	const float ColW = FMath::Min(W - 264.f, 1200.f);
	const float Top = 190.f;
	float Y = Top + 40.f - Scroll;
	// Une ligne ne se dessine que si elle est entière dans la fenêtre ; les bords fondent
	auto Alpha = [this](float LineY) { return FMath::Clamp((LineY - 200.f + 40.f * FMath::Clamp(1.f - Scroll / 40.f, 0.f, 1.f)) / 40.f, 0.f, 1.f) * FMath::Clamp((1010.f - LineY) / 40.f, 0.f, 1.f); };
	auto Line = [&](const FString& Text, const FBSMenuTextStyle& Style, float Leading)
	{
		for (const FString& Row : C.Wrap(Text, Style, ColW))
		{
			const float A = Alpha(Y);
			if (A > 0.f)
			{
				C.Text(X, Y, Row, Style.Tint(Style.Color.Fade(A)));
			}
			Y += Leading;
		}
	};
	for (const FBSMenuCreditSection& S : Catalog.Credits)
	{
		Line(S.Title, BSMenuDraw::Title(40.f), 46.f);
		for (const FBSMenuCreditEntry& E : S.Entries)
		{
			Line(E.Title, BSMenuDraw::Strong(22.f), 29.f);
			for (const FString& Detail : E.Lines)
			{
				Line(Detail, BSMenuDraw::Body(19.f, Soft), 26.f);
			}
			Y += 16.f;
		}
		Y += 34.f;
	}
	ContentHeight = Y + Scroll - Top;
	C.Text(X, 120.f, T(TEXT("credits.title")), BSMenuDraw::Title(64.f));
	C.Text(X, 156.f, T(TEXT("credits.subtitle")), BSMenuDraw::Body(21.f));
	BSMenuDraw::Rule(C, X, 178.f, ColW, Steel.WithA(0.45f));
	C.Text(X, 1052.f, T(TEXT("credits.scroll_hint")), BSMenuDraw::Body(18.f, Dim));
	const float Room = FMath::Max(ContentHeight - 800.f, 0.f);
	if (Room > 0.f)
	{
		const FBSMenuRect Rail{W - 76.f, 210.f, 3.f, 800.f};
		const float Thumb = FMath::Max(Rail.H * 800.f / ContentHeight, 40.f);
		C.Box(Rail, Steel.WithA(0.14f));
		C.Box({Rail.X, Rail.Y + (Rail.H - Thumb) * (Scroll / Room), Rail.W, Thumb}, Steel.WithA(0.85f));
	}
	DrawItems(C);
}
