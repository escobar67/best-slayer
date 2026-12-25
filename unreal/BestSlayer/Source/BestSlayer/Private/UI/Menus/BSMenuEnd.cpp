#include "UI/Menus/BSMenuEnd.h"
#include "Core/BSLangue.h"

#include "Enemies/BSBestiaryLines.h"
#include "Enemies/BSNemesisLines.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuEndDetail
{
	using namespace BSMenuTint;

	constexpr float Left = 96.f;
	constexpr float LeftW = 560.f;
	constexpr float RightW = 580.f;

	FString PieceName(const FBSMenuCatalog& Catalog, const FString& Key, const FBSMenuHero* Hero)
	{
		if (Hero != nullptr)
		{
			for (const FBSMenuKitPiece& P : Hero->Kit)
			{
				if (P.Piece == Key && !P.Name.IsEmpty())
				{
					return P.Name;
				}
			}
		}
		return Catalog.T(FString(TEXT("recap.piece.")) + Key);
	}

	/** Dégâts regroupés par pièce, dans l'ordre d'apparition ; renvoie le total. */
	int64 Group(const FBSMenuCatalog& Catalog, const TArray<FBSMenuTagDamage>& ByTag, TArray<FBSMenuSource>& Out)
	{
		int64 Total = 0;
		for (const FBSMenuTagDamage& D : ByTag)
		{
			if (D.Damage <= 0)
			{
				continue;
			}
			Total += D.Damage;
			const FString Key = BSMenuEndModel::Classify(Catalog, D.Tag);
			bool bFound = false;
			for (FBSMenuSource& S : Out)
			{
				if (S.Key == Key)
				{
					S.Damage += D.Damage;
					bFound = true;
					break;
				}
			}
			if (!bFound)
			{
				FBSMenuSource S;
				S.Key = Key;
				S.Damage = D.Damage;
				Out.Add(S);
			}
		}
		return Total;
	}

	float Part(int64 Value, int64 Total)
	{
		return Total > 0 ? static_cast<float>(static_cast<double>(Value) / static_cast<double>(Total)) : 0.f;
	}

	const FBSMenuSource* FindSource(const TArray<FBSMenuSource>& Rows, const FString& Key)
	{
		for (const FBSMenuSource& S : Rows)
		{
			if (S.Key == Key)
			{
				return &S;
			}
		}
		return nullptr;
	}
}

FString BSMenuEndModel::Kicker(const FBSMenuTexts& Texts, const FBSMenuEndRun& Run)
{
	return Run.bWon && !Run.Boss.IsEmpty() ? Texts.Format(TEXT("end.boss_fallen"), {BSMenuFormat::Upper(BSLangue::Tr(Run.Boss))}) : FString();
}

FString BSMenuEndModel::Subtitle(const FBSMenuTexts& Texts, const FBSMenuEndRun& Run, const FString& HeroName)
{
	TArray<FString> Parts;
	if (!HeroName.IsEmpty())
	{
		Parts.Add(HeroName);
	}
	if (!Run.Map.IsEmpty())
	{
		Parts.Add(Run.Map);
	}
	if (Run.Wave > 0)
	{
		Parts.Add(Run.FinalWave > 0 ? Texts.Format(TEXT("end.sub_wave"), {FString::FromInt(Run.Wave), FString::FromInt(Run.FinalWave)})
									: Texts.Format(TEXT("end.sub_wave_only"), {FString::FromInt(Run.Wave)}));
	}
	if (Run.Level > 0)
	{
		Parts.Add(Texts.Format(TEXT("end.sub_level"), {FString::FromInt(Run.Level)}));
	}
	FString Out;
	for (const FString& P : Parts)
	{
		Out = Out.IsEmpty() ? P : Out + FString(TEXT("  ·  ")) + P;
	}
	return Out;
}

FString BSMenuEndModel::Classify(const FBSMenuCatalog& Catalog, const FString& Tag)
{
	// Les étiquettes d'objet passent avant les pièces du kit
	FString Piece;
	for (const FBSMenuTagRule& R : Catalog.TagRules)
	{
		if (R.Tag == Tag)
		{
			if (R.Piece.StartsWith(TEXT("item:")))
			{
				return R.Piece;
			}
			if (Piece.IsEmpty())
			{
				Piece = R.Piece;
			}
		}
	}
	return Piece.IsEmpty() ? FString(TEXT("other")) : Piece;
}

TArray<FBSMenuSource> BSMenuEndModel::Sources(const FBSMenuCatalog& Catalog, const FBSMenuEndRun& Run)
{
	using namespace BSMenuEndDetail;
	TArray<FBSMenuSource> Rows;
	const int64 Total = Group(Catalog, Run.ByTag, Rows);
	const FBSMenuHero* Hero = Catalog.Hero(Run.Hero);
	int64 Rest = 0;
	TArray<FBSMenuSource> Out;
	for (FBSMenuSource& S : Rows)
	{
		if (S.Key == FString(TEXT("other")))
		{
			Rest += S.Damage;
			continue;
		}
		if (S.Key.StartsWith(TEXT("item:")))
		{
			const FString Special = S.Key.Mid(5, S.Key.Len() - 5);
			FString Name = Catalog.T(TEXT("recap.piece.item"));
			for (const FBSMenuPicked& P : Run.Picked)
			{
				if (P.Special == Special)
				{
					Name = P.Name;
					S.Rarity = P.Rarity;
					break;
				}
			}
			S.Label = Catalog.Texts.Format(TEXT("recap.source_item"), {Name});
		}
		else
		{
			S.Label = PieceName(Catalog, S.Key, Hero);
		}
		Out.Add(S);
	}
	Out.Sort([](const FBSMenuSource& A, const FBSMenuSource& B) { return A.Damage != B.Damage ? A.Damage > B.Damage : A.Key < B.Key; });
	const int32 Limit = FMath::Max(Catalog.End.MaxSources, 1);
	int32 Room = Rest == 0 ? Limit : Limit - 1;
	if (Out.Num() > Room)
	{
		Room = Limit - 1;
		TArray<FBSMenuSource> Kept;
		for (int32 I = 0; I < Out.Num(); ++I)
		{
			if (I < Room)
			{
				Kept.Add(Out[I]);
			}
			else
			{
				Rest += Out[I].Damage;
			}
		}
		Out = Kept;
	}
	if (Rest > 0)
	{
		FBSMenuSource S;
		S.Key = TEXT("other");
		S.Label = Catalog.T(TEXT("recap.piece.other"));
		S.Damage = Rest;
		Out.Add(S);
	}
	for (FBSMenuSource& S : Out)
	{
		S.Share = Part(S.Damage, Total);
	}
	return Out;
}

TArray<FBSMenuSource> BSMenuEndModel::Compact(const FBSMenuTexts& Texts, const TArray<FBSMenuSource>& Rows, int32 Keep)
{
	if (Rows.Num() <= Keep + 1)
	{
		return Rows;
	}
	TArray<FBSMenuSource> Out;
	FBSMenuSource Rest;
	Rest.Key = TEXT("other");
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		if (I < Keep)
		{
			Out.Add(Rows[I]);
		}
		else
		{
			Rest.Damage += Rows[I].Damage;
			Rest.Share += Rows[I].Share;
		}
	}
	Rest.Label = Texts.Format(TEXT("end.other_sources"), {FString::FromInt(Rows.Num() - Keep)});
	Out.Add(Rest);
	return Out;
}

TArray<FBSMenuSource> BSMenuEndModel::Rounded(const TArray<FBSMenuSource>& Rows)
{
	TArray<FBSMenuSource> Out = Rows;
	TArray<int32> Whole;
	int32 Left = 100;
	for (const FBSMenuSource& S : Out)
	{
		Whole.Add(S.Share < 0.005f ? 0 : FMath::Max(FMath::FloorToInt(S.Share * 100.f + 0.0001f), 1));
		Left -= Whole.Last();
	}
	// Les points perdus vont aux plus grands restes
	for (int32 Guard = 0; Left > 0 && Guard < 100; ++Guard, --Left)
	{
		int32 Best = -1;
		for (int32 I = 0; I < Out.Num(); ++I)
		{
			const float Rest = Out[I].Share * 100.f - static_cast<float>(Whole[I]);
			if (Out[I].Share >= 0.005f && (Best < 0 || Rest > Out[Best].Share * 100.f - static_cast<float>(Whole[Best]))) { Best = I; }
		}
		if (Best < 0) { break; }
		++Whole[Best];
	}
	for (int32 I = 0; I < Out.Num(); ++I) { if (Whole[I] > 0) { Out[I].Share = static_cast<float>(Whole[I]) / 100.f; } }
	return Out;
}

TArray<FBSMenuDecisive> BSMenuEndModel::Decisive(const FBSMenuCatalog& Catalog, const FBSMenuEndRun& Run)
{
	using namespace BSMenuEndDetail;
	TArray<FBSMenuSource> Rows;
	const int64 Total = Group(Catalog, Run.ByTag, Rows);
	const FBSMenuHero* Hero = Catalog.Hero(Run.Hero);
	TArray<FBSMenuDecisive> Out;
	TArray<FString> Ids;
	for (const FBSMenuPicked& P : Run.Picked)
	{
		if (P.Id.IsEmpty())
		{
			continue;
		}
		bool bSeen = false;
		for (int32 I = 0; I < Ids.Num(); ++I)
		{
			if (Ids[I] == P.Id)
			{
				Out[I].Count += FMath::Max(P.Count, 1);
				bSeen = true;
			}
		}
		if (bSeen)
		{
			continue;
		}
		FBSMenuDecisive D;
		D.Name = P.Name;
		D.Rarity = P.Rarity;
		D.Emblem = P.Emblem;
		D.Reason = P.Description;
		D.Count = FMath::Max(P.Count, 1);
		D.Pick = Ids.Num();
		const FBSMenuSource* Effect = P.Special.IsEmpty() ? nullptr : FindSource(Rows, FString(TEXT("item:")) + P.Special);
		const FBSMenuSource* Kit = P.Kit.IsEmpty() ? nullptr : FindSource(Rows, P.Kit);
		if (Effect != nullptr)
		{
			D.Share = Part(Effect->Damage, Total);
			D.Reason = Catalog.Texts.Format(TEXT("recap.item_effect_short"), {BSMenuFormat::GroupDigits(Effect->Damage)});
		}
		else if (Kit != nullptr)
		{
			D.Share = Part(Kit->Damage, Total);
			D.Reason = Catalog.Texts.Format(TEXT("recap.item_kit_short"), {PieceName(Catalog, P.Kit, Hero)});
		}
		Ids.Add(P.Id);
		Out.Add(D);
	}
	const float MinShare = Catalog.End.MinItemShare;
	Out.Sort([MinShare](const FBSMenuDecisive& A, const FBSMenuDecisive& B)
	{
		const bool bA = A.Share >= MinShare;
		const bool bB = B.Share >= MinShare;
		if (bA != bB)
		{
			return bA;
		}
		if (bA && FMath::Abs(A.Share - B.Share) > 0.00001f)
		{
			return A.Share > B.Share;
		}
		const int32 RA = BSMenuRarity::Order(A.Rarity);
		const int32 RB = BSMenuRarity::Order(B.Rarity);
		if (RA != RB)
		{
			return RA < RB;
		}
		return A.Count != B.Count ? A.Count > B.Count : A.Pick < B.Pick;
	});
	TArray<FBSMenuDecisive> Top;
	for (int32 I = 0; I < Out.Num() && I < Catalog.End.MaxItems; ++I)
	{
		if (Out[I].Count > 1)
		{
			Out[I].Name = Catalog.Texts.Format(TEXT("recap.item_count"), {Out[I].Name, FString::FromInt(Out[I].Count)});
		}
		Top.Add(Out[I]);
	}
	return Top;
}

FBSMenuMasteryView BSMenuEndModel::Mastery(const FBSMenuCatalog& Catalog, const FBSMenuMasteryReport& Report)
{
	FBSMenuMasteryView V;
	const int32 Total = Report.PmBefore + Report.Gained;
	const int32 Before = Catalog.RankFor(Report.PmBefore);
	const int32 After = Catalog.RankFor(Total);
	const int32 Lo = Catalog.RankThreshold(After);
	const int32 Hi = Catalog.RankThreshold(After + 1);
	const bool bMax = After >= Catalog.RankMax;
	const float Span = static_cast<float>(FMath::Max(Hi - Lo, 1));
	V.bRankUp = After > Before;
	V.RatioAfter = bMax ? 1.f : FMath::Clamp(static_cast<float>(Total - Lo) / Span, 0.f, 1.f);
	V.RatioBefore = V.bRankUp ? 0.f : (bMax ? 1.f : FMath::Clamp(static_cast<float>(Report.PmBefore - Lo) / Span, 0.f, V.RatioAfter));
	V.RankText = V.bRankUp ? Catalog.Texts.Format(TEXT("meta.rank_up"), {FString::FromInt(Before), FString::FromInt(After)})
						   : Catalog.Texts.Format(TEXT("meta.rank"), {FString::FromInt(After)});
	V.ProgressText = bMax ? Catalog.T(TEXT("meta.rank_max")) : Catalog.Texts.Format(TEXT("meta.rank_progress"), {BSMenuFormat::GroupDigits(Total - Lo), BSMenuFormat::GroupDigits(Hi - Lo)});
	V.NextText = bMax ? FString() : Catalog.Texts.Format(TEXT("end.rank_next"), {FString::FromInt(FMath::Max(Hi - Total, 0)), FString::FromInt(After + 1)});
	return V;
}

FString BSMenuEndModel::Cause(const FBSMenuEndRun& Run)
{
	if (Run.bWon) { return FString(); }
	// « Plus aucune vie » (BSMatchPlay::ReasonText) ne dit rien de plus que le nom du tueur
	const bool bFell = Run.Cause.IsEmpty() || Run.Cause == BS_TR("Plus aucune vie");
	const FBSMenuHearthGain& Gain = Run.Mastery.Hearth;
	if (bFell && !Gain.Killer.IsEmpty() && !Gain.Stolen.IsEmpty() && Gain.Beaten > 1) { return BSNemesisLines::Again(Gain.Killer, Gain.Beaten); }
	return bFell && !Gain.Killer.IsEmpty() ? BS_SAY("%s t'a eu", Gain.Killer) : Run.Cause;
}

FString BSMenuEndModel::BossLeftText(const FBSMenuEndRun& Run)
{
	const BSBestiaryLines::FLesson* Boss = Run.bWon || Run.BossLeft <= 0 ? nullptr : BSBestiaryLines::Lesson(Run.BossId);
	if (Boss == nullptr) { return FString(); }
	const FString Left = BSLangue::Percent(FMath::Min(Run.BossLeft, 100));
	return Run.FoeId == Run.BossId ? BS_SAY("Il lui restait %s", Left) : BS_SAY("%s : %s", BSLangue::Tr(FString(Boss->Name)), Left);
}

float BSMenuEndModel::Slam(float T, float Start, float Duration, float From)
{
	if (Duration <= 0.f || T >= Start + Duration)
	{
		return 1.f;
	}
	if (T <= Start)
	{
		return From;
	}
	const float X = (T - Start) / Duration - 1.f;
	const float C1 = 1.70158f;
	const float Back = 1.f + (C1 + 1.f) * X * X * X + C1 * X * X;
	return From + (1.f - From) * Back;
}

float BSMenuEndModel::Flash(float T, float At, float Duration)
{
	if (Duration <= 0.f || T < At || T > At + Duration)
	{
		return 0.f;
	}
	const float X = 1.f - (T - At) / Duration;
	return X * X;
}

FBSMenuEnd::FBSMenuEnd(const FBSMenuCatalog& InCatalog, const FBSMenuEndRun& InRun) : FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog), Run(InRun)
{
	if (const FBSMenuChoice* Map = Catalog.Map(Run.Map))
	{
		Run.Map = Map->Label;
	}
	AllSources = BSMenuEndModel::Sources(Catalog, Run);
	Items = BSMenuEndModel::Decisive(Catalog, Run);
	View = BSMenuEndModel::Mastery(Catalog, Run.Mastery);
	// Les points gagnés hors objectifs ont leur ligne : la liste fait toujours le total affiché
	int32 Rest = Run.Mastery.Gained;
	for (const FBSMenuObjective& Goal : Run.Mastery.Done)
	{
		Rest -= Goal.Pm;
	}
	if (Rest > 0 && !Run.Mastery.bCapped)
	{
		Run.Mastery.Done.Insert(FBSMenuObjective{FString(TEXT("match")), BS_TR("Partie terminée"), Rest}, 0);
	}
}

float FBSMenuEnd::Step(float Start, float Duration) const
{
	return Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, Start, Duration);
}

void FBSMenuEnd::Rebuild()
{
	using namespace BSMenuEndDetail;
	TArray<FBSMenuItem> Buttons;
	float X = Left;
	auto Add = [&](const FString& Id, const FString& Label, const FString& Key, EBSMenuItemKind Kind, float W)
	{
		FBSMenuItem It;
		It.Id = Id;
		It.Label = Label;
		It.Tag = Key;
		It.Kind = Kind;
		It.Rect = {X, 966.f, W, 62.f};
		X += W + 16.f;
		Buttons.Add(It);
	};
	Add(TEXT("replay"), Run.bOnline ? BS_TR("Rejouer ensemble") : T(TEXT("end.replay")), FString(Env.bPad ? TEXT("A") : TEXT("Entrée")), EBSMenuItemKind::Primary, 300.f);
	Add(LeaveId(), Run.bOnline ? BS_TR("Quitter l'équipe") : Run.bHub ? T(TEXT("end.hub")) : BS_TR("Accueil"), FString(Env.bPad ? TEXT("B") : TEXT("Échap")), EBSMenuItemKind::Button, 300.f);
	if (AllSources.Num() > Catalog.End.SourceKeep + 1)
	{
		Add(TEXT("details"), bDetails ? BS_TR("Résumé") : T(TEXT("end.details")), FString(Env.bPad ? TEXT("Y") : TEXT("Tab")), EBSMenuItemKind::Button, 240.f);
	}
	Page.Set(Buttons, TEXT("replay"));
}

void FBSMenuEnd::OnTick(float)
{
	const FBSMenuEndTuning& E = Catalog.End;
	if (!bChimed)
	{
		bChimed = true;
		if (!Run.bWon || !Run.bChimed)
		{
			Sound(Run.bWon ? EBSMenuSound::Victory : EBSMenuSound::Open);
		}
	}
	// La brique tombe : le coup de marteau et la flamme, avec l'image
	if (!bKindled && Time >= E.PmAt + 0.18f * E.PmS && Run.Mastery.Hearth.Lit.Num() > 0)
	{
		bKindled = true;
		Sound(EBSMenuSound::Kindle);
	}
	// Verrou : au moins LockS, puis QuietS sans aucun appui, jamais plus de LockMaxS
	if (!bReady && Time >= E.LockS && (Time >= E.LockMaxS || LastPress < 0.f || Time - LastPress >= E.QuietS))
	{
		bReady = true;
	}
}

bool FBSMenuEnd::OnInput(EBSMenuInput In)
{
	if (!bReady)
	{
		LastPress = Time;
		return true;
	}
	if (In == EBSMenuInput::Details && Page.Find(TEXT("details")) != nullptr)
	{
		bDetails = !bDetails;
		Sound(EBSMenuSound::Mode);
		Rebuild();
		return true;
	}
	if (In == EBSMenuInput::Start)
	{
		Sound(EBSMenuSound::Accept);
		Emit(TEXT("replay"));
		return true;
	}
	return false;
}

void FBSMenuEnd::OnAccept(const FBSMenuItem& Item)
{
	if (Item.Id == FString(TEXT("details")))
	{
		OnInput(EBSMenuInput::Details);
		return;
	}
	if (Item.Id == LeaveId())
	{
		Sound(EBSMenuSound::Accept);
		Leave();
		return;
	}
	Sound(EBSMenuSound::Accept);
	Emit(Item.Id);
}

void FBSMenuEnd::OnConfirmed(const FBSMenuEvent& E)
{
	Emit(TEXT("online.leave"));
	Emit(E.Id, E.Arg);
}

void FBSMenuEnd::GoOffline()
{
	if (!Run.bOnline) { return; }
	Run.bOnline = false;
	Confirm.bOpen = false; // « Quitter l'équipe ? » n'a plus d'objet
	Rebuild();
}

void FBSMenuEnd::Leave()
{
	if (Run.bOnline && Run.bHost)
	{
		// Son départ ferme le salon où l'équipe allait se retrouver
		Ask(BS_TR("Quitter l'équipe ?"), BS_TR("Tu es l'hôte : le salon se ferme et tes amis sont renvoyés à l'accueil."), BS_TR("Quitter l'équipe"), BS_TR("Rester"), {LeaveId(), FString()});
		return;
	}
	if (Run.bOnline) { Emit(TEXT("online.leave")); }
	Emit(LeaveId());
}

void FBSMenuEnd::OnBack()
{
	Sound(EBSMenuSound::Back);
	Leave();
}

void FBSMenuEnd::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuEndDetail;
	const FBSMenuEndTuning& E = Catalog.End;
	const float W = C.Width();
	const float Veil = Step(0.f, 0.5f);
	// La scène reste visible au centre : voiles latéraux sous les textes, tranche sombre sous les boutons
	const FBSMenuColor Side = Run.bWon ? InkGround : FBSMenuColor{0.045f, 0.026f, 0.028f, 1.f};
	if (!Run.bWon)
	{
		C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, Side.WithA(0.34f * Veil));
	}
	C.Gradient({0.f, 0.f, W * 0.48f, IBSMenuCanvas::Height}, true, {{0.f, Side.WithA(0.94f * Veil)}, {0.62f, Side.WithA(0.78f * Veil)}, {1.f, Side.WithA(0.f)}});
	C.Gradient({W * 0.56f, 0.f, W * 0.44f, IBSMenuCanvas::Height}, true, {{0.f, Side.WithA(0.f)}, {0.42f, Side.WithA(0.72f * Veil)}, {1.f, Side.WithA(0.9f * Veil)}});
	C.Gradient({0.f, 880.f, W, 200.f}, false, {{0.f, Side.WithA(0.f)}, {1.f, Side.WithA(0.88f * Veil)}});
	PaintHead(C);
	PaintLeft(C);
	PaintTeam(C);
	PaintRight(C);
	const float B = Step(E.ButtonsAt, E.ButtonsS);
	{
		const FBSMenuLayer Layer(C, B * (bReady || Env.bReduceMotion ? 1.f : 0.45f), 0.f, 18.f * (1.f - B));
		DrawItems(C);
	}
	const float FlashK = Env.bPhotosensitive || Env.bReduceMotion || !Run.bWon ? 0.f : BSMenuEndModel::Flash(Time, E.FlashAt, E.FlashS) * E.FlashAlpha;
	if (FlashK > 0.f)
	{
		C.Gradient({0.f, 0.f, W, 460.f}, false, {{0.f, FBSMenuColor{1.f, 0.93f, 0.76f, FlashK}}, {1.f, FBSMenuColor{1.f, 0.93f, 0.76f, 0.f}}});
	}
}

void FBSMenuEnd::PaintHead(IBSMenuCanvas& C) const
{
	using namespace BSMenuEndDetail;
	const FBSMenuEndTuning& E = Catalog.End;
	const FBSMenuHero* H = Catalog.Hero(Run.Hero);
	const float K = Step(0.f, E.TitleS * 0.6f);
	const float Scale = Env.bReduceMotion ? 1.f : BSMenuEndModel::Slam(Time, 0.f, E.TitleS, E.TitleFrom);
	{
		const FBSMenuLayer Layer(C, K);
		const FBSMenuTextStyle Style = BSMenuDraw::Title(136.f, Run.bWon ? GoldLight : Ink);
		C.Text(Left - 6.f, 186.f, (Run.bWon ? BS_TR("Victoire") : BS_TR("Défaite")), Style, Scale);
	}
	const float Hd = Step(E.HeadAt, E.HeadS);
	const FBSMenuLayer Layer(C, Hd, -16.f * (1.f - Hd));
	const FString Kick = BSMenuEndModel::Kicker(Texts, Run);
	if (!Kick.IsEmpty())
	{
		C.TextFit(Left, 64.f, 900.f, Kick, BSMenuDraw::Label(20.f, Gold));
	}
	const FString BossLeft = BSMenuEndModel::BossLeftText(Run);
	if (BossLeft.IsEmpty())
	{
		C.Gradient({Left, 214.f, LeftW, 2.f}, true, {{0.f, Run.bWon ? Gold : Red}, {1.f, (Run.bWon ? Gold : Red).WithA(0.f)}});
	}
	else
	{
		// Le trait sous « Défaite » devient la vie du boss, arrêtée où le joueur l'a laissée ; elle descend de plein jusque-là
		const float Share = static_cast<float>(FMath::Clamp(Run.BossLeft, 1, 100)) / 100.f;
		const float Fall = Env.bReduceMotion ? 1.f : Step(E.HeadAt + E.HeadS, 0.9f);
		const FBSMenuRect Track{Left, 210.f, LeftW, 9.f};
		C.Box(Track, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
		C.Box({Track.X, Track.Y, Track.W * FMath::Lerp(1.f, Share, Fall), Track.H}, Red);
		C.Box({Track.X + Track.W * FMath::Lerp(1.f, Share, Fall) - 1.f, Track.Y - 5.f, 2.f, Track.H + 10.f}, Ink);
		C.Frame(Track, 1.f, Red.WithA(0.45f));
	}
	const BSBestiaryLines::FLesson* Foe = Run.bWon ? nullptr : BSBestiaryLines::Lesson(Run.FoeId);
	// Carte volée par « Ton bourreau » : une ligne de plus, qui ne remplace jamais la règle pour le battre
	const FString Stolen = Foe ? Run.Mastery.Hearth.Stolen : FString();
	const float Lead = Stolen.IsEmpty() ? 28.f : 25.f;
	float Y = !Foe ? 252.f : (Stolen.IsEmpty() ? 247.f : 244.f);
	const FString Cause = BSMenuEndModel::Cause(Run);
	if (!Cause.IsEmpty())
	{
		C.Text(Left, Y, Cause, BSMenuDraw::Strong(24.f, FBSMenuColor{0.96f, 0.42f, 0.34f, 1.f}));
		if (!BossLeft.IsEmpty()) { C.Text(Left + LeftW, Y, BossLeft, BSMenuDraw::Strong(20.f, Ink).Aligned(EBSMenuAlign::Right)); }
		Y += Foe ? Lead : 34.f;
	}
	if (Foe)
	{
		C.TextFit(Left, Y, LeftW + 60.f, BSLangue::Tr(FString(Foe->Rule)), BSMenuDraw::Body(20.f, Ink));
		Y += Lead;
	}
	if (!Stolen.IsEmpty())
	{
		// Le cuivre de son annonce en jeu
		C.TextFit(Left, Y, LeftW + 60.f, BSNemesisLines::Keeps(Stolen), BSMenuDraw::Body(20.f, FBSMenuColor{0.90f, 0.66f, 0.43f, 1.f}));
		Y += Lead;
	}
	C.TextFit(Left, Y, LeftW, BSMenuEndModel::Subtitle(Texts, Run, H != nullptr ? H->Name : FString()), BSMenuDraw::Body(22.f), 18.f);
}

void FBSMenuEnd::PaintTeam(IBSMenuCanvas& C) const
{
	using namespace BSMenuEndDetail;
	if (Run.Team.Num() < 2) { return; }
	const FBSMenuEndTuning& E = Catalog.End;
	const float X = C.Width() - 96.f - RightW;
	const TArray<BSTeamDeeds::EDeed> Deeds = BSTeamDeeds::Share(Run.Team);
	{
		const FBSMenuLayer Head(C, Step(E.RightAt, E.ColS));
		BSMenuDraw::Section(C, X, 70.f, RightW, BS_TR("Ensemble"));
	}
	const float RowH = Run.Team.Num() > 3 ? 56.f : 64.f;
	for (int32 I = 0; I < Run.Team.Num(); ++I)
	{
		// Les équipiers arrivent l'un après l'autre, comme ils sont entrés dans l'arène
		const float A = Step(E.RightAt + 0.15f + 0.18f * static_cast<float>(I), E.ColS);
		const FBSMenuLayer Row(C, A, 24.f * (1.f - A));
		const FBSTeamMate& M = Run.Team[I];
		const FBSMenuHero* H = Catalog.Hero(M.HeroId);
		const TArray<FBSMenuColor>& Hues = Catalog.PlayerColors;
		const FBSMenuColor Hue = Hues.Num() > 0 && M.Slot > 0 ? Hues[(M.Slot - 1) % Hues.Num()] : Steel;
		const float Y = 88.f + RowH * static_cast<float>(I);
		C.Box({X, Y + 4.f, 4.f, RowH - 14.f}, Hue);
		const FString Who = H != nullptr ? H->Name : BS_TR("Équipier");
		const FString Name = M.Slot == Run.MySlot ? BS_SAY("%s (toi)", Who) : Who;
		const FString Number = BSMenuFormat::GroupDigits(Deeds[I] == BSTeamDeeds::EDeed::Damage ? M.Damage : M.Kills);
		C.TextFit(X + 18.f, Y + 21.f, RightW - 18.f, Name, BSMenuDraw::Body(18.f, Soft));
		C.TextFit(X + 18.f, Y + 45.f, RightW - 18.f, BSTeamDeeds::Text(Deeds[I], M, Number), BSMenuDraw::Title(25.f, M.Slot == Run.MySlot ? GoldLight : Ink), 20.f);
	}
}

void FBSMenuEnd::PaintLeft(IBSMenuCanvas& C) const
{
	using namespace BSMenuEndDetail;
	const FBSMenuEndTuning& E = Catalog.End;
	const float K = Step(E.LeftAt, E.ColS);
	const FBSMenuLayer Layer(C, K, -E.SlidePx * (1.f - K));
	const float Count = Step(E.CountAt, E.CountS);
	// Une ligne de plus au-dessus quand une carte est volée : le titre lui laisse de l'air
	BSMenuDraw::Section(C, Left, !Run.bWon && !Run.Mastery.Hearth.Stolen.IsEmpty() ? 356.f : 348.f, LeftW, T(TEXT("end.section_summary")));
	// Un grand chiffre, le reste plus petit à côté : ce que le joueur a fait, d'abord
	float Y = 378.f;
	const bool bDamage = Run.Damage >= 0;
	if (bDamage)
	{
		C.TextFit(Left, Y + 58.f, LeftW, BSMenuFormat::GroupDigits(static_cast<int64>(static_cast<double>(Run.Damage) * static_cast<double>(Count))), BSMenuDraw::Number(68.f), 40.f);
		C.Text(Left + 2.f, Y + 88.f, T(TEXT("end.tile_damage")), BSMenuDraw::Body(20.f, Dim));
		Y += 112.f;
	}
	struct FCell
	{
		FString Label;
		FString Value;
	};
	TArray<FCell> Cells;
	Cells.Add(FCell{T(TEXT("end.tile_time")), BSMenuFormat::Clock(Run.Time * Count)});
	Cells.Add(FCell{T(TEXT("end.tile_kills")), BSMenuFormat::GroupDigits(FMath::RoundToInt(static_cast<float>(Run.Kills) * Count))});
	if (Run.Bosses >= 0)
	{
		Cells.Add(FCell{T(TEXT("end.tile_bosses")), FString::FromInt(Run.Bosses)});
	}
	const float CellW = LeftW / static_cast<float>(FMath::Max(Cells.Num(), 2));
	for (int32 I = 0; I < Cells.Num(); ++I)
	{
		const float X = Left + CellW * static_cast<float>(I);
		C.Text(X, Y + 40.f, Cells[I].Value, BSMenuDraw::Number(42.f));
		C.Text(X, Y + 68.f, Cells[I].Label, BSMenuDraw::Body(20.f, Dim));
	}
	if (!Run.Mastery.bKnown)
	{
		return;
	}
	Y = 628.f;
	BSMenuDraw::Section(C, Left, Y, LeftW, T(TEXT("end.section_mastery")));
	const float Pm = Step(E.PmAt, E.PmS);
	const FBSMenuTextStyle Big = BSMenuDraw::Number(54.f, Run.Mastery.Gained > 0 ? GoldLight : Soft);
	const FString Gain = FString(TEXT("+")) + FString::FromInt(FMath::RoundToInt(static_cast<float>(Run.Mastery.Gained) * Pm));
	C.Text(Left, Y + 64.f, Gain, Big);
	C.Text(Left + C.TextWidth(Gain, Big) + 10.f, Y + 64.f,
		Run.Mastery.bCapped ? T(TEXT("end.pm_unit")) + FString(TEXT("  ·  ")) + T(TEXT("end.pm_capped")) : T(TEXT("end.pm_unit")), BSMenuDraw::Body(20.f, Dim));
	float OY = Y + 102.f;
	if (Run.Mastery.Done.Num() == 0)
	{
		C.Text(Left, OY, T(TEXT("meta.no_objective")), BSMenuDraw::Body(20.f, Dim));
	}
	const int32 MaxDone = Run.Mastery.Done.Num() > 4 ? 3 : 4;
	for (int32 I = 0; I < Run.Mastery.Done.Num() && I < MaxDone; ++I)
	{
		const float A = Step(E.ObjectivesAt + E.ObjectiveGap * static_cast<float>(I), E.ObjectiveS);
		const FBSMenuLayer Row(C, A, -20.f * (1.f - A));
		C.TextFit(Left, OY, LeftW - 80.f, Run.Mastery.Done[I].Label, BSMenuDraw::Body(20.f));
		C.Text(Left + LeftW, OY, FString(TEXT("+")) + FString::FromInt(Run.Mastery.Done[I].Pm), BSMenuDraw::Number(21.f, GoldLight).Aligned(EBSMenuAlign::Right));
		OY += 30.f;
	}
	if (Run.Mastery.Done.Num() > MaxDone)
	{
		C.Text(Left, OY, BS_COUNT(Run.Mastery.Done.Num() - MaxDone, "+%d objectif", "+%d objectifs"), BSMenuDraw::Body(19.f, Dim));
	}
	const float RankAt = E.ObjectivesAt + E.ObjectiveGap * static_cast<float>(FMath::Min(Run.Mastery.Done.Num(), 4)) + E.RankDelay;
	const float R = Step(RankAt, E.RankS);
	const float BY = 886.f;
	C.Text(Left, BY, View.RankText, BSMenuDraw::Title(28.f, View.bRankUp ? GoldLight : Ink));
	C.Text(Left + LeftW, BY, View.ProgressText, BSMenuDraw::Body(19.f, Soft).Aligned(EBSMenuAlign::Right));
	const FBSMenuRect Track{Left, BY + 14.f, LeftW, 9.f};
	C.Box(Track, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
	C.Box({Track.X, Track.Y, Track.W * View.RatioBefore, Track.H}, FBSMenuColor{0.62f, 0.47f, 0.2f, 1.f});
	const float Gained = Track.W * (View.RatioAfter - View.RatioBefore) * R;
	C.Box({Track.X + Track.W * View.RatioBefore, Track.Y, Gained, Track.H}, FBSMenuColor{1.f, 0.93f, 0.74f, 1.f});
	C.Frame(Track, 1.f, Gold.WithA(0.35f));
	C.Text(Left, BY + 48.f, View.NextText, BSMenuDraw::Body(19.f, Dim));
}

void FBSMenuEnd::PaintRight(IBSMenuCanvas& C) const
{
	using namespace BSMenuEndDetail;
	const FBSMenuEndTuning& E = Catalog.End;
	const float X = C.Width() - 96.f - RightW;
	const float K = Step(E.RightAt, E.ColS);
	const FBSMenuLayer Layer(C, K, E.SlidePx * (1.f - K));
	const TArray<FBSMenuSource> Rows = BSMenuEndModel::Rounded(bDetails ? AllSources : BSMenuEndModel::Compact(Texts, AllSources, E.SourceKeep));
	const float RowH = 48.f;
	const float ItemH = 100.f;
	// Colonne posée sur le bas : le haut de l'écran reste à la scène
	const float BarsH = Rows.Num() > 0 ? 40.f + RowH * static_cast<float>(Rows.Num()) : 0.f;
	// Le bandeau du Foyer occupe le bas de la colonne : deux objets au plus au-dessus de lui
	const bool bHearth = Run.Mastery.Hearth.bKnown;
	const bool bUnlock = Run.Mastery.Unlocked.Num() > 0;
	const float UnlockH = bUnlock ? 70.f : 0.f;
	const float Floor = bHearth ? 1028.f - UnlockH - BSMenuHearth::GainH : 926.f;
	const int32 Most = bHearth && bUnlock ? 1 : 2;
	const int32 ShownItems = bDetails ? (bHearth ? 0 : FMath::Min(Items.Num(), 2)) : FMath::Min(Items.Num(), bHearth ? Most : Items.Num());
	const float ItemsH = ShownItems > 0 ? 30.f + (ItemH + 10.f) * static_cast<float>(ShownItems) : 0.f;
	float Y = (bHearth ? Floor - 24.f : Floor) - BarsH - (ShownItems > 0 ? ItemsH + 36.f : 0.f);
	if (ShownItems > 0)
	{
		BSMenuDraw::Section(C, X, Y, RightW, T(TEXT("recap.items_title")));
		Y += 20.f;
		for (int32 I = 0; I < ShownItems; ++I)
		{
			const FBSMenuDecisive& D = Items[I];
			const float A = Step(E.ItemsAt + E.ItemsGap * static_cast<float>(I), E.ItemsS);
			const FBSMenuLayer Row(C, A, 28.f * (1.f - A));
			const FBSMenuRect R{X, Y, RightW, ItemH};
			const FBSMenuColor Tint = BSMenuRarity::Color(D.Rarity);
			BSMenuDraw::Panel(C, R, Tint, 0.74f);
			C.Image(D.Emblem.IsEmpty() ? Catalog.CardFallback : D.Emblem, {R.X + 18.f, R.Y + 14.f, 72.f, 72.f}, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
			const float TX = R.X + 110.f;
			const float Room = RightW - 110.f - (D.Share >= 0.f ? 132.f : 20.f);
			C.Text(TX, R.Y + 28.f, BSMenuRarity::Name(D.Rarity), BSMenuDraw::Strong(18.f, Tint));
			C.TextFit(TX, R.Y + 57.f, Room, D.Name, BSMenuDraw::Title(28.f), 22.f);
			C.TextFit(TX, R.Y + 83.f, Room, D.Reason, BSMenuDraw::Body(18.f, Soft));
			if (D.Share >= 0.f)
			{
				C.Text(R.Right() - 20.f, R.Y + 52.f, BSMenuFormat::Share(D.Share), BSMenuDraw::Number(31.f).Aligned(EBSMenuAlign::Right));
				C.Text(R.Right() - 20.f, R.Y + 78.f, BS_TR("des dégâts"), BSMenuDraw::Body(18.f, Dim).Aligned(EBSMenuAlign::Right));
			}
			Y += ItemH + 10.f;
		}
		Y += 46.f;
	}
	const FBSMenuHero* H = Catalog.Hero(Run.Hero);
	const FBSMenuColor HeroTint = H != nullptr ? H->Color : Steel;
	if (Rows.Num() > 0)
	{
		BSMenuDraw::Section(C, X, Y, RightW, T(TEXT("recap.sources_title")));
		Y += 38.f;
		const float B = Step(E.BarsAt, E.BarsS);
		for (const FBSMenuSource& S : Rows)
		{
			const bool bOther = S.Key == FString(TEXT("other"));
			const FBSMenuColor Tint = bOther ? Dim : (S.Rarity.IsEmpty() ? HeroTint : BSMenuRarity::Color(S.Rarity));
			C.TextFit(X, Y, RightW - 100.f, S.Label, BSMenuDraw::Body(20.f, bOther ? Dim : Ink));
			C.Text(X + RightW, Y, BSMenuFormat::Share(S.Share), BSMenuDraw::Number(21.f).Aligned(EBSMenuAlign::Right));
			BSMenuDraw::Bar(C, {X, Y + 9.f, RightW, 6.f}, S.Share * B, Tint.WithA(0.92f));
			Y += RowH;
		}
	}
	if (bHearth)
	{
		const float Rise = Step(E.PmAt, E.PmS);
		BSMenuHearth::PaintGain(C, {X, Floor, RightW, BSMenuHearth::GainH}, Run.Mastery.Hearth, Rise, Env.bReduceMotion ? 0.f : Time);
	}
	// Un déblocage de maîtrise garde sa ligne, Foyer ou non
	if (bUnlock)
	{
		FString Names;
		for (const FString& N : Run.Mastery.Unlocked)
		{
			Names = Names.IsEmpty() ? N : Names + FString(TEXT(", ")) + N;
		}
		const FBSMenuRect R{X, 966.f, RightW, 62.f};
		BSMenuDraw::Panel(C, R, Gold, 0.8f);
		C.Text(R.X + 24.f, R.Y + 39.f, BS_TR("Débloqué"), BSMenuDraw::Strong(20.f, Gold));
		C.TextFit(R.X + 130.f, R.Y + 40.f, R.W - 150.f, Names, BSMenuDraw::Title(26.f, GoldLight), 20.f);
	}
}
