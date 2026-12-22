#include "UI/Menus/BSMenuHub.h"

#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuHubDetail
{
	using namespace BSMenuTint;

	struct FMove
	{
		const TCHAR* Tag;
		/** Clé de texte (à points) ou texte français (le jeu Godot l'écrit en toutes lettres). */
		const TCHAR* Text;
	};

	const FMove Moves[] = {
		{TEXT("return_dash"), TEXT("Percée de rappel")}, {TEXT("return_cut"), TEXT("Tranche de rappel")},
		{TEXT("dash"), TEXT("Reprise de percée")}, {TEXT("plunge_finisher"), TEXT("Finisher de plongée")},
		{TEXT("charge"), TEXT("move.charge_finisher")}, {TEXT("finisher"), TEXT("Finisher")},
		{TEXT("dash_attack"), TEXT("Percée")}, {TEXT("plunge"), TEXT("Plongée")}, {TEXT("blade"), TEXT("Lame boomerang")},
		{TEXT("remparts"), TEXT("Remparts")}, {TEXT("remparts_charges"), TEXT("Remparts chargés")},
		{TEXT("breche_belier"), TEXT("Bélier")}, {TEXT("citadelle"), TEXT("Séisme de Faille")},
		{TEXT("braise"), TEXT("Sceau de braise")}, {TEXT("detonation_braise"), TEXT("Détonation")},
		{TEXT("flammeche"), TEXT("move.flammeche")}, {TEXT("tesson"), TEXT("move.tesson")}, {TEXT("couronne"), TEXT("move.couronne")},
		{TEXT("retour_marque"), TEXT("Retour sur cible marquée")}, {TEXT("appui"), TEXT("Appui de l’ultime")}, {TEXT("echo"), TEXT("Écho retardé")},
		{TEXT("lame_montante"), TEXT("move.lame_montante")}, {TEXT("estoc_charge"), TEXT("move.estoc_charge")}, {TEXT("moulinet"), TEXT("move.moulinet")},
		{TEXT("faille_ligne"), TEXT("move.faille_ligne")}, {TEXT("poussee"), TEXT("move.poussee")}, {TEXT("eventail"), TEXT("move.eventail")},
		{TEXT("envol_braise"), TEXT("move.envol_braise")}, {TEXT("pique"), TEXT("move.pique")}, {TEXT("elan"), TEXT("move.elan")},
		{TEXT("elan_echo"), TEXT("move.elan_echo")}, {TEXT("talon_echo"), TEXT("move.talon_echo")}};

	struct FGoalRow
	{
		const TCHAR* Hero;
		const TCHAR* Tags;
		const TCHAR* Key;
	};

	/** hub.gd > COMBO_GOALS et ROSTER_GOALS. */
	const FGoalRow GoalRows[] = {
		{TEXT("fantassin"), TEXT("finisher"), TEXT("goal.toucher_avec_un_finisher")},
		{TEXT("fantassin"), TEXT("dash"), TEXT("goal.toucher_avec_la_reprise")},
		{TEXT("fantassin"), TEXT("plunge_finisher"), TEXT("goal.toucher_avec_le_finisher")},
		{TEXT("fantassin"), TEXT("return_cut"), TEXT("goal.toucher_avec_une_tranche")},
		{TEXT("fantassin"), TEXT("return_dash"), TEXT("goal.toucher_avec_une_percee")},
		{TEXT("fantassin"), TEXT("lame_montante"), TEXT("goal.lame_montante")},
		{TEXT("fantassin"), TEXT("estoc_charge"), TEXT("goal.estoc_charge")},
		{TEXT("fantassin"), TEXT("moulinet"), TEXT("goal.moulinet")},
		{TEXT("breche"), TEXT("finisher"), TEXT("goal.toucher_avec_un_finisher")},
		{TEXT("breche"), TEXT("remparts_charges"), TEXT("goal.bloquer_l_onde_puis")},
		{TEXT("breche"), TEXT("citadelle"), TEXT("goal.toucher_avec_la_citadelle")},
		{TEXT("breche"), TEXT("faille_ligne"), TEXT("goal.faille_ligne")},
		{TEXT("breche"), TEXT("poussee"), TEXT("goal.poussee")},
		{TEXT("severe"), TEXT("braise"), TEXT("goal.toucher_avec_le_sceau")},
		{TEXT("severe"), TEXT("detonation_braise"), TEXT("goal.faire_detoner_le_sceau")},
		{TEXT("severe"), TEXT("couronne"), TEXT("goal.toucher_avec_la_couronne")},
		{TEXT("severe"), TEXT("eventail"), TEXT("goal.eventail")},
		{TEXT("severe"), TEXT("envol_braise"), TEXT("goal.envol_braise")},
		{TEXT("demain_9"), TEXT("retour_marque"), TEXT("goal.revenir_en_frappant_une")},
		{TEXT("demain_9"), TEXT("appui"), TEXT("goal.toucher_avec_un_appui")},
		{TEXT("demain_9"), TEXT("echo"), TEXT("goal.toucher_avec_un_echo")},
		{TEXT("demain_9"), TEXT("pique"), TEXT("goal.pique")},
		{TEXT("demain_9"), TEXT("elan|elan_echo"), TEXT("goal.elan")},
		{TEXT("demain_9"), TEXT("talon_echo"), TEXT("goal.talon_echo")}};

	bool HasTag(const FString& Tags, const FString& Tag)
	{
		return (FString(TEXT("|")) + Tags + FString(TEXT("|"))).Contains(FString(TEXT("|")) + Tag + FString(TEXT("|")));
	}

	/** Panneau du hub : le parvis reste visible autour. */
	FBSMenuRect Shell(float ScreenW) { return FBSMenuRect{ScreenW * 0.5f - 620.f, 84.f, 1240.f, 912.f}; }

	void PaintShell(IBSMenuCanvas& C, const FBSMenuRect& R, float K, const FString& Title, const FBSMenuColor& Accent)
	{
		C.Box({0.f, 0.f, C.Width(), IBSMenuCanvas::Height}, InkGround.WithA(0.55f * K));
		BSMenuDraw::Panel(C, R, Accent, 0.92f);
		C.TextFit(R.X + 56.f, R.Y + 78.f, R.W - 112.f, Title, BSMenuDraw::Title(56.f), 36.f);
		BSMenuDraw::Rule(C, R.X + 56.f, R.Y + 104.f, R.W - 112.f, Steel.WithA(0.45f));
	}
}

// ---------------------------------------------------------------------------------------------- Mannequin

void FBSMenuDummyMeter::Hit(float Now, int32 Damage, const FString& MoveName)
{
	Last = Damage;
	LastMove = MoveName;
	Hits.Add(FHit{Now, Damage});
	Tick(Now);
}

void FBSMenuDummyMeter::Tick(float Now)
{
	Hits.RemoveAll([Now](const FHit& H) { return Now - H.At > WindowS; });
}

float FBSMenuDummyMeter::Dps(float Now) const
{
	int64 Sum = 0;
	for (const FHit& H : Hits)
	{
		Sum += Now - H.At <= WindowS ? H.Damage : 0;
	}
	return static_cast<float>(Sum) / WindowS;
}

FString FBSMenuDummyMeter::Line(float Now) const
{
	if (Last <= 0)
	{
		return FString(TEXT("Frappe-le pour mesurer tes dégâts"));
	}
	const FString Sep(TEXT("  ·  "));
	return BSMenuFormat::GroupDigits(Last) + (LastMove.IsEmpty() ? FString() : Sep + LastMove) + Sep + BSMenuFormat::GroupDigits(FMath::RoundToInt(Dps(Now)))
		+ FString(TEXT(" dégâts/s"));
}

// ------------------------------------------------------------------------------------------------ Atelier

void FBSMenuWorkshop::Start(const FString& HeroId, const TArray<FString>& Known)
{
	Goals.Reset();
	for (const BSMenuHubDetail::FGoalRow& Row : BSMenuHubDetail::GoalRows)
	{
		if (HeroId == FString(Row.Hero) && (Known.Num() == 0 || Known.Contains(FString(Row.Tags))))
		{
			FGoal G;
			G.Tags = Row.Tags;
			G.TextKey = Row.Key;
			Goals.Add(G);
		}
	}
	bOpen = Goals.Num() > 0;
}

bool FBSMenuWorkshop::Hit(const FString& Tag, float Now)
{
	if (!bOpen || Tag.IsEmpty())
	{
		return false;
	}
	bool bNew = false;
	for (FGoal& G : Goals)
	{
		if (!G.bDone && BSMenuHubDetail::HasTag(G.Tags, Tag))
		{
			G.bDone = true;
			G.DoneAt = Now;
			bNew = true;
		}
	}
	return bNew;
}

int32 FBSMenuWorkshop::NumDone() const
{
	int32 N = 0;
	for (const FGoal& G : Goals)
	{
		N += G.bDone ? 1 : 0;
	}
	return N;
}

// ----------------------------------------------------------------------------------------------- Stations

TArray<FBSMenuStation> BSMenuHub::Stations(const FBSMenuCatalog& Catalog, const FString& HeroId)
{
	const FBSMenuHero* H = Catalog.Hero(HeroId);
	const bool bFantassin = HeroId == FString(TEXT("fantassin"));
	return {
		{TEXT("arena_door"), Catalog.T(TEXT("hub.porte_de_l_arene")), 0.f, -8.f, {1.f, 0.62f, 0.36f, 1.f}},
		{TEXT("wardrobe"), Catalog.T(TEXT("hub.vestiaire")), -11.f, 3.f, {0.55f, 0.8f, 0.92f, 1.f}},
		{TEXT("records"), Catalog.T(TEXT("hub.tableau_des_records")), 11.f, 3.f, {1.f, 0.82f, 0.5f, 1.f}},
		{TEXT("options"), Catalog.T(TEXT("hub.etabli_options")), 11.f, -6.f, {0.72f, 0.85f, 0.7f, 1.f}},
		{TEXT("combos"), Catalog.T(bFantassin ? TEXT("hub.guide_du_fantassin") : TEXT("hub.guide_de_combat")), -11.5f, -7.8f,
			H != nullptr ? H->Color : BSMenuTint::Steel}};
}

int32 BSMenuHub::Nearest(const TArray<FBSMenuStation>& List, float X, float Z)
{
	int32 Best = -1;
	float BestD = Radius * Radius;
	for (int32 I = 0; I < List.Num(); ++I)
	{
		const float Dx = List[I].X - X;
		const float Dz = List[I].Z - Z;
		const float D = Dx * Dx + Dz * Dz;
		if (D <= BestD)
		{
			BestD = D;
			Best = I;
		}
	}
	return Best;
}

FBSMenuPoint BSMenuHub::ClampCenter(const FBSMenuPoint& Center, const FBSMenuPoint& Half, float ScreenW, float ScreenH, float Margin)
{
	const float LoX = Half.X + Margin;
	const float HiX = ScreenW - Half.X - Margin;
	const float LoY = Half.Y + Margin;
	const float HiY = ScreenH - Half.Y - Margin;
	return FBSMenuPoint{LoX <= HiX ? FMath::Clamp(Center.X, LoX, HiX) : ScreenW * 0.5f, LoY <= HiY ? FMath::Clamp(Center.Y, LoY, HiY) : ScreenH * 0.5f};
}

float BSMenuHub::LiftToClear(const FBSMenuRect& R, const TArray<FBSMenuRect>& Others, float Gap)
{
	TArray<FBSMenuRect> Sorted = Others;
	Sorted.RemoveAll([](const FBSMenuRect& O) { return O.W <= 0.f || O.H <= 0.f; });
	Sorted.Sort([](const FBSMenuRect& A, const FBSMenuRect& B) { return A.Bottom() > B.Bottom(); });
	float Lift = 0.f;
	for (const FBSMenuRect& O : Sorted)
	{
		const float Top = R.Y - Lift;
		const bool bX = R.X < O.Right() + Gap && O.X < R.Right() + Gap;
		const bool bY = Top < O.Bottom() + Gap && O.Y < Top + R.H + Gap;
		if (bX && bY)
		{
			Lift = R.Bottom() - O.Y + Gap;
		}
	}
	return Lift;
}

FString BSMenuHub::MoveName(const FBSMenuTexts& Texts, const FString& Tag)
{
	for (const BSMenuHubDetail::FMove& M : BSMenuHubDetail::Moves)
	{
		if (Tag == FString(M.Tag))
		{
			const FString Name(M.Text);
			return Name.StartsWith(TEXT("move.")) ? Texts.Get(Name) : Name;
		}
	}
	return FString();
}

// ----------------------------------------------------------------------------------------- Étiquettes, atelier

void FBSMenuHubOverlay::Paint(IBSMenuCanvas& C) const
{
	using namespace BSMenuHubDetail;
	const FString KeyName(Env.bPad ? TEXT("Y") : TEXT("F"));
	TArray<FBSMenuRect> Placed;
	for (const FBSMenuHubLabel& L : Labels)
	{
		// Station hors champ : pas de bout de nom coupé au bord
		if (!L.bInFront || L.Anchor.X < 0.f || L.Anchor.X > C.Width() || L.Anchor.Y < 0.f || L.Anchor.Y > IBSMenuCanvas::Height)
		{
			continue;
		}
		const FBSMenuTextStyle Name = BSMenuDraw::Strong(24.f, L.bInside ? Ink : Soft).Aligned(EBSMenuAlign::Left);
		const FBSMenuTextStyle Small = BSMenuDraw::Body(20.f, Ink);
		const float KeyW = L.bInside ? BSMenuDraw::KeyWidth(C, KeyName) + 14.f : 0.f;
		const float NameW = C.TextWidth(L.Text, Name);
		const float SubW = L.Sub.IsEmpty() ? 0.f : C.TextWidth(L.Sub, Small);
		const float W = FMath::Max(KeyW + NameW, SubW) + 36.f;
		const float H = L.Sub.IsEmpty() ? 46.f : 76.f;
		FBSMenuPoint Mid = BSMenuHub::ClampCenter(L.Anchor, {W * 0.5f, H * 0.5f}, C.Width(), IBSMenuCanvas::Height, Catalog.StationMarginPx);
		FBSMenuRect R{Mid.X - W * 0.5f, Mid.Y - H * 0.5f, W, H};
		R.Y -= BSMenuHub::LiftToClear(R, Placed, BSMenuHub::LabelGapPx);
		Placed.Add(R);
		const float Far = FMath::Clamp(1.25f - L.Distance * 0.045f, 0.62f, 1.f);
		const FBSMenuLayer Layer(C, L.bInside ? 1.f : Far);
		C.Box(R, InkGround.WithA(L.bInside ? 0.86f : 0.6f));
		C.Box({R.X, R.Bottom() - 2.f, R.W, 2.f}, L.Tint.WithA(L.bInside ? 1.f : 0.55f));
		const float X = R.X + (W - KeyW - NameW) * 0.5f;
		if (L.bInside)
		{
			BSMenuDraw::Key(C, X, R.Y + 32.f, KeyName);
		}
		C.Text(X + KeyW, R.Y + 32.f, L.Text, Name);
		if (!L.Sub.IsEmpty())
		{
			C.Text(R.X + W * 0.5f, R.Y + 62.f, L.Sub, Small.Aligned(EBSMenuAlign::Center));
		}
	}
	// Aide de départ : quelques secondes, puis elle s'efface
	const float Hint = FMath::Clamp(Time / 0.4f, 0.f, 1.f) * FMath::Clamp((9.f - Time) / 0.8f, 0.f, 1.f);
	if (Hint > 0.f && !Workshop.IsOpen())
	{
		const FBSMenuLayer Layer(C, Hint);
		const FString Line(TEXT("Entraîne-toi sur le mannequin, puis franchis la Porte de l'Arène"));
		const FBSMenuTextStyle St = BSMenuDraw::Body(22.f, Ink).Aligned(EBSMenuAlign::Center);
		const float W = C.TextWidth(Line, St) + 64.f;
		C.Box({C.Width() * 0.5f - W * 0.5f, 978.f, W, 52.f}, InkGround.WithA(0.72f));
		C.Text(C.Width() * 0.5f, 1012.f, Line, St);
	}
	if (Workshop.IsOpen())
	{
		PaintWorkshop(C);
	}
}

void FBSMenuHubOverlay::PaintWorkshop(IBSMenuCanvas& C) const
{
	using namespace BSMenuHubDetail;
	const TArray<FBSMenuWorkshop::FGoal>& Goals = Workshop.GetGoals();
	const float W = 560.f;
	const float H = 92.f + 40.f * static_cast<float>(Goals.Num()) + 14.f;
	const FBSMenuRect R{C.Width() - W - 48.f, 48.f, W, H};
	// « Toucher avec » dit une fois dans le titre plutôt qu'à chaque ligne
	const FString Lead(TEXT("Toucher avec "));
	bool bSameLead = true;
	for (const FBSMenuWorkshop::FGoal& G : Goals)
	{
		bSameLead = bSameLead && Catalog.T(G.TextKey).StartsWith(Lead);
	}
	const bool bAll = Workshop.IsComplete();
	BSMenuDraw::Panel(C, R, bAll ? Gold : Steel, 0.82f);
	C.Text(R.X + 30.f, R.Y + 48.f, FString(bAll ? TEXT("Atelier terminé") : (bSameLead ? TEXT("Touche le mannequin avec") : TEXT("Atelier de combos"))), BSMenuDraw::Title(34.f, bAll ? GoldLight : Ink));
	C.Text(R.Right() - 26.f, R.Y + 48.f, FString::FromInt(Workshop.NumDone()) + FString(TEXT(" / ")) + FString::FromInt(Goals.Num()),
		BSMenuDraw::Number(26.f, Soft).Aligned(EBSMenuAlign::Right));
	BSMenuDraw::Bar(C, {R.X + 30.f, R.Y + 64.f, W - 56.f, 4.f}, static_cast<float>(Workshop.NumDone()) / static_cast<float>(FMath::Max(Goals.Num(), 1)), bAll ? Gold : Steel);
	for (int32 I = 0; I < Goals.Num(); ++I)
	{
		const FBSMenuWorkshop::FGoal& G = Goals[I];
		const float Y = R.Y + 84.f + 40.f * static_cast<float>(I);
		const float Flash = Env.bReduceMotion ? 0.f : FMath::Clamp(1.f - (Time - G.DoneAt) / 0.7f, 0.f, 1.f);
		if (G.bDone && Flash > 0.f)
		{
			C.Gradient({R.X + 3.f, Y, W - 3.f, 38.f}, true, {{0.f, SteelLight.WithA(0.4f * Flash)}, {1.f, SteelLight.WithA(0.f)}});
		}
		C.Text(R.X + 30.f, Y + 27.f, FString(G.bDone ? TEXT("✓") : TEXT("○")), BSMenuDraw::Body(20.f, G.bDone ? SteelLight : Dim));
		const FString Goal = Catalog.T(G.TextKey);
		C.TextFit(R.X + 62.f, Y + 27.f, W - 88.f, bSameLead ? Goal.Mid(Lead.Len(), Goal.Len() - Lead.Len()) : Goal, BSMenuDraw::Body(20.f, G.bDone ? Dim : Ink), 18.f);
	}
}

// ------------------------------------------------------------------------------------------------ Records

namespace BSMenuRecordsDetail
{
	// La hauteur suit le contenu : pas de vide avant le bouton
	static FBSMenuRect Frame(float Width, int32 Goals, int32 Runs)
	{
		FBSMenuRect R = BSMenuHubDetail::Shell(Width);
		const float Lists = FMath::Max(80.f * static_cast<float>(FMath::Min(Goals, 3)), 56.f * static_cast<float>(FMath::Clamp(Runs, 1, 6)));
		const float H = FMath::Min(380.f + Lists + 118.f, R.H);
		R.Y += (R.H - H) * 0.5f;
		R.H = H;
		return R;
	}
}

void FBSMenuRecords::Rebuild()
{
	const FBSMenuRect R = BSMenuRecordsDetail::Frame(Width, Catalog.Objectives.Num(), Profile.Recent.Num());
	FBSMenuItem It;
	It.Id = TEXT("close");
	It.Label = T(TEXT("meta.close"));
	It.Kind = EBSMenuItemKind::Button;
	It.Tag = Env.bPad ? TEXT("B") : TEXT("Échap");
	It.Rect = {R.Right() - 56.f - 220.f, R.Bottom() - 82.f, 220.f, 52.f};
	Page.Set({It}, TEXT("close"));
}

void FBSMenuRecords::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuHubDetail;
	const float K = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.2f);
	const FBSMenuLayer Layer(C, K, 0.f, 14.f * (1.f - K));
	const FBSMenuRect R = BSMenuRecordsDetail::Frame(C.Width(), Catalog.Objectives.Num(), Profile.Recent.Num());
	PaintShell(C, R, K, FString(TEXT("Records")), Gold);
	const float X = R.X + 56.f;
	const float W = R.W - 112.f;
	// Maîtrise : rang et progression
	const int32 Rank = Catalog.RankFor(Profile.Pm);
	const bool bMax = Rank >= Catalog.RankMax;
	const int32 Lo = Catalog.RankThreshold(Rank);
	const int32 Hi = Catalog.RankThreshold(Rank + 1);
	C.Text(X, R.Y + 160.f, FString(TEXT("Maîtrise")), BSMenuDraw::Title(34.f));
	C.Text(X + 150.f, R.Y + 160.f, Texts.Format(TEXT("meta.rank"), {FString::FromInt(Rank)}), BSMenuDraw::Strong(24.f, GoldLight));
	C.Text(X + W, R.Y + 160.f, bMax ? T(TEXT("meta.rank_max")) : Texts.Format(TEXT("meta.rank_progress"), {FString::FromInt(Profile.Pm - Lo), FString::FromInt(Hi - Lo)}),
		BSMenuDraw::Body(20.f).Aligned(EBSMenuAlign::Right));
	const float Ratio = bMax ? 1.f : static_cast<float>(Profile.Pm - Lo) / static_cast<float>(FMath::Max(Hi - Lo, 1));
	BSMenuDraw::Bar(C, {X, R.Y + 178.f, W, 8.f}, Ratio * BSMenuDraw::Ease(Env.bReduceMotion ? 9.f : Time, 0.15f, 0.6f), Gold);
	// Totaux du profil
	struct FTile
	{
		FString Label;
		FString Value;
	};
	const TArray<FTile> Tiles = {{TEXT("Parties"), BSMenuFormat::GroupDigits(Profile.Games)}, {TEXT("Victoires"), BSMenuFormat::GroupDigits(Profile.Victories)},
		{TEXT("Meilleur temps"), BSMenuFormat::ClockOrDash(Profile.BestTime)}, {TEXT("Meilleur niveau"), Profile.BestLevel > 0 ? FString::FromInt(Profile.BestLevel) : FString(TEXT("—"))},
		{TEXT("Éliminations"), BSMenuFormat::GroupDigits(Profile.Kills)}};
	const float Cell = W / static_cast<float>(Tiles.Num());
	for (int32 I = 0; I < Tiles.Num(); ++I)
	{
		const float CX = X + Cell * static_cast<float>(I);
		if (I > 0)
		{
			C.Box({CX - 18.f, R.Y + 222.f, 1.f, 74.f}, Steel.WithA(0.2f));
		}
		C.TextFit(CX, R.Y + 262.f, Cell - 34.f, Tiles[I].Value, BSMenuDraw::Number(44.f), 26.f);
		C.Text(CX, R.Y + 294.f, Tiles[I].Label, BSMenuDraw::Body(20.f, Dim));
	}
	// Objectifs actifs, puis dernières parties
	const float ColW = (W - 48.f) * 0.5f;
	BSMenuDraw::Section(C, X, R.Y + 358.f, ColW, T(TEXT("meta.hub_objectives")));
	const int32 MaxGoals = FMath::Min(Catalog.Objectives.Num(), 3);
	for (int32 I = 0; I < MaxGoals; ++I)
	{
		const FBSMenuObjective& O = Catalog.Objectives[I];
		const float Y = R.Y + 380.f + 80.f * static_cast<float>(I);
		BSMenuDraw::Panel(C, {X, Y, ColW, 68.f}, Gold.WithA(0.7f), 0.55f);
		C.TextFit(X + 24.f, Y + 41.f, ColW - 150.f, O.Label, BSMenuDraw::Body(20.f, Ink), 18.f);
		C.Text(X + ColW - 24.f, Y + 41.f, FString(TEXT("+")) + FString::FromInt(O.Pm) + FString(TEXT(" PM")), BSMenuDraw::Strong(20.f, GoldLight).Aligned(EBSMenuAlign::Right));
	}
	const float RX = X + ColW + 48.f;
	BSMenuDraw::Section(C, RX, R.Y + 358.f, ColW, FString(TEXT("Dernières parties")));
	if (Profile.Recent.Num() == 0)
	{
		C.Paragraph(RX, R.Y + 412.f, ColW, FString(TEXT("Ta première partie s'affichera ici.")), BSMenuDraw::Body(20.f, Dim), 28.f);
	}
	for (int32 I = 0; I < Profile.Recent.Num() && I < 6; ++I)
	{
		const float Y = R.Y + 380.f + 56.f * static_cast<float>(I);
		C.Box({RX, Y + 48.f, ColW, 1.f}, Steel.WithA(0.16f));
		const bool bWon = Profile.Recent[I].StartsWith(TEXT("Victoire"));
		C.Box({RX, Y + 12.f, 3.f, 24.f}, bWon ? Gold : Dim.WithA(0.5f));
		C.TextFit(RX + 18.f, Y + 32.f, ColW - 18.f, Profile.Recent[I], BSMenuDraw::Body(20.f, bWon ? Ink : Soft), 18.f);
	}
	DrawItems(C);
}

// ------------------------------------------------------------------------------------------------ Guide

void FBSMenuGuide::Rebuild()
{
	const FBSMenuRect R = BSMenuHubDetail::Shell(Width);
	FBSMenuItem Go;
	Go.Id = TEXT("workshop");
	Go.Label = FString(TEXT("S'entraîner sur le mannequin"));
	Go.Kind = EBSMenuItemKind::Primary;
	Go.Rect = {R.Right() - 56.f - 400.f, R.Bottom() - 82.f, 400.f, 52.f};
	FBSMenuItem Close;
	Close.Id = TEXT("close");
	Close.Label = T(TEXT("meta.close"));
	Close.Kind = EBSMenuItemKind::Button;
	Close.Rect = {Go.Rect.X - 20.f - 200.f, Go.Rect.Y, 200.f, 52.f};
	Page.Set({Close, Go}, TEXT("workshop"));
}

void FBSMenuGuide::OnAccept(const FBSMenuItem& Item)
{
	if (Item.Id == FString(TEXT("workshop")))
	{
		Sound(EBSMenuSound::Accept);
		Emit(TEXT("workshop"));
		return;
	}
	OnBack();
}

void FBSMenuGuide::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuHubDetail;
	const FBSMenuHero* H = Catalog.Hero(Hero);
	if (H == nullptr)
	{
		return;
	}
	const float K = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.2f);
	const FBSMenuLayer Layer(C, K, 0.f, 14.f * (1.f - K));
	const FBSMenuRect R = Shell(C.Width());
	PaintShell(C, R, K, T(TEXT("hub.guide_title_default")) + FString(TEXT("  ·  ")) + H->Name, H->Color);
	const float X = R.X + 56.f;
	const float W = R.W - 112.f;
	const float RowH = FMath::Min(680.f / static_cast<float>(FMath::Max(H->Combos.Num(), 1)), 122.f);
	for (int32 I = 0; I < H->Combos.Num(); ++I)
	{
		const FBSMenuCombo& Combo = H->Combos[I];
		const float Y = R.Y + 124.f + RowH * static_cast<float>(I);
		if (I > 0)
		{
			C.Box({X, Y, W, 1.f}, Steel.WithA(0.16f));
		}
		const float Mid = X + W * 0.48f;
		C.TextFit(X, Y + 42.f, W * 0.46f, Combo.Name, BSMenuDraw::Title(30.f), 24.f);
		C.TextFit(X, Y + 72.f, W * 0.46f, Combo.Input, BSMenuDraw::Strong(20.f, SteelLight), 18.f);
		C.Paragraph(Mid, Y + 40.f, X + W - Mid, Combo.Effect, BSMenuDraw::Body(20.f), 27.f, FMath::Max(FMath::FloorToInt((RowH - 24.f) / 27.f), 1));
	}
	DrawItems(C);
}
