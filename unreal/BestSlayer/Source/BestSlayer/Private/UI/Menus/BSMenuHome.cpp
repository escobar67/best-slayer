#include "UI/Menus/BSMenuHome.h"

#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuHeroStage.h"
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
	TArray<FBSMenuChoice> Arenas = Catalog.Maps;
	for (FBSMenuChoice& M : Arenas) { M.bLocked = !WhyClosed(M).IsEmpty(); }
	Launch.Map = Pick(Arenas, Launch.Map, Catalog.DefaultMap);
	Launch.Mode = Pick(Catalog.Modes, Launch.Mode, Catalog.DefaultMode);
	Launch.Difficulty = Pick(Catalog.Difficulties, Launch.Difficulty, Catalog.DefaultDifficulty);
	// Une graine ne se garde jamais d'une partie à l'autre : elle serait rejouée sans que le joueur le sache
	Launch.SeedText = FString();
	Launch.Seed = 0;
	// Les épreuves de la dernière partie restent cochées, celles qui existent encore
	const TArray<FString> Kept = Launch.Trials;
	Launch.Trials.Reset();
	for (const FBSMenuTrial& Trial : Catalog.Trials)
	{
		if (CanBench() && Kept.Contains(Trial.Id)) { Launch.Trials.Add(Trial.Id); }
	}
	DropIdleTrials();
}

FString FBSMenuHome::WhyClosed(const FBSMenuChoice& Map) const
{
	if (Map.bLocked) { return FString(TEXT("Bientôt disponible")) + (Map.Tag.IsEmpty() || Map.Label.EndsWith(Map.Tag) ? FString() : FString(TEXT("  ·  ")) + Map.Tag); }
	const FString Work = Profile.bTeam ? FString() : Profile.Hearth.DarkBy(Map.Id);
	return Work.IsEmpty() ? Work : FString(TEXT("Éteinte. ")) + Work + FString(TEXT(" la rallume, au Foyer."));
}

int32 FBSMenuHome::StampCount() const
{
	int32 Sum = 0;
	for (const FBSMenuTrial& Trial : Catalog.Trials) { Sum += Launch.Trials.Contains(Trial.Id) ? Trial.Stamps : 0; }
	return Sum;
}

int32 FBSMenuHome::StampsKept() const
{
	for (const FBSMenuChoice& M : Catalog.Modes)
	{
		if (M.Id == Launch.Mode && M.Waves > 0 && M.Waves < Profile.Hearth.ShortWave) { return FMath::Min(StampCount(), Profile.Hearth.ShortStamps); }
	}
	return StampCount();
}

FString FBSMenuHome::WhyIdle(const FBSMenuTrial& Trial) const
{
	if (!Trial.bNeedsLives) { return FString(); }
	for (const FBSMenuChoice& D : Catalog.Difficulties)
	{
		if (D.Id == Launch.Difficulty && D.Lives <= 0) { return FString(TEXT("Déjà le cas en ")) + D.Label + FString(TEXT(" : rien à retirer, rien à gagner.")); }
	}
	return FString();
}

void FBSMenuHome::DropIdleTrials()
{
	for (const FBSMenuTrial& Trial : Catalog.Trials)
	{
		if (!WhyIdle(Trial).IsEmpty()) { Launch.Trials.RemoveAll([&Trial](const FString& Mine) { return Mine == Trial.Id; }); }
	}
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
	else if (Phase == EBSMenuHomePhase::Bench)
	{
		BuildBench(Items);
		Default = Items[0].Id;
	}
	else
	{
		BuildSetup(Items);
		Default = TEXT("launch");
	}
	if (Phase == EBSMenuHomePhase::Main && !StartId.IsEmpty() && Page.Items.Num() == 0)
	{
		for (const FBSMenuItem& It : Items)
		{
			if (It.Id == StartId && It.bEnabled) { Default = StartId; }
		}
	}
	StartId = FString();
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
	Entry(TEXT("versus"), T(TEXT("menu.debordement")));
	Entry(TEXT("online"), FString(TEXT("Coop en ligne")));
	Entry(TEXT("tutorial"), T(TEXT("menu.tutorial")));
	Entry(TEXT("hub"), T(TEXT("menu.hub")));
	Entry(TEXT("options"), T(TEXT("pause.options")));
	if (Profile.bOfferCaptions)
	{
		Entry(TEXT("captions"), FString(TEXT("Sous-titrer les sons : ")) + FString(Profile.bCaptions ? TEXT("oui") : TEXT("non")), TEXT("Chaque danger s'écrit, avec sa direction."));
	}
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
	if (!Catalog.BugUrl.IsEmpty()) { Minor(TEXT("bug"), T(TEXT("menu.report_bug"))); }
}

void FBSMenuHome::SetCaptions(bool bOn)
{
	Profile.bCaptions = bOn;
	Rebuild();
}

void FBSMenuHome::BuildHero(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuHomeDetail;
	BSMenuHeroStage::BuildTiles(Out, Catalog, CurrentHero().Id, Width);
	const FBSMenuRect S = BSMenuHeroStage::SheetRect(Width);
	FBSMenuItem Choose = Make(TEXT("choose"), CurrentHero().bLocked ? CurrentHero().LockText : FString(TEXT("Choisir")), EBSMenuItemKind::Primary,
		{S.X + 32.f, 948.f, S.W - 64.f, 68.f});
	Choose.bEnabled = !CurrentHero().bLocked;
	Out.Add(Choose);
}

void FBSMenuHome::BuildSetup(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuHomeDetail;
	const float W = BSMenuHeroStage::SetupWidth(Width);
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
		It.Note = WhyClosed(M);
		It.bEnabled = It.Note.IsEmpty();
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
	FBSMenuItem Seed = Make(TEXT("seed"), T(TEXT("menu.seed")), EBSMenuItemKind::Field, {X, 868.f, Profile.Hearth.bOn ? TileW : W, 50.f});
	Seed.Value = Launch.SeedText;
	Seed.Note = Profile.Hearth.bOn ? FString(TEXT("vide = au hasard")) : T(TEXT("hub.vide_au_hasard_code"));
	Seed.bOn = bTyping;
	Out.Add(Seed);
	if (Profile.Hearth.bOn)
	{
		const int32 Stamps = StampsKept();
		FBSMenuItem Trial = Make(TEXT("bench"), Stamps > 0 ? FString::FromInt(Stamps) + FString(Stamps > 1 ? TEXT(" poinçons en jeu") : TEXT(" poinçon en jeu")) : FString(TEXT("Sans épreuve")), EBSMenuItemKind::Button,
			{X + TileW + Gap, 868.f, TileW, 50.f});
		Trial.bEnabled = CanBench();
		if (!Trial.bEnabled) { Trial.Label = Profile.bTeam ? TEXT("En solo seulement") : TEXT("Après ta première victoire"); }
		Out.Add(Trial);
	}
	FBSMenuItem Go2 = Make(TEXT("launch"), FString(TEXT("Lancer la partie")), EBSMenuItemKind::Primary, {X, 948.f, W, 68.f});
	Out.Add(Go2);
}

void FBSMenuHome::BuildBench(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuHomeDetail;
	const float W = BSMenuHeroStage::SetupWidth(Width);
	const float X = Width - 72.f - W;
	for (int32 I = 0; I < Catalog.Trials.Num(); ++I)
	{
		FBSMenuItem It = Make(TEXT(""), Catalog.Trials[I].Label, EBSMenuItemKind::Custom, {X, 252.f + 82.f * static_cast<float>(I), W, 74.f});
		It.Id = FString(TEXT("trial:")) + Catalog.Trials[I].Id;
		It.bOn = Launch.Trials.Contains(Catalog.Trials[I].Id);
		It.Note = WhyIdle(Catalog.Trials[I]);
		It.bEnabled = It.Note.IsEmpty();
		Out.Add(It);
	}
	Out.Add(Make(TEXT("bench.done"), FString(TEXT("Garder ces épreuves")), EBSMenuItemKind::Primary, {X, 948.f, W, 68.f}));
}

void FBSMenuHome::PaintBench(IBSMenuCanvas& C) const
{
	using namespace BSMenuHomeDetail;
	const float A = BSMenuDraw::Ease(PhaseT, 0.f, 0.26f);
	BSMenuHeroStage::PaintName(C, CurrentHero());
	const FBSMenuLayer Layer(C, A, 40.f * (1.f - A));
	const FBSMenuItem* Done = Page.Find(TEXT("bench.done"));
	if (Done == nullptr) { return; }
	const float X = Done->Rect.X;
	const float W = Done->Rect.W;
	const int32 Stamps = StampsKept();
	const bool bShort = StampCount() > Stamps;
	C.Text(X, 118.f, FString(TEXT("Le Banc d'épreuve")), BSMenuDraw::Title(52.f));
	C.Text(X + W, 122.f, FString::FromInt(Stamps), BSMenuDraw::Number(64.f, Stamps > 0 ? SteelLight : Dim).Aligned(EBSMenuAlign::Right));
	C.Text(X + W, 152.f, FString(Stamps > 1 ? TEXT("poinçons") : TEXT("poinçon")), BSMenuDraw::Body(19.f, Dim).Aligned(EBSMenuAlign::Right));
	C.TextFit(X, 162.f, W - 120.f, bShort ? FString(TEXT("Partie courte : ")) + FString::FromInt(Stamps) + FString(TEXT(" poinçons comptent, pas plus.")) : FString(TEXT("Coche ce que tu acceptes de subir. Tout se cumule.")),
		BSMenuDraw::Body(21.f, bShort ? GoldLight : Soft), 18.f);
	// Le prochain palier que ce choix ferait gagner, sinon celui d'après
	const FBSMenuHearthPiece* Aim = nullptr;
	for (const FBSMenuHearthPiece& P : Profile.Hearth.Bench) { if (Aim == nullptr && !P.bOwned) { Aim = &P; } }
	FString Say = TEXT("Le Banc n'a plus rien à te donner. Reste l'orgueil.");
	if (Aim != nullptr)
	{
		Say = bShort && Stamps < Aim->Stamps ? FString::FromInt(Aim->Stamps) + FString(TEXT(" poinçons, en partie complète : ")) + Aim->Name : Stamps >= Aim->Stamps ? FString(TEXT("Gagne ainsi et tu ouvres : ")) + Aim->Name : FString(TEXT("À ")) + FString::FromInt(Aim->Stamps) + FString(Aim->Stamps > 1 ? TEXT(" poinçons : ") : TEXT(" poinçon : ")) + Aim->Name;
	}
	C.TextFit(X, 212.f, W, Say, BSMenuDraw::Strong(21.f, Aim != nullptr && Stamps >= Aim->Stamps ? GoldLight : Dim));
	for (int32 I = 0; I < Page.Items.Num(); ++I)
	{
		const FBSMenuItem& It = Page.Items[I];
		if (It.Kind != EBSMenuItemKind::Custom || !Catalog.Trials.IsValidIndex(I)) { BSMenuDraw::Item(C, It, false, Time); continue; }
		const FBSMenuTrial& Trial = Catalog.Trials[I];
		const FBSMenuRect& R = It.Rect;
		C.Box(R, InkGround.WithA(0.72f));
		if (It.bOn)
		{
			C.Gradient(R, true, {{0.f, SteelLight.WithA(0.24f)}, {1.f, SteelLight.WithA(0.03f)}});
			C.Box({R.X, R.Y, 3.f, R.H}, SteelLight);
		}
		C.Frame(R, 1.f, (It.Glow > 0.5f ? SteelLight : Steel).WithA(0.18f + 0.6f * It.Glow));
		// Un coup de poinçon par poinçon : en creux dans la plaque, puis frappé quand l'épreuve est prise
		for (int32 D = 0; D < Trial.Stamps; ++D)
		{
			const float Side = Trial.Stamps > 1 ? 13.f * (D == 0 ? -1.f : 1.f) : 0.f;
			BSMenuDraw::Punch(C, {R.X + 43.f + Side, R.Y + R.H * 0.5f}, 34.f, It.bOn ? 1.f : 0.f);
		}
		const FString Art = Catalog.HearthArt(TEXT("mutateur"), Trial.Id);
		const float ArtW = Art.IsEmpty() ? 0.f : R.H;
		if (ArtW > 0.f) { C.Image(Art, {R.Right() - R.H - 2.f, R.Y + 2.f, R.H - 4.f, R.H - 4.f}, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{1.f, 1.f, 1.f, It.bEnabled ? 1.f : 0.45f}); }
		C.TextFit(R.X + 84.f, R.Y + 33.f, R.W - 104.f - ArtW, Trial.Label, BSMenuDraw::Strong(22.f, !It.bEnabled ? Dim : (It.bOn || It.Glow > 0.5f ? Ink : Soft)));
		C.TextFit(R.X + 84.f, R.Y + 59.f, R.W - 104.f - ArtW, It.bEnabled ? Trial.Text : WhyIdle(Trial), BSMenuDraw::Body(19.f, It.bOn ? Soft : Dim), 18.f);
	}
}

void FBSMenuHome::Go(EBSMenuHomePhase Next)
{
	EndTyping();
	const bool bFromBench = Phase == EBSMenuHomePhase::Bench;
	Phase = Next;
	PhaseT = Env.bReduceMotion ? 10.f : 0.f;
	bCombos = false;
	const FString Return = Next == EBSMenuHomePhase::Main ? FString(TEXT("play")) : (Phase == EBSMenuHomePhase::Setup && bFromBench ? FString(TEXT("bench")) : FString());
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
	const float Goal = Phase == EBSMenuHomePhase::Setup || Phase == EBSMenuHomePhase::Bench ? 1.f : 0.f;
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
	else if (Is(Id, TEXT("captions")))
	{
		Sound(EBSMenuSound::Mode);
		SetCaptions(!Profile.bCaptions);
		Emit(TEXT("captions"), Profile.bCaptions ? TEXT("1") : TEXT("0"));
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
		DropIdleTrials();
		Sound(EBSMenuSound::Mode);
		Rebuild();
	}
	else if (Is(Id, TEXT("bench")))
	{
		Sound(EBSMenuSound::Accept);
		Go(EBSMenuHomePhase::Bench);
	}
	else if (Is(Id, TEXT("bench.done")))
	{
		Sound(EBSMenuSound::Accept);
		Go(EBSMenuHomePhase::Setup);
	}
	else if (Id.StartsWith(TEXT("trial:")))
	{
		const FString Trial = After(6);
		if (Launch.Trials.Contains(Trial)) { Launch.Trials.RemoveAll([&Trial](const FString& Mine) { return Mine == Trial; }); }
		else { Launch.Trials.Add(Trial); }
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
		Sound(Id == FString(TEXT("versus")) ? EBSMenuSound::Mode : EBSMenuSound::Accept);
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
	if (Phase == EBSMenuHomePhase::Bench)
	{
		Go(EBSMenuHomePhase::Setup);
		return;
	}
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
		else if (Phase == EBSMenuHomePhase::Bench)
		{
			PaintBench(C);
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
			{FString::FromInt(Profile.Games), FString::FromInt(Profile.Victories), BSMenuFormat::GroupDigits(Profile.Kills), BSMenuFormat::RecordTime(Profile.BestTime, Profile.BestPace),
				FString::FromInt(Profile.BestLevel)});
		C.Text(Margin, Foot, Line, BSMenuDraw::Body(18.f, Dim));
	}
	if (!Catalog.DataNotice.IsEmpty())
	{
		// Rien n'est bloqué : le joueur sait seulement quel fichier est en cause
		const FBSMenuTextStyle Say = BSMenuDraw::Body(19.f, SteelLight);
		const float NoticeW = 560.f;
		const TArray<FString> Rows = C.Wrap(Catalog.DataNotice, Say, NoticeW - 48.f);
		const FBSMenuRect R{W - 72.f - NoticeW, 72.f, NoticeW, 34.f + 27.f * static_cast<float>(Rows.Num())};
		C.Box(R, InkGround.WithA(0.82f));
		C.Box({R.X, R.Y, 3.f, R.H}, Copper);
		for (int32 I = 0; I < Rows.Num(); ++I) { C.Text(R.X + 26.f, R.Y + 36.f + 27.f * static_cast<float>(I), Rows[I], Say); }
	}
}

void FBSMenuHome::PaintArt(IBSMenuCanvas& C) const
{
	using namespace BSMenuHomeDetail;
	FBSMenuHeroStage Stage;
	Stage.Hero = &CurrentHero();
	Stage.Last = LastHeroIndex >= 0 ? &Catalog.Heroes[LastHeroIndex] : nullptr;
	Stage.HeroT = HeroT;
	Stage.Slide = Slide;
	BSMenuHeroStage::PaintArt(C, Stage);
	const float In = BSMenuDraw::Ease(PhaseT, 0.f, 0.3f);
	if (FirstPhase == EBSMenuHomePhase::Main && Phase == EBSMenuHomePhase::Hero && In < 1.f)
	{
		C.Box({0.f, 0.f, C.Width(), IBSMenuCanvas::Height}, InkGround.WithA(1.f - In));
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
			BSMenuHeroStage::PaintTile(C, It, Catalog.Heroes[Catalog.HeroIndex(It.Id.Mid(5, It.Id.Len() - 5))]);
		}
	}
	const float S = BSMenuDraw::Ease(PhaseT, 0.12f, 0.32f);
	const FBSMenuLayer Layer(C, S, 36.f * (1.f - S));
	BSMenuHeroStage::PaintSheet(C, BSMenuHeroStage::SheetRect(Width), CurrentHero(), Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(HeroT, 0.f, 1.f), bCombos, Texts);
	for (const FBSMenuItem& It : Page.Items)
	{
		BSMenuDraw::Item(C, It, false, Time);
	}
}

void FBSMenuHome::PaintSetup(IBSMenuCanvas& C) const
{
	using namespace BSMenuHomeDetail;
	const float A = BSMenuDraw::Ease(PhaseT, 0.08f, 0.34f);
	{
		const FBSMenuLayer Layer(C, A);
		BSMenuHeroStage::PaintName(C, CurrentHero());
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
	if (const FBSMenuItem* Trial = Page.Find(TEXT("bench"))) { BSMenuDraw::Section(C, Trial->Rect.X, 854.f, Trial->Rect.W, FString(TEXT("Banc d'épreuve"))); }
	BSMenuDraw::Section(C, X, 854.f, Page.Find(TEXT("seed")) != nullptr ? Page.Find(TEXT("seed"))->Rect.W : W, bSeedOk ? T(TEXT("menu.seed")) : FString(TEXT("Code incomplet ou mal recopié")));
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
		if (It.bEnabled && Profile.Hearth.IsNew(FString(TEXT("arene")), M->Id)) { BSMenuDraw::NewTag(C, R.Right() - 10.f, R.Y + 33.f); }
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
	float X = Phase == EBSMenuHomePhase::Hero ? BSMenuHeroStage::SheetRect(Width).Right() - 32.f : C.Width() - 72.f;
	const FString Ok = Env.bPad ? T(TEXT("menu.hint_key_pad")) : T(TEXT("menu.hint_key_keyboard"));
	if (Phase != EBSMenuHomePhase::Hero || !CurrentHero().bLocked)
	{
		X = BSMenuDraw::KeyHintRight(C, X, Y, Ok, T(TEXT("menu.hint_confirm"))) - 28.f;
	}
	if (Phase == EBSMenuHomePhase::Main && Page.FocusId() == FString(TEXT("versus")))
	{
		// Le nom du mode ne dit ni la règle ni contre qui : les deux se lisent sous la liste, avant d'entrer
		// (à droite quand une partie suspendue ou les sous-titres allongent la liste jusqu'en bas)
		const bool Resume = Page.Find(TEXT("resume")) != nullptr || Page.Find(TEXT("captions")) != nullptr;
		const float At = Resume ? C.Width() - 72.f : 132.f;
		const EBSMenuAlign Side = Resume ? EBSMenuAlign::Right : EBSMenuAlign::Left;
		C.Text(At, Y - 98.f, T(TEXT("menu.debordement_hint")), BSMenuDraw::Body(22.f, Soft).Aligned(Side));
		C.Text(At, Y - 68.f, FString(TEXT("Allié et adversaires sont des bots pour l'instant.")), BSMenuDraw::Body(20.f, Dim).Aligned(Side));
	}
	if (Phase != EBSMenuHomePhase::Main)
	{
		X = BSMenuDraw::KeyHintRight(C, X, Y, FString(Env.bPad ? TEXT("B") : TEXT("Échap")), T(TEXT("menu.back"))) - 28.f;
	}
	if (Phase == EBSMenuHomePhase::Hero)
	{
		BSMenuDraw::KeyHintRight(C, X, Y, FString(Env.bPad ? TEXT("Y") : TEXT("Tab")), bCombos ? FString(TEXT("Kit")) : T(TEXT("pause.combos")));
	}
	if (Phase == EBSMenuHomePhase::Main && !Catalog.Version.IsEmpty())
	{
		C.Text(X, Y, Catalog.Version, BSMenuDraw::Body(18.f, Dim.WithA(0.75f)).Aligned(EBSMenuAlign::Right));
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
	TArray<FBSMenuItem> Items;
	if (Catalog.Licenses.Num() > 0)
	{
		FBSMenuItem Full;
		Full.Id = TEXT("licenses");
		Full.Label = T(bLicenses ? TEXT("credits.engine_hide") : TEXT("credits.engine_show"));
		Full.Kind = EBSMenuItemKind::Button;
		Full.Rect = {Close.Rect.X - 16.f - 300.f, 70.f, 300.f, 56.f};
		Items.Add(Full);
	}
	Items.Add(Close);
	Page.Set(Items, TEXT("close"));
}

void FBSMenuCredits::OnAccept(const FBSMenuItem& Item)
{
	if (Item.Id != FString(TEXT("licenses")))
	{
		OnBack();
		return;
	}
	bLicenses = !bLicenses;
	bGoToLicenses = bLicenses;
	if (!bLicenses) { Target = FMath::Min(Target, FMath::Max(LicensesAt - 800.f, 0.f)); }
	Sound(EBSMenuSound::Mode);
	Rebuild();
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
	if (bGoToLicenses && ContentHeight > LicensesAt + 800.f)
	{
		bGoToLicenses = false;
		Target = FMath::Max(LicensesAt - 60.f, 0.f);
	}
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
	LicensesAt = Y + Scroll - Top;
	if (bLicenses)
	{
		Line(FString(TEXT("Licences des polices, en entier")), BSMenuDraw::Title(40.f), 46.f);
		for (const FBSMenuCreditEntry& E : Catalog.Licenses)
		{
			Line(E.Title, BSMenuDraw::Strong(22.f), 34.f);
			for (const FString& Paragraph : E.Lines)
			{
				Line(Paragraph, BSMenuDraw::Body(18.f, Soft), 25.f);
				Y += 10.f;
			}
			Y += 30.f;
		}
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
