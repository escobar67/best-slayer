#include "UI/Menus/BSMenuHub.h"
#include "Core/BSLangue.h"
#include "UI/Menus/BSKeyGlyph.h"

#include "UI/BSComfort.h"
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
		{TEXT("return_dash"), BS_N("Percée de rappel")}, {TEXT("return_cut"), BS_N("Tranche de rappel")},
		{TEXT("dash"), BS_N("Reprise de percée")}, {TEXT("plunge_finisher"), BS_N("Finisher de plongée")},
		{TEXT("charge"), TEXT("move.charge_finisher")}, {TEXT("finisher"), BS_N("Finisher")}, {TEXT("execution"), BS_N("Exécution")},
		{TEXT("dash_attack"), BS_N("Percée")}, {TEXT("plunge"), BS_N("Plongée")}, {TEXT("blade"), BS_N("Lame boomerang")},
		{TEXT("remparts"), BS_N("Remparts")}, {TEXT("remparts_charges"), BS_N("Remparts chargés")},
		{TEXT("breche_belier"), BS_N("Bélier")}, {TEXT("citadelle"), BS_N("Séisme de Faille")},
		{TEXT("braise"), BS_N("Sceau de braise")}, {TEXT("detonation_braise"), BS_N("Détonation")},
		{TEXT("flammeche"), TEXT("move.flammeche")}, {TEXT("tesson"), TEXT("move.tesson")}, {TEXT("couronne"), TEXT("move.couronne")},
		{TEXT("retour_marque"), BS_N("Retour sur cible marquée")}, {TEXT("eclat_marque"), BS_N("Éclat de marque")}, {TEXT("appui"), BS_N("Appui de l’ultime")}, {TEXT("echo"), BS_N("Écho retardé")},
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

	/** Une seule plaque, dans la matière de la station qu'on vient de toucher ; le titre y est gravé. */
	void PaintShell(IBSMenuCanvas& C, const FBSMenuRect& R, float K, const FString& Title, EBSMatter Matter)
	{
		C.Box({0.f, 0.f, C.Width(), IBSMenuCanvas::Height}, InkGround.WithA(0.55f * K));
		C.Glow({R.X + 20.f, R.Y + 30.f, R.W - 40.f, R.H - 30.f}, 60.f, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
		BSMenuDraw::Matter(C, R.Grow(14.f), Matter, Matter == EBSMatter::Slate ? 0.92f : 0.86f);
		C.TextFit(R.X + 56.f, R.Y + 78.f, R.W - 112.f, Title, BSMenuDraw::Title(56.f), 36.f);
		BSMenuDraw::Groove(C, R.X + 56.f, R.Y + 104.f, R.W - 112.f);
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
		return BS_TR("Frappe-le pour mesurer tes dégâts");
	}
	const FString Sep(TEXT("  ·  "));
	return BSMenuFormat::GroupDigits(Last) + (LastMove.IsEmpty() ? FString() : Sep + LastMove) + Sep + BS_SAY("%s dégâts/s", BSMenuFormat::GroupDigits(FMath::RoundToInt(Dps(Now))));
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

void FBSMenuWorkshop::Tick(float Now)
{
	float Last = 0.f;
	for (const FGoal& G : Goals)
	{
		Last = FMath::Max(Last, G.DoneAt);
	}
	if (bOpen && IsComplete() && Now - Last > DoneS)
	{
		Stop();
	}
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
		{TEXT("foyer"), BS_TR("Le Foyer"), 11.f, -6.f, {1.f, 0.62f, 0.3f, 1.f}},
		{TEXT("combos"), Catalog.T(bFantassin ? TEXT("hub.guide_du_fantassin") : TEXT("hub.guide_de_combat")), -11.5f, -7.8f,
			H != nullptr ? H->Color : BSMenuTint::Steel}};
}

FString BSMenuHub::SmithLine(const FString& Result, float Seconds, int32 Kills, int32 Turn)
{
	constexpr float ColdS = 180.f; // l'arme revient sans avoir servi
	constexpr float LongS = 720.f;
	const bool bOdd = (Turn & 1) != 0;
	const FString Dead = BSMenuFormat::GroupDigits(Kills);
	FString Said;
	if (Result == FString(TEXT("abandoned"))) { Said = bOdd ? BS_TR("Tu as posé l'arme avant la fin. Je l'ai veillée, elle t'attend.") : BS_TR("Partie lâchée en route. Ton arme, elle, n'a pas lâché : reviens la prendre."); }
	else if (Result == FString(TEXT("won"))) { Said = bOdd ? BS_SAY("%s ennemis tombés, et le fil n'a pas une entaille. Je suis vexé, et fier.", Dead) : BS_TR("Gagné. Rapporte l'arme quand même : une victoire l'use autant qu'une chute."); }
	else if (Result != FString(TEXT("lost"))) { return FString(); }
	else if (Seconds < ColdS) { Said = bOdd ? BS_TR("Ton arme revient froide. Tiens plus longtemps, que j'aie une entaille à compter.") : BS_TR("Déjà ? Je n'avais pas fini d'allumer les bougies."); }
	else if (Seconds >= LongS) { Said = bOdd ? BS_TR("Longue partie. Ta garde a pris du jeu : passe me voir entre deux vagues, plus tôt.") : BS_SAY("%s ennemis avant de tomber. L'arme a tenu, le reste viendra.", Dead); }
	else { Said = bOdd ? BS_TR("Elle est revenue sans toi. Dépense ton or à la forge, il ne sert à rien au sol.") : BS_SAY("J'ai compté %s entailles, une par ennemi. Il en fallait quelques-unes de plus.", Dead); }
	return Said;
}

FString BSMenuHub::HearthLine(const FBSMenuHearth& State)
{
	// L'ouvrage attisé reçoit les braises de mérite : c'est lui que le joueur attend
	const FBSMenuHearthWork* Next = nullptr;
	for (const FBSMenuHearthWork& W : State.Works)
	{
		if (W.Cost > 0 && (Next == nullptr || W.Cost - W.Have < Next->Cost - Next->Have || (W.Cost - W.Have == Next->Cost - Next->Have && W.bStoked))) { Next = &W; }
	}
	if (!State.bOn || Next == nullptr)
	{
		// Tout est rallumé : il reste les vingt-quatre bougies de la nuit
		if (State.bOn && State.CandleTotal > 0) { return BS_SAY("Bougies : %d sur %d", State.Candles.Num(), State.CandleTotal); }
		return BS_TR("Lueurs, voiles et trophées");
	}
	const int32 Left = Next->Cost - Next->Have;
	if (Left <= 0) { return BS_SAY("%s : prêt pour ta prochaine partie", Next->Name); }
	return BSLangue::Fill(BSLangue::Plural(Left, BS_TR("%s : encore %d braise"), BS_TR("%s : encore %d braises")), {Next->Name, FString::FromInt(Left)});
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

float BSMenuHub::LiftOverTarget(const FBSMenuRect& R, const FBSMenuRect& Name, const FBSMenuHubLabel& Target)
{
	const float Full = R.Bottom() - Name.Y + LabelGapPx + 1.f;
	if (!Target.bInFront || Full <= 0.f)
	{
		return 0.f;
	}
	// Le plus large des deux : le corps, qui grandit de près, ou son nom
	const float Depth = FMath::Max(Target.Depth > 0.f ? Target.Depth : Target.Distance, 1.f);
	const float Half = FMath::Max(BodyPxAtOneM / Depth, Name.W * 0.5f) + LabelGapPx;
	const float Gap = FMath::Abs(R.X + R.W * 0.5f - Target.Anchor.X) - Half - R.W * 0.5f;
	const float Near = 1.f - FMath::Clamp(Gap / LiftEasePx, 0.f, 1.f);
	return Full * Near * Near * (3.f - 2.f * Near);
}

TArray<int32> BSMenuHub::NamesToShow(const TArray<FBSMenuHubLabel>& Labels, bool bTraining)
{
	TArray<int32> Out;
	int32 Inside = -1;
	int32 Target = -1;
	int32 Closest = -1;
	for (int32 I = 0; I < Labels.Num(); ++I)
	{
		const FBSMenuHubLabel& L = Labels[I];
		if (L.bTarget) { Target = I; }
		else if (L.bInside) { Inside = I; }
		else if (L.bInFront && !L.bOffScreen && (Closest < 0 || L.Distance < Labels[Closest].Distance)) { Closest = I; }
	}
	if (Inside >= 0)
	{
		Out.Add(Inside);
		return Out;
	}
	if (Target >= 0 && Labels[Target].Distance <= TargetNearM)
	{
		// À l'entraînement, plus rien ne passe devant la cible : ses dégâts se lisent dans l'atelier
		if (bTraining) { return Out; }
		Out.Add(Target);
		// La station où l'on va garde son nom : il monte au-dessus du mannequin (LiftOverTarget) au lieu de se poser sur lui
		if (Closest >= 0) { Out.Add(Closest); }
		return Out;
	}
	for (int32 I = 0; I < Labels.Num(); ++I)
	{
		if (bTraining && I == Target) { continue; }
		if (I == Closest || Labels[I].Distance >= FarNameM) { Out.Add(I); }
	}
	// Les plus proches se posent d'abord : un nom qui en toucherait un autre laisse sa place
	Out.Sort([&Labels](const int32 A, const int32 B) { return Labels[A].Distance < Labels[B].Distance; });
	return Out;
}

FString BSMenuHub::GoalText(const FString& Text, const FString& Attack, const FString& Jump)
{
	FString Out = Text;
	if (!Attack.IsEmpty() && Attack != FString(TEXT("Clic gauche")))
	{
		Out = Out.Replace(BSLangue::IsFrench() ? TEXT("clic") : TEXT("click"), *BSKeyGlyph::Spoken(Attack));
	}
	if (!Jump.IsEmpty())
	{
		Out = Out.Replace(BSLangue::IsFrench() ? TEXT("(saut ") : TEXT("(jump "), *(FString(TEXT("(")) + BSKeyGlyph::Spoken(Jump) + FString(TEXT(" "))))
			.Replace(BSLangue::IsFrench() ? TEXT(" puis saut)") : TEXT(" then jump)"), *(FString(BSLangue::IsFrench() ? TEXT(" puis ") : TEXT(" then ")) + BSKeyGlyph::Spoken(Jump) + FString(TEXT(")"))));
	}
	return Out;
}

FString BSMenuHub::MoveName(const FBSMenuTexts& Texts, const FString& Tag)
{
	for (const BSMenuHubDetail::FMove& M : BSMenuHubDetail::Moves)
	{
		if (Tag == FString(M.Tag))
		{
			const FString Name(M.Text);
			return Name.StartsWith(TEXT("move.")) ? Texts.Get(Name) : BSLangue::Tr(Name);
		}
	}
	return FString();
}

// ----------------------------------------------------------------------------------------- Étiquettes, atelier

void FBSMenuHubOverlay::ShowCue(const FString& Text, const FBSMenuColor& Tint, float Seconds)
{
	CueText = Text;
	CueTint = Tint;
	CueAt = Time;
	CueS = Seconds;
}

void FBSMenuHubOverlay::Say(const FString& Text, const FBSMenuColor& Flame, float Seconds, float Delay)
{
	SaidText = Text;
	SaidTint = Flame;
	SaidAt = Time + Delay;
	SaidS = Text.IsEmpty() ? 0.f : Seconds;
}


float FBSMenuHubOverlay::ReplyShare() const
{
	if (ReplyText.IsEmpty() || SaidS <= 0.f) { return 0.f; }
	const float Age = Time - (SaidAt + SaidS + ReplyGapS);
	if (Age < 0.f || Age >= ReplyS) { return 0.f; }
	return Env.bReduceMotion ? 1.f : FMath::Clamp(Age / 0.5f, 0.02f, 1.f) * FMath::Clamp((ReplyS - Age) / 0.6f, 0.f, 1.f);
}

void FBSMenuHubOverlay::Kindle(const FBSMenuHearthGain& Gain)
{
	Kindled = Gain;
	KindledAt = Time;
}

void FBSMenuHubOverlay::PaintKindle(IBSMenuCanvas& C) const
{
	using namespace BSMenuTint;
	const float Age = Time - KindledAt;
	if (Kindled.Lit.Num() == 0 || Age < 0.f || Age >= KindleS) { return; }
	const FBSMenuLayer Layer(C, Env.bReduceMotion ? 1.f : FMath::Clamp((KindleS - Age) / 0.5f, 0.f, 1.f));
	const int32 Best = BSMenuHearth::Finest(Kindled.Lit);
	const FBSMenuHearthPiece& P = Kindled.Lit[Best];
	FBSMenuBreak B;
	B.Kind = P.Kind;
	B.Name = P.Name;
	// Ce que le gain fait, avec ses chiffres ; à défaut, où le retrouver
	const FString Effect = P.Kind == FString(TEXT("carte")) || P.Kind == FString(TEXT("mutateur")) ? Catalog.HearthNote(P.Kind, P.Target) : FString();
	B.Use = !Effect.IsEmpty() ? Effect : BSMenuHearth::KindUse(P.Kind).IsEmpty() ? BS_TR("Elle se lit au Foyer.") : BSMenuHearth::KindUse(P.Kind);
	B.Art = Catalog.HearthArt(P.Kind, P.Target);
	B.Tint = Kindled.LitColors.IsValidIndex(Best) ? Kindled.LitColors[Best] : Gold;
	for (int32 I = 0; I < Kindled.Lit.Num(); ++I)
	{
		if (I != Best) { B.Others += B.Others.IsEmpty() ? BS_SAY("Et aussi : %s", Kindled.Lit[I].Name) : FString(TEXT(", ")) + Kindled.Lit[I].Name; }
	}
	const float W = FMath::Min(BSMenuHearth::BreakW, C.Width() - 80.f);
	BSMenuHearth::PaintBreak(C, {(C.Width() - W) * 0.5f, 48.f, W, BSMenuHearth::BreakH}, B, Env.bReduceMotion ? 6.f : Age, Env.bReduceMotion ? 0.f : Time);
}

void FBSMenuHubOverlay::SetSight(const FString& Text, const FBSMenuColor& Tint)
{
	bSight = !Text.IsEmpty() && (SightText == Text || SightShare <= 0.f);
	if (bSight)
	{
		SightText = Text;
		SightTint = Tint;
	}
}

void FBSMenuHubOverlay::PaintVoice(IBSMenuCanvas& C, const FString& Text, const FBSMenuColor& Tint, float Seen) const
{
	using namespace BSMenuHubDetail;
	if (Seen <= 0.f || Text.IsEmpty()) { return; }
	const FBSMenuLayer Layer(C, Seen);
	const FBSMenuTextStyle St = BSMenuDraw::Body(22.f, Ink).Aligned(EBSMenuAlign::Left);
	constexpr float FlameRoom = 40.f;
	const float Most = FMath::Min(1080.f, C.Width() - 160.f) - FlameRoom - 52.f;
	const TArray<FString> Lines = C.Wrap(Text, St, Most);
	float Wide = 0.f;
	for (const FString& Line : Lines) { Wide = FMath::Max(Wide, C.TextWidth(Line, St)); }
	const float W = Wide + FlameRoom + 52.f;
	const float H = 28.f + 30.f * static_cast<float>(Lines.Num());
	const FBSMenuRect R{C.Width() * 0.5f - W * 0.5f, 962.f - H, W, H};
	C.Gradient({R.X - 60.f, R.Y, R.W + 120.f, R.H}, true, {{0.f, InkGround.WithA(0.f)}, {0.1f, InkGround.WithA(0.84f)}, {0.9f, InkGround.WithA(0.84f)}, {1.f, InkGround.WithA(0.f)}});
	BSMenuHearth::PaintFlame(C, {R.X + 36.f, R.Y + H * 0.5f + 17.f}, 34.f, Tint, Env.bReduceMotion ? 0.f : Time);
	for (int32 I = 0; I < Lines.Num(); ++I) { C.Text(R.X + 26.f + FlameRoom, R.Y + 36.f + 30.f * static_cast<float>(I), Lines[I], St); }
}

/** Vulcain répond : son buste sort de l'ombre à gauche de sa phrase, sous son nom. Sa lueur (œil, entailles, éclat d'âme) respire. */
void FBSMenuHubOverlay::PaintSmith(IBSMenuCanvas& C, float Seen) const
{
	if (Seen <= 0.f || ReplyText.IsEmpty()) { return; }
	const FBSMenuLayer Layer(C, Seen);
	const FString Art = BSMenuDraw::PlaceArt(TEXT("vulcain.png"));
	const FBSMenuPoint Size = C.ImageSize(Art);
	constexpr float HeroRoom = 320.f; // demi-largeur laissée au héros, au centre de l'écran
	constexpr float Foot = IBSMenuCanvas::Height; // le buste s'appuie sur le bord de l'écran
	const float Slim = Size.Y > 0.f ? Size.X / Size.Y : 0.f;
	const float Tall = FMath::Min(540.f, (C.Width() * 0.5f - HeroRoom - 24.f) / FMath::Max(Slim, 0.1f));
	const float Bust = Tall * Slim;
	const float X = C.Width() * 0.5f - HeroRoom - Bust;
	const FBSMenuTextStyle St = BSMenuDraw::Body(30.f, BSMenuTint::Ink);
	const FBSMenuColor Moon = FBSMenuColor::Hex(0xD8E4F0); // jamais turquoise : c'est la couleur du Fantassin
	const FBSMenuTextStyle Name = BSMenuDraw::Title(40.f, Moon).Aligned(EBSMenuAlign::Left);
	const float Said = X + Bust + 30.f;
	const float Most = FMath::Min(860.f, C.Width() - 80.f - Said);
	const TArray<FString> Lines = C.Wrap(ReplyText, St, Most);
	const FString Who(BS_TR("Vulcain"));
	float Wide = C.TextWidth(Who, Name);
	for (const FString& Line : Lines) { Wide = FMath::Max(Wide, C.TextWidth(Line, St)); }
	const float H = 100.f + 39.f * static_cast<float>(Lines.Num());
	const float Top = 1022.f - H;
	// Une seule ombre bleu nuit, du buste à la phrase : aucun bord droit, et le héros ne transparaît pas sous le texte
	const FBSMenuRect Whole{0.f, 0.f, 1.f, 1.f};
	const float Left = X - Bust * 0.35f;
	const float High = FMath::Max(Tall * 0.86f, (Foot - Top) / 0.5f);
	C.Image(BSMenuDraw::PlaceArt(TEXT("vulcain_encre.png")), {Left, Foot - High, (Said + Wide - Left) / 0.66f, High}, Whole, FBSMenuColor::Hex(0x070B14).WithA(0.97f));
	const FBSMenuRect Body{X + (Env.bReduceMotion ? 0.f : -18.f * (1.f - Seen)), Foot - Tall, Bust, Tall};
	C.Image(Art, Body, Whole, FBSMenuColor{});
	const float Breath = Env.bReduceMotion ? 0.5f : 0.5f + 0.5f * FMath::Sin(Time * 1.7f);
	C.Image(BSMenuDraw::PlaceArt(TEXT("vulcain_lueur.png")), Body, Whole, FBSMenuColor{1.f, 1.f, 1.f, 0.35f + 0.6f * Breath});
	// Des éclats d'âme montent du cristal qu'il tient
	constexpr int32 NumMotes = 9;
	for (int32 I = 0; I < NumMotes && !Env.bReduceMotion; ++I)
	{
		const float Seed = static_cast<float>(I) * 0.618f;
		const float Life = FMath::Fmod(Time * (0.16f + 0.05f * FMath::Fmod(Seed * 3.1f, 1.f)) + Seed, 1.f);
		const float Sway = FMath::Sin(Time * 1.3f + 6.28f * Seed) * 9.f * Life + (FMath::Fmod(Seed * 7.3f, 1.f) - 0.5f) * 70.f * Life;
		const float R = 3.6f * (1.f - 0.6f * Life);
		const FBSMenuPoint P{Body.X + Bust * 0.604f + Sway, Body.Y + Tall * 0.66f - 200.f * Life};
		const float A = FMath::Clamp(Life * 6.f, 0.f, 1.f) * (1.f - Life);
		C.Poly({{P.X, P.Y - 1.8f * R}, {P.X + R, P.Y}, {P.X, P.Y + 1.8f * R}, {P.X - R, P.Y}}, Moon.WithA(0.95f * A));
	}
	C.Text(Said, Top + 42.f, Who, Name);
	C.Gradient({Said, Top + 56.f, FMath::Min(360.f, Wide), 1.5f}, true, {{0.f, Moon.WithA(0.85f)}, {1.f, Moon.WithA(0.f)}});
	C.Poly({{Said, Top + 49.f}, {Said + 4.5f, Top + 56.75f}, {Said, Top + 64.5f}, {Said - 4.5f, Top + 56.75f}}, Moon); // l'éclat qu'il tient ouvre le filet
	for (int32 I = 0; I < Lines.Num(); ++I) { C.Text(Said, Top + 100.f + 39.f * static_cast<float>(I), Lines[I], St); }
}

void FBSMenuHubOverlay::Settle(float Dt)
{
	constexpr float FadeS = 0.18f;
	SightShare = Env.bReduceMotion ? (bSight ? 1.f : 0.f) : FMath::Clamp(SightShare + (bSight ? Dt : -Dt) / FadeS, 0.f, 1.f);
	const TArray<int32> Wanted = BSMenuHub::NamesToShow(Labels, Workshop.IsOpen());
	for (int32 I = 0; I < Labels.Num(); ++I)
	{
		FPresence* Mine = nullptr;
		for (FPresence& P : Presences) { if (P.Text == Labels[I].Text) { Mine = &P; } }
		const bool bOn = Wanted.Contains(I) && !Crowded.Contains(Labels[I].Text);
		if (Mine == nullptr)
		{
			FPresence Made;
			Made.Text = Labels[I].Text;
			Made.Share = bOn ? 1.f : 0.f;
			Presences.Add(Made);
			continue;
		}
		Mine->Share = Env.bReduceMotion ? (bOn ? 1.f : 0.f) : FMath::Clamp(Mine->Share + (bOn ? Dt : -Dt) / FadeS, 0.f, 1.f);
	}
}

float FBSMenuHubOverlay::Share(const FBSMenuHubLabel& Label, bool bWanted) const
{
	for (const FPresence& P : Presences)
	{
		if (P.Text == Label.Text) { return P.Share; }
	}
	return bWanted ? 1.f : 0.f;
}

FString FBSMenuHubOverlay::TargetLine() const
{
	for (const FBSMenuHubLabel& L : Labels)
	{
		if (L.bTarget) { return L.Sub; }
	}
	return FString();
}

void FBSMenuHubOverlay::Paint(IBSMenuCanvas& C) const
{
	using namespace BSMenuHubDetail;
	const FString KeyName = InteractKey;
	const FBSMenuRect Panel = Workshop.IsOpen() ? WorkshopRect(C) : FBSMenuRect{};
	TArray<FBSMenuRect> Placed;
	const FBSMenuTextStyle Small = BSMenuDraw::Body(20.f, Ink);
	const auto Framed = [&C](const FBSMenuHubLabel& L)
	{
		return L.bInFront && L.Anchor.X >= 0.f && L.Anchor.X <= C.Width() && L.Anchor.Y >= 0.f && L.Anchor.Y <= IBSMenuCanvas::Height;
	};
	const auto NameStyle = [](const FBSMenuHubLabel& L) { return BSMenuDraw::Title(30.f, L.bInside ? Ink : Ink.Fade(0.88f)).Aligned(EBSMenuAlign::Left); };
	const auto KeyRoom = [&C, &KeyName](const FBSMenuHubLabel& L) { return L.bInside ? BSMenuDraw::KeyWidth(C, KeyName) + 14.f : 0.f; };
	const auto PlaceOf = [this, &C, &Small, &NameStyle, &KeyRoom](const FBSMenuHubLabel& L)
	{
		const float SubW = L.Sub.IsEmpty() ? 0.f : C.TextWidth(L.Sub, Small);
		const float W = FMath::Max(KeyRoom(L) + C.TextWidth(L.Text, NameStyle(L)), SubW) + 36.f;
		const float H = L.Sub.IsEmpty() ? 46.f : 76.f;
		const FBSMenuPoint Mid = BSMenuHub::ClampCenter(L.Anchor, {W * 0.5f, H * 0.5f}, C.Width(), IBSMenuCanvas::Height, Catalog.StationMarginPx);
		return FBSMenuRect{Mid.X - W * 0.5f, Mid.Y - H * 0.5f, W, H};
	};
	Crowded.Reset();
	// Les noms voulus d'abord ; ceux qui s'effacent ensuite, sans prendre la place des autres
	TArray<int32> Order = BSMenuHub::NamesToShow(Labels, Workshop.IsOpen());
	const int32 NumWanted = Order.Num();
	for (int32 I = 0; I < Labels.Num(); ++I)
	{
		if (!Order.Contains(I)) { Order.Add(I); }
	}
	// Le mannequin compte tant que son nom se voit, même en train de s'effacer : les autres redescendent au même rythme
	const FBSMenuHubLabel* Body = nullptr;
	FBSMenuRect BodyName;
	float BodySeen = 0.f;
	for (int32 Rank = 0; Rank < Order.Num(); ++Rank)
	{
		const FBSMenuHubLabel& L = Labels[Order[Rank]];
		if (L.bTarget && Framed(L))
		{
			Body = &L;
			BodyName = PlaceOf(L);
			BodySeen = Share(L, Rank < NumWanted);
		}
	}
	for (int32 Rank = 0; Rank < Order.Num(); ++Rank)
	{
		const FBSMenuHubLabel& L = Labels[Order[Rank]];
		const float Seen = Share(L, Rank < NumWanted);
		const bool bWanted = Rank < NumWanted;
		if (Seen <= 0.f && !bWanted)
		{
			continue;
		}
		// Station hors champ : pas de bout de nom coupé au bord
		if (!Framed(L))
		{
			continue;
		}
		const FBSMenuTextStyle Name = NameStyle(L);
		const float KeyW = KeyRoom(L);
		const float NameW = C.TextWidth(L.Text, Name);
		FBSMenuRect R = PlaceOf(L);
		const float W = R.W;
		if (Body != nullptr && !L.bTarget && !L.bInside)
		{
			R.Y = FMath::Max(R.Y - BSMenuHub::LiftOverTarget(R, BodyName, *Body) * BodySeen, Catalog.StationMarginPx);
		}
		if (BSMenuHub::LiftToClear(R, Placed, BSMenuHub::LabelGapPx) > 0.f || (Workshop.IsOpen() && R.Right() > Panel.X && R.Y < Panel.Bottom() && Panel.Y < R.Bottom()))
		{
			// Sans Settle (premier rendu), pas de fondu en cours : le nom de trop n'est simplement pas dessiné
			Crowded.Add(L.Text);
			if (Presences.IsEmpty()) { continue; }
		}
		else if (bWanted && (!L.bTarget || BodySeen >= 1.f))
		{
			// Le mannequin ne prend sa place qu'une fois paru : le nom qui monte par-dessus lui ne clignote pas
			Placed.Add(R);
		}
		if (Seen <= 0.f)
		{
			continue;
		}
		const float Far = FMath::Clamp(1.25f - L.Distance * 0.045f, 0.9f, 1.f);
		const FBSMenuLayer Layer(C, Seen * (L.bInside ? 1.f : Far));
		BSMenuDraw::PlaceShade(C, R, NameW + KeyW, L.Tint, L.bInside);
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
	const float Hint = FMath::Clamp(Time / 0.4f, 0.f, 1.f) * FMath::Clamp((9.f - Time) / 0.8f, 0.f, 1.f) * (1.f - ReplyShare()); // Vulcain parle au même endroit
	if (Hint > 0.f && !Workshop.IsOpen())
	{
		const FBSMenuLayer Layer(C, Hint);
		const FString Line(BS_TR("Entraîne-toi sur le mannequin, puis franchis la Porte de l'Arène"));
		const FBSMenuTextStyle St = BSMenuDraw::Body(22.f, Ink).Aligned(EBSMenuAlign::Center);
		const float W = C.TextWidth(Line, St) + 64.f;
		C.Gradient({C.Width() * 0.5f - W * 0.5f - 60.f, 978.f, W + 120.f, 52.f}, true, {{0.f, InkGround.WithA(0.f)}, {0.18f, InkGround.WithA(0.76f)}, {0.82f, InkGround.WithA(0.76f)}, {1.f, InkGround.WithA(0.f)}});
		C.Text(C.Width() * 0.5f, 1012.f, Line, St);
	}
	if (!Workshop.IsOpen())
	{
		const float Age = Time - SaidAt;
		const float Said = Age >= 0.f && Age < SaidS ? (Env.bReduceMotion ? 1.f : FMath::Clamp(Age / 0.5f, 0.f, 1.f) * FMath::Clamp((SaidS - Age) / 0.6f, 0.f, 1.f)) : 0.f;
		if (Said > 0.f) { PaintVoice(C, SaidText, SaidTint, Said); }
		else if (const float Back = ReplyShare(); Back > 0.f) { PaintSmith(C, Back); }
		else { PaintVoice(C, SightText, SightTint, SightShare); }
	}
	PaintKindle(C);
	const float CueAge = Time - CueAt;
	if (CueAge >= 0.f && CueAge < CueS)
	{
		// Sous le héros, là où l'œil est déjà : la consigne arrive avec le geste du mannequin
		const float Seen = Env.bReduceMotion ? 1.f : FMath::Clamp(CueAge / 0.08f, 0.f, 1.f) * FMath::Clamp((CueS - CueAge) / 0.14f, 0.f, 1.f);
		const FBSMenuLayer Layer(C, Seen);
		const FBSMenuTextStyle St = BSMenuDraw::Strong(26.f, Ink);
		const float CueW = BSMenuDraw::KeyedWidth(C, CueText, St);
		const float W = CueW + 72.f;
		const FBSMenuRect R{C.Width() * 0.5f - W * 0.5f, 820.f, W, 58.f};
		C.Gradient({R.X - 50.f, R.Y, R.W + 100.f, R.H}, true, {{0.f, InkGround.WithA(0.f)}, {0.16f, InkGround.WithA(0.86f)}, {0.84f, InkGround.WithA(0.86f)}, {1.f, InkGround.WithA(0.f)}});
		const float Left = CueW * FMath::Clamp(1.f - CueAge / CueS, 0.f, 1.f);
		C.Box({R.X + (R.W - Left) * 0.5f, R.Bottom() - 3.f, Left, 3.f}, CueTint);
		BSMenuDraw::Keyed(C, R.X + (R.W - CueW) * 0.5f, R.Y + 38.f, CueW + 4.f, CueText, St, 30.f, 1);
	}
	if (Workshop.IsOpen())
	{
		PaintWorkshop(C);
	}
}

/** Hauteur d'une ligne de l'atelier. */
static constexpr float GoalRowH = 30.f;

FBSMenuRect FBSMenuHubOverlay::WorkshopRect(const IBSMenuCanvas& C) const
{
	// Compact et haut : la lame du héros, tenue à droite de l'image, reste dégagée
	const float W = 500.f;
	return FBSMenuRect{C.Width() - W - 40.f, 24.f, W, 92.f + GoalRowH * static_cast<float>(Workshop.GetGoals().Num()) + (TargetLine().IsEmpty() ? 14.f : 58.f)};
}

void FBSMenuHubOverlay::PaintWorkshop(IBSMenuCanvas& C) const
{
	using namespace BSMenuHubDetail;
	const TArray<FBSMenuWorkshop::FGoal>& Goals = Workshop.GetGoals();
	const FBSMenuRect R = WorkshopRect(C);
	const float W = R.W;
	// « Toucher avec » dit une fois dans le titre plutôt qu'à chaque ligne
	const FString Lead(BSLangue::IsFrench() ? TEXT("Toucher avec ") : TEXT("Hit with "));
	bool bSameLead = true;
	for (const FBSMenuWorkshop::FGoal& G : Goals)
	{
		bSameLead = bSameLead && Catalog.T(G.TextKey).StartsWith(Lead);
	}
	const bool bAll = Workshop.IsComplete();
	BSMenuDraw::Panel(C, R, bAll ? Gold : Steel, 0.93f, EBSMatter::Wood);
	C.Text(R.X + 30.f, R.Y + 48.f, bAll ? BS_TR("Atelier terminé") : (bSameLead ? BS_TR("Touche le mannequin avec") : BS_TR("Atelier de combos")), BSMenuDraw::Title(34.f, bAll ? GoldLight : Ink));
	C.Text(R.Right() - 26.f, R.Y + 48.f, FString::FromInt(Workshop.NumDone()) + FString(TEXT(" / ")) + FString::FromInt(Goals.Num()),
		BSMenuDraw::Number(26.f, Soft).Aligned(EBSMenuAlign::Right));
	BSMenuDraw::Bar(C, {R.X + 30.f, R.Y + 64.f, W - 56.f, 4.f}, static_cast<float>(Workshop.NumDone()) / static_cast<float>(FMath::Max(Goals.Num(), 1)), bAll ? Gold : Steel);
	for (int32 I = 0; I < Goals.Num(); ++I)
	{
		const FBSMenuWorkshop::FGoal& G = Goals[I];
		const float Y = R.Y + 82.f + GoalRowH * static_cast<float>(I);
		const float Flash = Env.bReduceMotion ? 0.f : FMath::Clamp(1.f - (Time - G.DoneAt) / 0.7f, 0.f, 1.f);
		if (G.bDone && Flash > 0.f)
		{
			C.Gradient({R.X + 3.f, Y, W - 3.f, GoalRowH - 2.f}, true, {{0.f, SteelLight.WithA(0.4f * Flash)}, {1.f, SteelLight.WithA(0.f)}});
		}
		C.Text(R.X + 30.f, Y + 23.f, FString(G.bDone ? TEXT("✓") : TEXT("○")), BSMenuDraw::Body(20.f, G.bDone ? SteelLight : Dim));
		const FString Goal = BSMenuHub::GoalText(Catalog.T(G.TextKey), AttackKey, JumpKey);
		C.TextFit(R.X + 62.f, Y + 23.f, W - 88.f, bSameLead ? Goal.Mid(Lead.Len(), Goal.Len() - Lead.Len()) : Goal, BSMenuDraw::Body(20.f, G.bDone ? Dim : Ink), 18.f);
	}
	// La mesure du mannequin se lit ici : rien ne flotte entre le héros et sa cible
	const FString Measure = TargetLine();
	if (!Measure.IsEmpty())
	{
		BSMenuDraw::Rule(C, R.X + 30.f, R.Bottom() - 46.f, W - 60.f, Steel.WithA(0.35f));
		C.TextFit(R.X + 30.f, R.Bottom() - 16.f, W - 60.f, Measure, BSMenuDraw::Body(20.f, Ink), 18.f);
	}
}

// ------------------------------------------------------------------------------------------------ Records

namespace BSMenuRecordsDetail
{
	constexpr float HeroH = 52.f;
	constexpr float Gap = 48.f;
	/** Agrandissement des textes demandé (0 à 0,5) : les rangées descendent et s'écartent d'autant. */
	static float Extra() { return BSComfort::Get().TextScale - 1.f; }
	static float Down(float Y, float More) { return Y + More * Extra(); }
	static float RowH() { return Down(78.f, 36.f); }
	static float GoalH() { return Down(80.f, 34.f); }
	static float RowTop() { return Down(406.f, 150.f); }
	static float HeroTop() { return Down(476.f, 60.f); }
	/** Objectifs à gauche, parties à droite : date, niveau et graine demandent plus de place. */
	static float GoalsW(const FBSMenuRect& R) { return (R.W - 112.f - Gap) * 0.44f; }
	static float RunsW(const FBSMenuRect& R) { return (R.W - 112.f - Gap) * 0.56f; }
	// La hauteur suit le contenu, la même pour les deux onglets : le cadre ne saute pas de l'un à l'autre
	static FBSMenuRect Frame(float Width, const FBSMenuProfile& P)
	{
		FBSMenuRect R = BSMenuHubDetail::Shell(Width);
		// Grands textes : le cadre prend de la largeur, les lignes gardent leurs mots
		const float Wide = FMath::Min(R.W * (1.f + 0.78f * Extra()), FMath::Max(Width - 48.f, R.W));
		R.X -= (Wide - R.W) * 0.5f;
		R.W = Wide;
		const float Lists = FMath::Max(GoalH() * static_cast<float>(FMath::Min(P.Objectives.Num(), 3)), RowH() * static_cast<float>(FMath::Clamp(P.Recent.Num(), 1, FBSMenuRecords::MaxRuns)));
		const float H = FMath::Min(FMath::Max(RowTop() + Lists, HeroTop() + HeroH * static_cast<float>(FMath::Max(P.Heroes.Num(), 1))) + 112.f, R.H);
		R.Y += (R.H - H) * 0.5f;
		R.H = H;
		return R;
	}
}

void FBSMenuRecords::Rebuild()
{
	const FBSMenuRect R = BSMenuRecordsDetail::Frame(Width, Profile);
	FBSMenuItem It;
	It.Id = TEXT("close");
	It.Label = T(TEXT("meta.close"));
	It.Kind = EBSMenuItemKind::Button;
	It.Tag = Env.bPad ? TEXT("B") : TEXT("Échap");
	It.Rect = {R.Right() - 56.f - 220.f, R.Bottom() - 82.f, 220.f, 52.f};
	TArray<FBSMenuItem> All = {It};
	const FString Names[2] = {BS_TR("Progression"), BS_TR("Statistiques")};
	for (int32 I = 0; I < 2; ++I)
	{
		FBSMenuItem One;
		One.Id = FString(TEXT("tab:")) + FString::FromInt(I);
		One.Label = Names[I];
		One.Kind = EBSMenuItemKind::Segment;
		One.bOn = I == Tab;
		One.Rect = {R.X + 56.f + 232.f * static_cast<float>(I), R.Y + 122.f, 220.f, 48.f};
		All.Add(One);
	}
	const float ColW = BSMenuRecordsDetail::RunsW(R);
	const float RX = R.X + 56.f + BSMenuRecordsDetail::GoalsW(R) + BSMenuRecordsDetail::Gap;
	if (Tab == 0 && Profile.bHasTitles)
	{
		FBSMenuItem Swap;
		Swap.Id = TEXT("next_title");
		Swap.Label = T(TEXT("meta.hub_title_button"));
		Swap.Kind = EBSMenuItemKind::Button;
		Swap.Rect = {R.X + 56.f + 174.f, R.Y + BSMenuRecordsDetail::Down(300.f, 66.f), 210.f, 44.f};
		All.Add(Swap);
	}
	for (int32 I = 0; Tab == 0 && I < Profile.Recent.Num() && I < MaxRuns; ++I)
	{
		if (SeedOf(I).IsEmpty())
		{
			continue;
		}
		const float Y = R.Y + BSMenuRecordsDetail::RowTop() + BSMenuRecordsDetail::RowH() * static_cast<float>(I);
		FBSMenuItem Replay;
		Replay.Id = FString(TEXT("replay:")) + FString::FromInt(I);
		Replay.Label = BS_TR("Rejouer");
		Replay.Kind = EBSMenuItemKind::Button;
		Replay.Rect = {RX + ColW - 116.f, Y + (BSMenuRecordsDetail::RowH() - 4.f - 46.f) * 0.5f, 116.f, 46.f};
		FBSMenuItem Copy = Replay;
		Copy.Id = FString(TEXT("copy:")) + FString::FromInt(I);
		Copy.Label = Copied == I ? BS_TR("Copié") : BS_TR("Copier");
		Copy.Rect.X -= 116.f;
		Copy.Rect.W = 106.f;
		All.Add(Copy);
		All.Add(Replay);
	}
	Page.Set(All, TEXT("close"));
}

void FBSMenuRecords::SetTab(int32 Next)
{
	if (Next == Tab) { return; }
	Tab = Next;
	Rebuild();
	Page.SetFocus(FString(TEXT("tab:")) + FString::FromInt(Tab));
	Sound(EBSMenuSound::Focus);
}

bool FBSMenuRecords::OnInput(EBSMenuInput In)
{
	if (In != EBSMenuInput::PrevTab && In != EBSMenuInput::NextTab) { return false; }
	SetTab(1 - Tab);
	return true;
}

void FBSMenuRecords::OnAccept(const FBSMenuItem& Item)
{
	if (Item.Id.StartsWith(TEXT("tab:")))
	{
		SetTab(Item.Id.EndsWith(TEXT("1")) ? 1 : 0);
		return;
	}
	if (Item.Id == FString(TEXT("next_title")))
	{
		Sound(EBSMenuSound::Accept);
		Emit(TEXT("next_title"));
		return;
	}
	const bool bCopy = Item.Id.StartsWith(TEXT("copy:"));
	if (!bCopy && !Item.Id.StartsWith(TEXT("replay:")))
	{
		OnBack();
		return;
	}
	int32 Rank = 0;
	while (Rank < MaxRuns && !Item.Id.EndsWith(FString(TEXT(":")) + FString::FromInt(Rank)))
	{
		++Rank;
	}
	Sound(EBSMenuSound::Accept);
	Emit(bCopy ? FString(TEXT("copy_seed")) : FString(TEXT("replay_run")), FString::FromInt(Rank));
	if (bCopy)
	{
		Copied = Rank;
		CopiedAt = Time;
		Rebuild();
	}
}

void FBSMenuRecords::OnTick(float)
{
	if (Copied >= 0 && Time - CopiedAt > CopiedS)
	{
		Copied = -1;
		Rebuild();
	}
}

void FBSMenuRecords::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuHubDetail;
	const float K = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.2f);
	const FBSMenuLayer Layer(C, K, 0.f, 14.f * (1.f - K));
	const FBSMenuRect R = BSMenuRecordsDetail::Frame(C.Width(), Profile);
	PaintShell(C, R, K, BS_TR("Records"), EBSMatter::Slate);
	const float TabX = BSMenuDraw::KeyHintRight(C, R.Right() - 56.f, R.Y + 80.f, FString(Env.bPad ? TEXT("RB") : *Env.NextTabKey), BS_TR("Onglets"));
	BSMenuDraw::KeyHintRight(C, TabX - 4.f, R.Y + 80.f, FString(Env.bPad ? TEXT("LB") : *Env.PrevTabKey), FString());
	if (Tab == 0) { PaintProgress(C, R); }
	else { PaintFigures(C, R); }
	DrawItems(C);
}

void FBSMenuRecords::PaintProgress(IBSMenuCanvas& C, const FBSMenuRect& R) const
{
	using namespace BSMenuHubDetail;
	using BSMenuRecordsDetail::Down;
	const float X = R.X + 56.f;
	const float ColW = BSMenuRecordsDetail::GoalsW(R);
	const float RunW = BSMenuRecordsDetail::RunsW(R);
	const float RX = X + ColW + BSMenuRecordsDetail::Gap;
	// Maîtrise : rang et progression ; le chiffre compte dans le rang en cours, comme la barre et l'écran de fin (U98)
	const int32 Rank = Catalog.RankFor(Profile.Pm);
	const bool bMax = Rank >= Catalog.RankMax;
	const int32 Lo = Catalog.RankThreshold(Rank);
	const int32 Hi = Catalog.RankThreshold(Rank + 1);
	// Le rang, frappé dans la pierre ; un jonc de bronze se referme autour à mesure qu'on approche du suivant
	const FBSMenuPoint Seal{X + 74.f, R.Y + Down(268.f, 40.f)};
	constexpr float Ring = 66.f;
	C.Circle(Seal, Ring + 7.f, 0.f, FBSMenuColor{0.f, 0.f, 0.f, 0.34f});
	C.Circle(Seal, Ring, 7.f, FBSMenuColor{0.f, 0.f, 0.f, 0.5f});
	C.Circle({Seal.X, Seal.Y + 1.f}, Ring + 7.f, 1.f, FBSMenuColor{0.75f, 0.85f, 0.95f, 0.16f});
	const float Ratio = (bMax ? 1.f : static_cast<float>(Profile.Pm - Lo) / static_cast<float>(FMath::Max(Hi - Lo, 1))) * BSMenuDraw::Ease(Env.bReduceMotion ? 9.f : Time, 0.15f, 0.6f);
	TArray<FBSMenuPoint> Arc;
	const int32 Steps = FMath::CeilToInt(64.f * FMath::Clamp(Ratio, 0.f, 1.f));
	for (int32 I = 0; I <= Steps; ++I)
	{
		const float A = 2.f * PI * FMath::Min(static_cast<float>(I) / 64.f, Ratio);
		Arc.Add({Seal.X + Ring * FMath::Sin(A), Seal.Y - Ring * FMath::Cos(A)});
	}
	if (Arc.Num() > 1) { C.Stroke(Arc, 7.f, Gold); }
	const FString Digits = FString::FromInt(Rank);
	const FBSMenuTextStyle Carved = BSMenuDraw::Title(Digits.Len() > 1 ? 66.f : 80.f, GoldLight).Aligned(EBSMenuAlign::Center);
	C.Text(Seal.X, Seal.Y + Carved.Px * 0.31f, Digits, Carved);
	const float TX = X + 174.f;
	const float TW = ColW - 174.f;
	C.TextFit(TX, R.Y + Down(226.f, 20.f), TW, BS_TR("Maîtrise") + FString(TEXT("  ·  ")) + Texts.Format(TEXT("meta.rank"), {Digits}), BSMenuDraw::Title(32.f), 22.f);
	C.TextFit(TX, R.Y + Down(254.f, 38.f), TW, bMax ? BS_SAY("%d PM", Profile.Pm) + FString(TEXT("  ·  ")) + T(TEXT("meta.rank_max")) : Texts.Format(TEXT("meta.rank_progress"), {BSMenuFormat::GroupDigits(Profile.Pm - Lo), BSMenuFormat::GroupDigits(Hi - Lo)}),
		BSMenuDraw::Body(20.f), 18.f);
	const FString Worn = !Profile.Title.IsEmpty() ? Profile.Title : (Profile.bHasTitles ? BS_TR("Aucun titre porté") : BS_TR("Aucun titre gagné"));
	C.TextFit(TX, R.Y + Down(286.f, 54.f), TW, Worn, BSMenuDraw::Strong(22.f, Profile.Title.IsEmpty() ? Soft : GoldLight), 18.f);
	// Déblocages récents
	C.Text(RX, R.Y + Down(216.f, 20.f), BS_TR("Déblocages récents"), BSMenuDraw::Body(18.f, Dim));
	FString Names;
	for (const FString& One : Profile.Unlocks) { Names = Names + (Names.IsEmpty() ? TEXT("") : TEXT(", ")) + One; }
	C.Paragraph(RX, R.Y + Down(246.f, 36.f), RunW, Names.IsEmpty() ? T(TEXT("meta.hub_no_recent")) : BSMenuFormat::Upper(Names.Mid(0, 1)) + Names.Mid(1, Names.Len() - 1), BSMenuDraw::Body(20.f, Ink), 27.f, 3);
	// Objectifs en cours du profil, puis dernières parties
	BSMenuDraw::Section(C, X, R.Y + Down(388.f, 144.f), ColW, T(TEXT("meta.hub_objectives")));
	for (int32 I = 0; I < FMath::Min(Profile.Objectives.Num(), 3); ++I)
	{
		const FBSMenuObjective& O = Profile.Objectives[I];
		const float Y = R.Y + BSMenuRecordsDetail::RowTop() + 4.f + BSMenuRecordsDetail::GoalH() * static_cast<float>(I);
		const float High = BSMenuRecordsDetail::GoalH() - 12.f;
		if (I > 0) { BSMenuDraw::Groove(C, X, Y - 6.f, ColW); }
		C.TextFit(X, Y + High * 0.5f + 7.f, ColW - 110.f, O.Label, BSMenuDraw::Body(20.f, Ink), 17.f);
		C.Text(X + ColW, Y + High * 0.5f + 7.f, BS_SAY("+%d PM", O.Pm), BSMenuDraw::Strong(20.f, GoldLight).Aligned(EBSMenuAlign::Right));
	}
	if (Profile.Objectives.Num() == 0)
	{
		C.Paragraph(X, R.Y + Down(442.f, 150.f), ColW, BS_TR("Tous les objectifs sont accomplis."), BSMenuDraw::Body(20.f, Dim), 28.f);
	}
	BSMenuDraw::Section(C, RX, R.Y + Down(388.f, 144.f), RunW, BS_TR("Dernières parties"));
	if (Profile.Recent.Num() == 0)
	{
		C.Paragraph(RX, R.Y + Down(442.f, 150.f), RunW, BS_TR("Ta première partie s'affichera ici."), BSMenuDraw::Body(20.f, Dim), 28.f);
	}
	for (int32 I = 0; I < Profile.Recent.Num() && I < MaxRuns; ++I)
	{
		const float Y = R.Y + BSMenuRecordsDetail::RowTop() + BSMenuRecordsDetail::RowH() * static_cast<float>(I);
		const FString Seed = SeedOf(I);
		const FString Info = Profile.RecentInfo.IsValidIndex(I) ? Profile.RecentInfo[I] : FString();
		const FString Under = Info + (Info.IsEmpty() || Seed.IsEmpty() ? TEXT("") : TEXT("  ·  ")) + Seed;
		if (I > 0) { BSMenuDraw::Groove(C, RX, Y - 2.f, RunW); }
		const FString Told = BSLangue::Show(Profile.Recent[I]);
		const bool bWon = Told.StartsWith(BS_TR("Victoire"));
		// L'issue en tête, dans la lettre des titres : dorée si c'est une victoire
		const FString Dots(TEXT("  ·  "));
		int32 Cut = 0;
		while (Cut < Told.Len() && Told.Mid(Cut, Dots.Len()) != Dots) { ++Cut; }
		Cut = Cut < Told.Len() ? Cut : -1;
		const FString Verdict = Cut > 0 ? Told.Mid(0, Cut) : Told;
		const FString Rest = Cut > 0 ? Told.Mid(Cut + Dots.Len(), Told.Len() - Cut - Dots.Len()) : FString();
		const float TextW = RunW - (Seed.IsEmpty() ? 0.f : 236.f);
		const float Base = Y + (Under.IsEmpty() ? Down(44.f, 18.f) : Down(32.f, 14.f));
		const FBSMenuTextStyle Head = BSMenuDraw::Title(27.f, bWon ? GoldLight : Soft);
		const float Used = Rest.IsEmpty() ? 0.f : C.TextWidth(Verdict, Head) + 16.f;
		C.TextFit(RX, Base, TextW, Verdict, Head, 20.f);
		if (!Rest.IsEmpty()) { C.TextFit(RX + Used, Base, TextW - Used, Rest, BSMenuDraw::Body(20.f, bWon ? Ink : Soft), 17.f); }
		if (!Under.IsEmpty())
		{
			C.TextFit(RX, Y + Down(58.f, 36.f), TextW, Under, BSMenuDraw::Body(18.f, Dim), 16.f);
		}
	}
}

void FBSMenuRecords::PaintFigures(IBSMenuCanvas& C, const FBSMenuRect& R) const
{
	using namespace BSMenuHubDetail;
	using BSMenuRecordsDetail::Down;
	const float X = R.X + 56.f;
	const float W = R.W - 112.f;
	const auto Rate = [](int32 Won, int32 Games) { return Games > 0 ? BSMenuFormat::Share(static_cast<float>(Won) / static_cast<float>(Games)) : FString(TEXT("—")); };
	struct FTile
	{
		FString Label;
		FString Value;
	};
	// Le bilan d'abord, en une ligne ; dessous, une encoche par partie, comme on compte sur un mur
	const TArray<FTile> Score = {{BS_TR("Parties"), BSMenuFormat::GroupDigits(Profile.Games)}, {BS_TR("Victoires"), BSMenuFormat::GroupDigits(Profile.Victories)},
		{BS_TR("Défaites"), BSMenuFormat::GroupDigits(Profile.Defeats)}, {BS_TR("Abandons"), BSMenuFormat::GroupDigits(Profile.Abandons)},
		{BS_TR("Taux de victoire"), Rate(Profile.Victories, Profile.Games)}};
	float Bold = 44.f;
	float Plain = 21.f;
	const auto Spread = [&]()
	{
		float Sum = 0.f;
		for (const FTile& One : Score) { Sum += C.TextWidth(One.Value, BSMenuDraw::Title(Bold)) + 10.f + C.TextWidth(One.Label, BSMenuDraw::Body(Plain)); }
		return Sum;
	};
	if (Spread() + 4.f * 26.f > W) { Bold = 34.f; Plain = 18.f; }
	const float Between = FMath::Max((W - Spread()) / static_cast<float>(Score.Num() - 1), 12.f);
	float SX = X;
	for (int32 I = 0; I < Score.Num(); ++I)
	{
		const FBSMenuTextStyle Big = BSMenuDraw::Title(Bold, I == 1 && Profile.Victories > 0 ? GoldLight : Ink);
		C.Text(SX, R.Y + Down(222.f, 16.f), Score[I].Value, Big);
		SX += C.TextWidth(Score[I].Value, Big) + 10.f;
		C.Text(SX, R.Y + Down(222.f, 16.f), Score[I].Label, BSMenuDraw::Body(Plain, Soft));
		SX += C.TextWidth(Score[I].Label, BSMenuDraw::Body(Plain)) + Between;
	}
	constexpr int32 MostNotches = 75;
	const int32 Notches = FMath::Min(Profile.Games, MostNotches);
	const float Pitch = FMath::Min(W / static_cast<float>(FMath::Max(Notches, 1)), 22.f);
	const auto Scaled = [this, Notches](int32 N) { return Profile.Games > 0 ? FMath::RoundToInt(static_cast<float>(N) * static_cast<float>(Notches) / static_cast<float>(Profile.Games)) : 0; };
	const int32 WonTo = Scaled(Profile.Victories);
	const int32 LostTo = Scaled(Profile.Victories + Profile.Defeats);
	for (int32 I = 0; I < Notches; ++I)
	{
		// Longues : parties finies ; courtes : abandons. Un trait gravé n'est jamais tout à fait droit
		const float NX = X + 4.f + Pitch * static_cast<float>(I);
		const float Lean = static_cast<float>((I * 7) % 5 - 2);
		const float Top = R.Y + Down(242.f, 24.f) + (I < LostTo ? static_cast<float>((I * 5) % 4) : 16.f);
		const float Low = R.Y + Down(284.f, 28.f) - static_cast<float>((I * 3) % 4);
		C.Stroke({{NX + Lean + 1.5f, Top + 1.f}, {NX + 1.5f, Low + 1.f}}, 4.f, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
		C.Stroke({{NX + Lean, Top}, {NX, Low}}, 3.f, I < WonTo ? Gold : (I < LostTo ? Steel.WithA(0.55f) : Steel.WithA(0.32f)));
	}
	const TArray<FTile> Tiles = {{BS_TR("Temps de jeu"), BSMenuFormat::ClockOrDash(static_cast<float>(Profile.Played))}, {BS_TR("Record, partie complète"), BSMenuFormat::RecordTime(Profile.BestTime, Profile.BestPace)},
		{BS_TR("Record, partie courte"), BSMenuFormat::RecordTime(Profile.ShortTime, Profile.ShortPace)},
		{BS_TR("Meilleur niveau"), Profile.BestLevel > 0 ? FString::FromInt(Profile.BestLevel) : FString(TEXT("—"))},
		{BS_TR("Éliminations"), BSMenuFormat::GroupDigits(Profile.Kills)}, {BS_TR("Dégâts infligés"), BSMenuFormat::GroupDigits(Profile.Damage)}};
	// Les deux records disent leur longueur : leurs cases sont plus larges
	const auto Wide = [](int32 I) { return I == 1 || I == 2 ? 1.5f : 1.f; };
	const float Share = W / (static_cast<float>(Tiles.Num()) + 1.f);
	float CX = X - Share;
	for (int32 I = 0; I < Tiles.Num(); ++I)
	{
		const float Cell = Share * Wide(I);
		CX += Share * (I == 0 ? 1.f : Wide(I - 1));
		const float CY = R.Y + Down(338.f, 40.f);
		C.TextFit(CX, CY, Cell - 24.f, Tiles[I].Value, BSMenuDraw::Number(32.f), 22.f);
		C.TextFit(CX, CY + Down(28.f, 12.f), Cell - 16.f, Tiles[I].Label, BSMenuDraw::Body(20.f, Dim), 18.f);
	}
	// Tableau par héros : chiffres alignés à droite sous leur titre
	BSMenuDraw::Section(C, X, R.Y + Down(424.f, 56.f), W, BS_TR("Par héros"));
	if (Profile.Heroes.Num() == 0)
	{
		C.Text(X, R.Y + Down(478.f, 60.f), BS_TR("Joue une partie pour remplir ce tableau."), BSMenuDraw::Body(20.f, Dim));
		return;
	}
	const TCHAR* const Heads[] = {BS_N("Parties"), BS_N("Victoires"), BS_N("Taux"), BS_N("Record en complète"), BS_N("Record en courte"), BS_N("Niveau max")};
	const float Ends[] = {W * 0.39f, W * 0.49f, W * 0.565f, W * 0.73f, W * 0.88f, W};
	// Colonne vide pour tout le monde (parties d'avant la mesure du niveau) : elle ne se montre pas
	int32 Columns = 5;
	for (const FBSMenuHeroRecord& One : Profile.Heroes) { Columns = One.BestLevel > 0 ? 6 : Columns; }
	for (int32 K = 0; K < Columns; ++K) { C.Text(X + Ends[K], R.Y + Down(460.f, 60.f), BSLangue::Tr(FString(Heads[K])), BSMenuDraw::Body(18.f, Dim).Aligned(EBSMenuAlign::Right)); }
	for (int32 I = 0; I < Profile.Heroes.Num(); ++I)
	{
		const FBSMenuHeroRecord& H = Profile.Heroes[I];
		const float Y = R.Y + BSMenuRecordsDetail::HeroTop() + BSMenuRecordsDetail::HeroH * static_cast<float>(I);
		BSMenuDraw::Groove(C, X, Y, W);
		C.TextFit(X, Y + 34.f, W * 0.31f, H.Name, BSMenuDraw::Title(26.f), 20.f);
		const FString Values[] = {BSMenuFormat::GroupDigits(H.Games), BSMenuFormat::GroupDigits(H.Victories), Rate(H.Victories, H.Games), BSMenuFormat::RecordTime(H.BestTime, H.BestPace),
			BSMenuFormat::RecordTime(H.ShortTime, H.ShortPace),
			H.BestLevel > 0 ? FString::FromInt(H.BestLevel) : FString(TEXT("—"))};
		for (int32 K = 0; K < Columns; ++K) { C.Text(X + Ends[K], Y + 33.f, Values[K], BSMenuDraw::Number(22.f).Aligned(EBSMenuAlign::Right)); }
	}
}

// ------------------------------------------------------------------------------------------------ Guide

void FBSMenuGuide::Rebuild()
{
	const FBSMenuRect R = BSMenuHubDetail::Shell(Width);
	FBSMenuItem Go;
	Go.Id = TEXT("workshop");
	Go.Label = (bTraining ? BS_TR("Arrêter l’entraînement") : BS_TR("S’entraîner sur le mannequin"));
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
	PaintShell(C, R, K, T(TEXT("hub.guide_title_default")) + FString(TEXT("  ·  ")) + H->Name, EBSMatter::Wood);
	const float X = R.X + 56.f;
	const float W = R.W - 112.f;
	const float RowH = FMath::Min(680.f / static_cast<float>(FMath::Max(H->Combos.Num(), 1)), 122.f);
	for (int32 I = 0; I < H->Combos.Num(); ++I)
	{
		const FBSMenuCombo& Combo = H->Combos[I];
		const float Y = R.Y + 124.f + RowH * static_cast<float>(I);
		if (I > 0)
		{
			BSMenuDraw::Groove(C, X, Y, W);
		}
		const float Mid = X + W * 0.55f;
		C.TextFit(X, Y + 42.f, W * 0.46f, Combo.Name, BSMenuDraw::Title(30.f), 24.f);
		const int32 Slot = Env.bPad ? 1 : 0;
		BSMenuDraw::Keyed(C, X, Y + 75.f, W * 0.53f, BSMenuDraw::WithKeys(BSLangue::Tr(Combo.Input), Env.AttackKey[Slot], Env.JumpKey[Slot]), BSMenuDraw::Strong(20.f, SteelLight), 24.f, 1);
		C.Paragraph(Mid, Y + 40.f, X + W - Mid, Combo.Effect, BSMenuDraw::Body(20.f), 27.f, FMath::Max(FMath::FloorToInt((RowH - 24.f) / 27.f), 1));
	}
	DrawItems(C);
}
