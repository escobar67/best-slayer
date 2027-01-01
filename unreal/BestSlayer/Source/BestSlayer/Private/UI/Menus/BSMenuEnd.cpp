#include "UI/Menus/BSMenuEnd.h"
#include "Core/BSLangue.h"

#include "Enemies/BSBestiaryLines.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuEndDetail
{
	using namespace BSMenuTint;

	constexpr float Left = 96.f;

	struct FCell
	{
		FString Label;
		FString Value;
	};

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

	/** Les chiffres de la partie, dégâts d'abord s'ils sont connus ; Count : part déjà comptée. */
	TArray<FCell> Figures(const FBSMenuCatalog& Catalog, const FBSMenuEndRun& Run, float Count)
	{
		TArray<FCell> Out;
		if (Run.Damage >= 0) { Out.Add(FCell{Catalog.T(TEXT("end.tile_damage")), BSMenuFormat::GroupDigits(static_cast<int64>(static_cast<double>(Run.Damage) * static_cast<double>(Count)))}); }
		Out.Add(FCell{Catalog.T(TEXT("end.tile_time")), BSMenuFormat::Clock(Run.Time * Count)});
		Out.Add(FCell{Catalog.T(TEXT("end.tile_kills")), BSMenuFormat::GroupDigits(FMath::RoundToInt(static_cast<float>(Run.Kills) * Count))});
		if (Run.Bosses >= 0) { Out.Add(FCell{Catalog.T(TEXT("end.tile_bosses")), FString::FromInt(Run.Bosses)}); }
		return Out;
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

FString BSMenuEndModel::PlaceFile(const FBSMenuCatalog& Catalog, const FString& MapId, bool bWon)
{
	const FString Known = Catalog.Map(MapId) != nullptr ? MapId : FString(TEXT("fonderie"));
	return FString(TEXT("fin_")) + Known + (bWon ? TEXT("_victoire.jpg") : TEXT("_defaite.jpg"));
}

FString BSMenuEndModel::RecordText(const FBSMenuRunRecord& Record)
{
	if (Record.Time <= 0.f) { return FString(); }
	if (Record.bNew) { return Record.bShort ? BS_TR("Nouveau record en partie courte") : BS_TR("Nouveau record en partie complète"); }
	return BSLangue::Fill(Record.bShort ? BS_TR("Record en partie courte : %s") : BS_TR("Record en partie complète : %s"), {BSMenuFormat::RecordTime(Record.Time, Record.Pace)});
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
			if (S.Rarity.IsEmpty())
			{
				// Aucun objet pris ne porte cet effet : c'est une transformation
				for (const FBSMenuTagRule& F : Catalog.FormNames)
				{
					if (F.Tag == Special) { S.Label = BSLangue::Tr(F.Piece); }
				}
			}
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
		if (Effect != nullptr)
		{
			// Deux objets au même effet se partagent ce qu'il a fait, selon leurs exemplaires
			int32 Mine = 0, Every = 0;
			for (const FBSMenuPicked& Other : Run.Picked)
			{
				if (Other.Special != P.Special) { continue; }
				Every += FMath::Max(Other.Count, 1);
				Mine += Other.Id == P.Id ? FMath::Max(Other.Count, 1) : 0;
			}
			const int64 Damage = Effect->Damage * Mine / FMath::Max(Every, 1);
			D.Share = Part(Damage, Total);
			D.Reason = Catalog.Texts.Format(TEXT("recap.item_effect_short"), {BSMenuFormat::GroupDigits(Damage)});
		}
		else if (!P.Kit.IsEmpty() && D.Reason.IsEmpty())
		{
			// Ce qu'il ajoute aux coups de la compétence ne se compte pas à part : on dit ce qu'il fait, jamais la part de la compétence entière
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
	return bFell && !Run.Mastery.Hearth.Killer.IsEmpty() ? BS_SAY("%s t'a eu", Run.Mastery.Hearth.Killer) : Run.Cause;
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
	Scene = BSMenuEndModel::PlaceFile(Catalog, Run.Map, Run.bWon);
	bCold = Run.Map == FString(TEXT("cour"));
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
	const FBSMenuEndTuning& E = Catalog.End;
	const float Veil = Step(0.f, 0.5f);
	// L'arène de la partie, vue de deux endroits : son repère derrière le héros debout, ou le sol où se tient ce qui l'a eu
	if (Run.bWon) { PaintWon(C, Veil); }
	else { PaintLost(C, Veil); }
	const float B = Step(E.ButtonsAt, E.ButtonsS);
	{
		const FBSMenuLayer Layer(C, B * (bReady || Env.bReduceMotion ? 1.f : 0.45f), 0.f, 18.f * (1.f - B));
		DrawItems(C);
	}
	const float FlashK = Env.bPhotosensitive || Env.bReduceMotion || !Run.bWon ? 0.f : BSMenuEndModel::Flash(Time, E.FlashAt, E.FlashS) * E.FlashAlpha;
	if (FlashK > 0.f)
	{
		C.Gradient({0.f, 0.f, C.Width(), 460.f}, false, {{0.f, FBSMenuColor{1.f, 0.93f, 0.76f, FlashK}}, {1.f, FBSMenuColor{1.f, 0.93f, 0.76f, 0.f}}});
	}
}

/** Victoire : le héros devant le repère de l'arène (anneaux, dôme, porte de four), à droite ; à gauche son titre, ses chiffres en ligne et les cartes qui ont porté la partie. */
void FBSMenuEnd::PaintWon(IBSMenuCanvas& C, float Veil) const
{
	using namespace BSMenuEndDetail;
	const FBSMenuEndTuning& E = Catalog.End;
	const FBSMenuHero* H = Catalog.Hero(Run.Hero);
	const float W = C.Width();
	const bool bNarrow = W < 1600.f;
	const float SideW = FMath::Clamp(W * 0.27f, 440.f, 580.f);
	const float SideX = W - Left - SideW;
	const float MainW = FMath::Min(SideX - (bNarrow ? 92.f : 56.f) - Left, 1120.f);
	C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, InkGround.WithA(Veil));
	BSMenuDraw::Place(C, *Scene, 0.86f, 1.f, Veil);
	if (H != nullptr && !H->Cut.IsEmpty())
	{
		// Une lueur à la couleur du lieu l'en détache, puis ses jambes se perdent dans l'ombre du bas
		const FBSMenuPoint Size = C.ImageSize(H->Cut);
		const float K = Step(0.1f, 0.7f);
		const float Tall = bNarrow ? 700.f : 880.f;
		const float Wide = Size.Y > 0.f ? Tall * Size.X / Size.Y : 0.f;
		const FBSMenuRect R{SideX + (SideW - Wide) * 0.5f + (bNarrow ? 52.f : 10.f), bNarrow ? 130.f : 110.f, Wide, Tall};
		const FBSMenuLayer Layer(C, K, 40.f * (1.f - K));
		C.Glow({R.X + Wide * 0.36f, R.Y + Tall * 0.2f, Wide * 0.28f, Tall * 0.3f}, 190.f, bCold ? FBSMenuColor{0.5f, 0.72f, 1.f, 0.16f} : FBSMenuColor{1.f, 0.72f, 0.42f, 0.2f});
		C.Image(H->Cut, R, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
	}
	C.Gradient({0.f, 0.f, Left + MainW + (bNarrow ? 110.f : 60.f), IBSMenuCanvas::Height}, true, {{0.f, InkGround.WithA(0.84f * Veil)}, {bNarrow ? 0.84f : 0.8f, InkGround.WithA((bNarrow ? 0.8f : 0.74f) * Veil)}, {1.f, InkGround.WithA(0.f)}});
	C.Gradient({0.f, 700.f, W, 380.f}, false, {{0.f, InkGround.WithA(0.f)}, {0.5f, InkGround.WithA(0.7f * Veil)}, {1.f, InkGround.WithA(0.92f * Veil)}});
	{
		const FBSMenuLayer Layer(C, Step(0.f, E.TitleS * 0.6f));
		const float Scale = Env.bReduceMotion ? 1.f : BSMenuEndModel::Slam(Time, 0.f, E.TitleS, E.TitleFrom);
		C.Text(Left - 6.f, 190.f, BS_TR("Victoire"), BSMenuDraw::Title(136.f, GoldLight), Scale);
	}
	{
		const float Hd = Step(E.HeadAt, E.HeadS);
		const FBSMenuLayer Layer(C, Hd, -16.f * (1.f - Hd));
		const FString Kick = BSMenuEndModel::Kicker(Texts, Run);
		if (!Kick.IsEmpty()) { C.TextFit(Left, 66.f, MainW, Kick, BSMenuDraw::Label(20.f, Gold)); }
		C.Gradient({Left, 216.f, MainW, 2.f}, true, {{0.f, Gold}, {1.f, Gold.WithA(0.f)}});
		C.TextFit(Left, 254.f, MainW, BSMenuEndModel::Subtitle(Texts, Run, H != nullptr ? H->Name : FString()), BSMenuDraw::Body(22.f), 18.f);
	}
	{
		// Les chiffres sur une ligne, celui des dégâts en grand
		const float K = Step(E.LeftAt, E.ColS);
		const FBSMenuLayer Layer(C, K, -E.SlidePx * (1.f - K));
		const TArray<FCell> Cells = Figures(Catalog, Run, Step(E.CountAt, E.CountS));
		const float Unit = MainW / (static_cast<float>(Cells.Num()) + (Run.Damage >= 0 ? 0.6f : 0.f));
		float X = Left;
		for (int32 I = 0; I < Cells.Num(); ++I)
		{
			const bool bBig = I == 0 && Run.Damage >= 0;
			const float Room = Unit * (bBig ? 1.6f : 1.f);
			C.TextFit(X, 338.f, Room - 24.f, Cells[I].Value, BSMenuDraw::Number(bBig ? 72.f : 46.f), 30.f);
			C.TextFit(X + 2.f, 368.f, Room - 24.f, Cells[I].Label, BSMenuDraw::Body(20.f, Soft));
			X += Room;
		}
		const FBSMenuRunRecord& Best = Run.Mastery.Record;
		C.TextFit(Left + 2.f, 402.f, MainW, BSMenuEndModel::RecordText(Best), BSMenuDraw::Strong(19.f, Best.bNew ? GoldLight : Soft));
	}
	float LowY = 716.f;
	if (bDetails || Items.Num() == 0) { LowY = 446.f; }
	else
	{
		{
			const FBSMenuLayer Head(C, Step(E.ItemsAt, E.ItemsS));
			BSMenuDraw::Section(C, Left, 442.f, MainW, T(TEXT("recap.items_title")));
		}
		const float Cell = (MainW - 48.f) / 3.f;
		for (int32 I = 0; I < Items.Num() && I < 3; ++I)
		{
			const FBSMenuDecisive& D = Items[I];
			const float A = Step(E.ItemsAt + E.ItemsGap * static_cast<float>(I), E.ItemsS);
			const FBSMenuLayer Row(C, A, 0.f, 24.f * (1.f - A));
			const float X = Left + (Cell + 24.f) * static_cast<float>(I);
			const FBSMenuColor Tint = BSMenuRarity::Color(D.Rarity);
			const FBSMenuRect Art{X, 462.f, 100.f, 100.f};
			C.Glow(Art.Grow(-34.f), 56.f, Tint.WithA(0.5f));
			C.Image(D.Emblem.IsEmpty() ? Catalog.CardFallback : D.Emblem, Art, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
			const float TX = Art.Right() + 18.f;
			const float Room = Cell - 118.f;
			C.TextFit(TX, D.Share >= 0.f ? 486.f : 518.f, Room, BSMenuRarity::Name(D.Rarity), BSMenuDraw::Strong(18.f, Tint));
			if (D.Share >= 0.f)
			{
				C.Text(TX, 526.f, BSMenuFormat::Share(D.Share), BSMenuDraw::Number(34.f));
				C.TextFit(TX, 552.f, Room, BS_TR("des dégâts"), BSMenuDraw::Body(18.f, Soft));
			}
			C.TextFit(X, 602.f, Cell, D.Name, BSMenuDraw::Title(29.f), 22.f);
			(void)C.Paragraph(X, 636.f, Cell, D.Reason, BSMenuDraw::Body(18.f, Soft), 24.f, 2);
		}
	}
	{
		const float K = Step(E.LeftAt, E.ColS);
		const FBSMenuLayer Layer(C, K, -E.SlidePx * (1.f - K));
		const float Half = (MainW - 56.f) * 0.5f;
		if (Run.Mastery.bKnown) { PaintMastery(C, Left, LowY, Half); }
		PaintSources(C, Run.Mastery.bKnown ? Left + Half + 56.f : Left, LowY, Half);
	}
	// À droite, sur les jambes du héros : l'équipe, ce que le Foyer a reçu, ce qui s'est débloqué
	const float K = Step(E.RightAt, E.ColS);
	const FBSMenuLayer Layer(C, K, E.SlidePx * (1.f - K));
	float Floor = 1028.f;
	if (Run.Mastery.Unlocked.Num() > 0)
	{
		Floor -= 62.f;
		PaintUnlock(C, {SideX, Floor, SideW, 62.f});
		Floor -= 12.f;
	}
	if (Run.Mastery.Hearth.bKnown)
	{
		Floor -= BSMenuHearth::GainH(SideW);
		BSMenuHearth::PaintGain(C, {SideX, Floor, SideW, BSMenuHearth::GainH(SideW)}, Run.Mastery.Hearth, Step(E.PmAt, E.PmS), Env.bReduceMotion ? 0.f : Time);
		Floor -= 16.f;
	}
	const float RowH = Run.Team.Num() > 3 ? 60.f : 68.f;
	const float TeamH = TeamHeight(RowH);
	if (TeamH > 0.f)
	{
		C.Gradient({SideX - 60.f, Floor - TeamH - 40.f, SideW + 156.f, TeamH + 40.f}, false, {{0.f, InkGround.WithA(0.f)}, {0.25f, InkGround.WithA(0.72f)}, {1.f, InkGround.WithA(0.84f)}});
		PaintTeam(C, SideX, Floor - TeamH, SideW, RowH);
	}
}

/** Défaite : ce qui t'a eu se dresse sur la dalle, en haut à gauche, avec son nom et comment le battre ; dessous, trois colonnes au sol. */
void FBSMenuEnd::PaintLost(IBSMenuCanvas& C, float Veil) const
{
	using namespace BSMenuEndDetail;
	const FBSMenuEndTuning& E = Catalog.End;
	const float W = C.Width();
	const bool bNarrow = W < 1600.f;
	// L'équipe prend de la hauteur, pas de la largeur : le tueur et le verdict gardent la leur en 4:3
	const float MateH = bNarrow ? 100.f : 84.f;
	const float TeamH = TeamHeight(MateH);
	const float TeamW = TeamH > 0.f ? (bNarrow ? 372.f : 520.f) : 0.f;
	const FBSMenuColor Night{0.024f, 0.028f, 0.038f, 1.f};
	C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, Night.WithA(Veil));
	BSMenuDraw::Place(C, *Scene, 0.72f, 1.f, Veil);
	C.Gradient({0.f, 0.f, W, 560.f}, false, {{0.f, Night.WithA(0.12f * Veil)}, {0.7f, Night.WithA(0.f)}, {1.f, Night.WithA(0.3f * Veil)}});
	C.Gradient({0.f, 560.f, W, 520.f}, false, {{0.f, Night.WithA(0.3f * Veil)}, {0.2f, Night.WithA(0.7f * Veil)}, {1.f, Night.WithA(0.88f * Veil)}});
	const BSBestiaryLines::FLesson* Foe = BSBestiaryLines::Lesson(Run.FoeId);
	float X = Left;
	if (Foe)
	{
		const FString Art = BSBestiaryLines::Portrait(Run.FoeId);
		const FBSMenuPoint Size = C.ImageSize(Art);
		const bool bCrowd = bNarrow && TeamW > 0.f;
		const float RoomW = bCrowd ? 440.f : (bNarrow ? 380.f : 470.f);
		constexpr float FootY = 560.f;
		if (Size.X > 0.f && Size.Y > 0.f)
		{
			const float Fit = FMath::Min(RoomW / Size.X, 500.f / Size.Y);
			const FBSMenuRect R{Left - (bCrowd ? 92.f : 30.f) + (RoomW - Size.X * Fit) * 0.5f, FootY - Size.Y * Fit, Size.X * Fit, Size.Y * Fit};
			// Il s'avance d'un pas pendant que le titre tombe ; derrière lui, la braise de son attaque
			const float K = Step(0.05f, 0.9f);
			const FBSMenuLayer Layer(C, K, -24.f * (1.f - K));
			C.Glow({R.X + R.W * 0.3f, R.Y + R.H * 0.25f, R.W * 0.4f, R.H * 0.4f}, 170.f, FBSMenuColor{0.62f, 0.12f, 0.08f, 0.34f});
			C.Glow({R.X + R.W * 0.16f, FootY - 14.f, R.W * 0.68f, 10.f}, 30.f, FBSMenuColor{0.f, 0.f, 0.f, 0.85f});
			C.Image(Art, R, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
		}
		X = Left + RoomW + (bCrowd ? -74.f : (bNarrow ? 14.f : 40.f));
	}
	const float HeadW = W - Left - X - (TeamW > 0.f ? TeamW + (bNarrow ? 36.f : 48.f) : 0.f);
	// L'ombre ne couvre que derrière les mots : le reste de l'arène se voit
	const float Ink0 = FMath::Min(HeadW, 760.f);
	C.Glow({X + 60.f, 150.f, Ink0 - 120.f, 250.f}, 170.f, Night.WithA(0.72f * Veil));
	{
		const FBSMenuLayer Layer(C, Step(0.f, E.TitleS * 0.6f));
		const float Scale = Env.bReduceMotion ? 1.f : BSMenuEndModel::Slam(Time, 0.f, E.TitleS, E.TitleFrom);
		C.Text(X - 6.f, 196.f, BS_TR("Défaite"), BSMenuDraw::Title(TeamW > 0.f && bNarrow ? 112.f : 124.f, Ink), Scale);
	}
	PaintVerdict(C, X, HeadW);
	if (TeamH > 0.f)
	{
		C.Glow({W - Left - TeamW + 30.f, 110.f, TeamW - 90.f, TeamH - 60.f}, 110.f, Night.WithA(0.85f * Veil));
		PaintTeam(C, W - Left - TeamW, 84.f, TeamW, MateH);
	}
	// Trois colonnes posées sur la dalle
	const float Gap = bNarrow ? 40.f : 60.f;
	const float ColW = FMath::Min((W - 2.f * Left - 2.f * Gap) / 3.f, 640.f);
	const float Stride = (W - 2.f * Left - ColW) * 0.5f;
	constexpr float Top = 624.f;
	{
		const float K = Step(E.LeftAt, E.ColS);
		const FBSMenuLayer Layer(C, K, 0.f, 30.f * (1.f - K));
		if (bDetails) { PaintSources(C, Left, Top, ColW); }
		else
		{
			BSMenuDraw::Section(C, Left, Top, ColW, T(TEXT("end.section_summary")));
			const TArray<FCell> Cells = Figures(Catalog, Run, Step(E.CountAt, E.CountS));
			const float Unit = ColW / (static_cast<float>(Cells.Num()) + (Run.Damage >= 0 ? 0.5f : 0.f));
			float At = Left;
			for (int32 I = 0; I < Cells.Num(); ++I)
			{
				const bool bBig = I == 0 && Run.Damage >= 0;
				const float Room = Unit * (bBig ? 1.5f : 1.f);
				C.TextFit(At, Top + 50.f, Room - 16.f, Cells[I].Value, BSMenuDraw::Number(bBig ? 46.f : 34.f), 24.f);
				C.TextFit(At, Top + 76.f, Room - 16.f, Cells[I].Label, BSMenuDraw::Body(18.f, Soft));
				At += Room;
			}
			C.TextFit(Left, Top + 103.f, ColW, BSMenuEndModel::RecordText(Run.Mastery.Record), BSMenuDraw::Body(18.f, Soft));
			PaintSources(C, Left, Top + 134.f, ColW);
		}
	}
	if (Run.Mastery.bKnown)
	{
		const float K = Step(E.LeftAt + 0.1f, E.ColS);
		const FBSMenuLayer Layer(C, K, 0.f, 30.f * (1.f - K));
		PaintMastery(C, Left + Stride, Top, ColW);
	}
	const float K = Step(E.RightAt, E.ColS);
	const FBSMenuLayer Layer(C, K, 0.f, 30.f * (1.f - K));
	const float SideX = Left + 2.f * Stride;
	float Floor = 1028.f;
	if (Run.Mastery.Hearth.bKnown)
	{
		Floor -= BSMenuHearth::GainH(ColW);
		BSMenuHearth::PaintGain(C, {SideX, Floor, ColW, BSMenuHearth::GainH(ColW)}, Run.Mastery.Hearth, Step(E.PmAt, E.PmS), Env.bReduceMotion ? 0.f : Time);
		Floor -= 12.f;
	}
	if (Run.Mastery.Unlocked.Num() > 0)
	{
		Floor -= 62.f;
		PaintUnlock(C, {SideX, Floor, ColW, 62.f});
		Floor -= 12.f;
	}
	// De l'air sous une raison sur deux lignes, quand la colonne le permet
	const float RowH = FMath::Clamp((Floor - Top - 14.f) / static_cast<float>(FMath::Max(Items.Num(), 1)), 104.f, 122.f);
	const int32 Most = FMath::Min(Items.Num(), FMath::FloorToInt((Floor - Top - 14.f) / RowH));
	if (Most <= 0) { return; }
	BSMenuDraw::Section(C, SideX, Top, ColW, T(TEXT("recap.items_title")));
	for (int32 I = 0; I < Most; ++I)
	{
		const FBSMenuDecisive& D = Items[I];
		const float A = Step(E.ItemsAt + E.ItemsGap * static_cast<float>(I), E.ItemsS);
		const FBSMenuLayer Row(C, A, 28.f * (1.f - A));
		const FBSMenuColor Tint = BSMenuRarity::Color(D.Rarity);
		const float Y = Top + 20.f + RowH * static_cast<float>(I);
		const FBSMenuRect Art{SideX, Y, 82.f, 82.f};
		C.Glow(Art.Grow(-26.f), 38.f, Tint.WithA(0.4f));
		C.Image(D.Emblem.IsEmpty() ? Catalog.CardFallback : D.Emblem, Art, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
		const float TX = Art.Right() + 18.f;
		const float Room = SideX + ColW - TX - (D.Share >= 0.f ? 112.f : 0.f);
		C.TextFit(TX, Y + 20.f, Room, BSMenuRarity::Name(D.Rarity), BSMenuDraw::Strong(18.f, Tint));
		C.TextFit(TX, Y + 53.f, Room, D.Name, BSMenuDraw::Title(27.f), 20.f);
		(void)C.Paragraph(TX, Y + 78.f, SideX + ColW - TX, D.Reason, BSMenuDraw::Body(18.f, Soft), 20.f, 2);
		if (D.Share >= 0.f)
		{
			C.Text(SideX + ColW, Y + 30.f, BSMenuFormat::Share(D.Share), BSMenuDraw::Number(29.f).Aligned(EBSMenuAlign::Right));
			C.Text(SideX + ColW, Y + 52.f, BS_TR("des dégâts"), BSMenuDraw::Body(18.f, Soft).Aligned(EBSMenuAlign::Right));
		}
	}
}

/** Sous « Défaite » : la vie qui restait au boss, ce qui a tué, comment le battre, puis la partie en une ligne. */
void FBSMenuEnd::PaintVerdict(IBSMenuCanvas& C, float X, float W) const
{
	using namespace BSMenuEndDetail;
	const FBSMenuEndTuning& E = Catalog.End;
	const FBSMenuHero* H = Catalog.Hero(Run.Hero);
	const float Hd = Step(E.HeadAt, E.HeadS);
	const FBSMenuLayer Layer(C, Hd, -16.f * (1.f - Hd));
	const FString BossLeft = BSMenuEndModel::BossLeftText(Run);
	const float BarW = FMath::Min(W, 760.f);
	if (BossLeft.IsEmpty()) { C.Gradient({X, 226.f, BarW, 2.f}, true, {{0.f, Red}, {1.f, Red.WithA(0.f)}}); }
	else
	{
		// Le trait sous « Défaite » devient la vie du boss, arrêtée où le joueur l'a laissée ; elle descend de plein jusque-là
		const float Share = static_cast<float>(FMath::Clamp(Run.BossLeft, 1, 100)) / 100.f;
		const float Fall = Env.bReduceMotion ? 1.f : Step(E.HeadAt + E.HeadS, 0.9f);
		const FBSMenuRect Track{X, 222.f, BarW, 10.f};
		C.Box(Track, FBSMenuColor{0.f, 0.f, 0.f, 0.7f});
		C.Box({Track.X, Track.Y, Track.W * FMath::Lerp(1.f, Share, Fall), Track.H}, Red);
		C.Box({Track.X + Track.W * FMath::Lerp(1.f, Share, Fall) - 1.f, Track.Y - 5.f, 2.f, Track.H + 10.f}, Ink);
		C.Frame(Track, 1.f, Red.WithA(0.45f));
	}
	const BSBestiaryLines::FLesson* Foe = BSBestiaryLines::Lesson(Run.FoeId);
	float Y = 276.f;
	const FString Cause = BSMenuEndModel::Cause(Run);
	if (!Cause.IsEmpty())
	{
		const FBSMenuTextStyle Small = BSMenuDraw::Strong(20.f, Ink);
		const float Used = BossLeft.IsEmpty() ? 0.f : C.TextWidth(BossLeft, Small) + 24.f;
		C.TextFit(X, Y, BarW - Used, Cause, BSMenuDraw::Strong(29.f, FBSMenuColor{1.f, 0.50f, 0.41f, 1.f}), 20.f);
		if (!BossLeft.IsEmpty()) { C.Text(X + BarW, Y, BossLeft, Small.Aligned(EBSMenuAlign::Right)); }
		Y += 42.f;
	}
	if (Foe) { Y = C.Paragraph(X, Y, BarW, BSLangue::Tr(FString(Foe->Rule)), BSMenuDraw::Body(23.f, Ink), 30.f, 3) + 8.f; }
	(void)C.Paragraph(X, Y, BarW, BSMenuEndModel::Subtitle(Texts, Run, H != nullptr ? H->Name : FString()), BSMenuDraw::Body(20.f), 27.f, 2);
}

float FBSMenuEnd::TeamHeight(float RowH) const { return Run.Team.Num() < 2 ? 0.f : 20.f + RowH * static_cast<float>(Run.Team.Num()); }

/** Ce que chacun a fait : le visage de son héros dans un cadre à sa couleur de joueur. */
void FBSMenuEnd::PaintTeam(IBSMenuCanvas& C, float X, float Y, float W, float RowH) const
{
	using namespace BSMenuEndDetail;
	const FBSMenuEndTuning& E = Catalog.End;
	const TArray<BSTeamDeeds::EDeed> Deeds = BSTeamDeeds::Share(Run.Team);
	{
		const FBSMenuLayer Head(C, Step(E.RightAt, E.ColS));
		BSMenuDraw::Section(C, X, Y, W, BS_TR("Ensemble"));
	}
	const bool bTall = RowH > 80.f;
	for (int32 I = 0; I < Run.Team.Num(); ++I)
	{
		// Les équipiers arrivent l'un après l'autre, comme ils sont entrés dans l'arène
		const float A = Step(E.RightAt + 0.15f + 0.18f * static_cast<float>(I), E.ColS);
		const FBSMenuLayer Row(C, A, 24.f * (1.f - A));
		const FBSTeamMate& M = Run.Team[I];
		const FBSMenuHero* H = Catalog.Hero(M.HeroId);
		const TArray<FBSMenuColor>& Hues = Catalog.PlayerColors;
		const FBSMenuColor Hue = Hues.Num() > 0 && M.Slot > 0 ? Hues[(M.Slot - 1) % Hues.Num()] : Steel;
		const float Ry = Y + (bTall ? 24.f : 18.f) + RowH * static_cast<float>(I);
		const float Side = bTall ? 64.f : 52.f;
		const FBSMenuRect Face{X, Ry, Side, Side};
		if (H != nullptr)
		{
			C.Box(Face, H->Ground);
			C.Image(H->Art, Face, H->FaceUv, FBSMenuColor{});
		}
		C.Frame(Face, 3.f, Hue);
		const float TX = Face.Right() + 16.f;
		const FString Who = H != nullptr ? H->Name : BS_TR("Équipier");
		const FString Name = M.Slot == Run.MySlot ? BS_SAY("%s (toi)", Who) : Who;
		const FString Number = BSMenuFormat::GroupDigits(Deeds[I] == BSTeamDeeds::EDeed::Damage ? M.Damage : M.Kills);
		C.TextFit(TX, Ry + (bTall ? 20.f : 18.f), X + W - TX, Name, BSMenuDraw::Body(18.f, Soft));
		C.TextFit(TX, Ry + (bTall ? 55.f : 45.f), X + W - TX, BSTeamDeeds::Text(Deeds[I], M, Number), BSMenuDraw::Title(26.f, M.Slot == Run.MySlot ? GoldLight : Ink), 20.f);
	}
}

/** Maîtrise : les points gagnés, le rang qu'ils remplissent, puis les objectifs qui les ont donnés. */
void FBSMenuEnd::PaintMastery(IBSMenuCanvas& C, float X, float Y, float W) const
{
	using namespace BSMenuEndDetail;
	const FBSMenuEndTuning& E = Catalog.End;
	BSMenuDraw::Section(C, X, Y, W, T(TEXT("end.section_mastery")));
	const float Pm = Step(E.PmAt, E.PmS);
	const FBSMenuTextStyle Big = BSMenuDraw::Number(48.f, Run.Mastery.Gained > 0 ? GoldLight : Soft);
	const FString Gain = FString(TEXT("+")) + FString::FromInt(FMath::RoundToInt(static_cast<float>(Run.Mastery.Gained) * Pm));
	C.Text(X, Y + 56.f, Gain, Big);
	C.Text(X + C.TextWidth(Gain, Big) + 10.f, Y + 56.f, T(TEXT("end.pm_unit")), BSMenuDraw::Body(20.f, Soft));
	const float RankAt = E.ObjectivesAt + E.ObjectiveGap * static_cast<float>(FMath::Min(Run.Mastery.Done.Num(), 4)) + E.RankDelay;
	const float R = Step(RankAt, E.RankS);
	C.TextFit(X + W, Y + 36.f, W * 0.55f, View.RankText, BSMenuDraw::Title(26.f, View.bRankUp ? GoldLight : Ink).Aligned(EBSMenuAlign::Right), 20.f);
	C.Text(X + W, Y + 60.f, View.ProgressText, BSMenuDraw::Body(18.f, Soft).Aligned(EBSMenuAlign::Right));
	const FBSMenuRect Track{X, Y + 70.f, W, 9.f};
	C.Box(Track, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
	C.Box({Track.X, Track.Y, Track.W * View.RatioBefore, Track.H}, FBSMenuColor{0.62f, 0.47f, 0.2f, 1.f});
	C.Box({Track.X + Track.W * View.RatioBefore, Track.Y, Track.W * (View.RatioAfter - View.RatioBefore) * R, Track.H}, FBSMenuColor{1.f, 0.93f, 0.74f, 1.f});
	C.Frame(Track, 1.f, Gold.WithA(0.35f));
	C.TextFit(X, Y + 104.f, W, Run.Mastery.bCapped ? T(TEXT("end.pm_capped")) : View.NextText, BSMenuDraw::Body(18.f, Soft));
	float OY = Y + 138.f;
	if (Run.Mastery.Done.Num() == 0) { C.TextFit(X, OY, W, T(TEXT("meta.no_objective")), BSMenuDraw::Body(20.f)); }
	const int32 MaxDone = Run.Mastery.Done.Num() > 4 ? 3 : 4;
	for (int32 I = 0; I < Run.Mastery.Done.Num() && I < MaxDone; ++I)
	{
		const float A = Step(E.ObjectivesAt + E.ObjectiveGap * static_cast<float>(I), E.ObjectiveS);
		const FBSMenuLayer Row(C, A, -20.f * (1.f - A));
		C.TextFit(X, OY, W - 70.f, Run.Mastery.Done[I].Label, BSMenuDraw::Body(20.f, Ink));
		C.Text(X + W, OY, FString(TEXT("+")) + FString::FromInt(Run.Mastery.Done[I].Pm), BSMenuDraw::Number(21.f, GoldLight).Aligned(EBSMenuAlign::Right));
		OY += 29.f;
	}
	if (Run.Mastery.Done.Num() > MaxDone)
	{
		C.Text(X, OY, BS_COUNT(Run.Mastery.Done.Num() - MaxDone, "+%d objectif", "+%d objectifs"), BSMenuDraw::Body(18.f, Soft));
	}
}

void FBSMenuEnd::PaintSources(IBSMenuCanvas& C, float X, float Y, float W) const
{
	using namespace BSMenuEndDetail;
	const TArray<FBSMenuSource> Rows = BSMenuEndModel::Rounded(bDetails ? AllSources : BSMenuEndModel::Compact(Texts, AllSources, Catalog.End.SourceKeep));
	if (Rows.Num() == 0) { return; }
	const FBSMenuHero* H = Catalog.Hero(Run.Hero);
	const FBSMenuColor HeroTint = H != nullptr ? H->Color : Steel;
	BSMenuDraw::Section(C, X, Y, W, T(TEXT("recap.sources_title")));
	Y += 36.f;
	const float B = Step(Catalog.End.BarsAt, Catalog.End.BarsS);
	for (const FBSMenuSource& S : Rows)
	{
		const bool bOther = S.Key == FString(TEXT("other"));
		const FBSMenuColor Tint = bOther ? Dim : (S.Rarity.IsEmpty() ? HeroTint : BSMenuRarity::Color(S.Rarity));
		C.TextFit(X, Y, W - 84.f, S.Label, BSMenuDraw::Body(20.f, bOther ? Soft : Ink));
		C.Text(X + W, Y, BSMenuFormat::Share(S.Share), BSMenuDraw::Number(21.f).Aligned(EBSMenuAlign::Right));
		BSMenuDraw::Bar(C, {X, Y + 9.f, W, 6.f}, S.Share * B, Tint.WithA(0.92f));
		Y += 47.f;
	}
}

/** Un déblocage de maîtrise garde sa ligne, Foyer ou non. */
void FBSMenuEnd::PaintUnlock(IBSMenuCanvas& C, const FBSMenuRect& R) const
{
	using namespace BSMenuEndDetail;
	FString Names;
	for (const FString& N : Run.Mastery.Unlocked) { Names = Names.IsEmpty() ? N : Names + FString(TEXT(", ")) + N; }
	BSMenuDraw::Panel(C, R, Gold, 0.95f, EBSMatter::Slate);
	const FBSMenuTextStyle Head = BSMenuDraw::Strong(20.f, GoldLight);
	const float Used = C.TextWidth(BS_TR("Débloqué"), Head) + 40.f;
	C.Text(R.X + 24.f, R.Y + 39.f, BS_TR("Débloqué"), Head);
	C.TextFit(R.X + Used, R.Y + 40.f, R.W - Used - 20.f, Names, BSMenuDraw::Title(26.f, GoldLight), 20.f);
}
