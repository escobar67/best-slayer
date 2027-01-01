#include "UI/Menus/BSMenuBench.h"

#include "Core/BSLangue.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuBenchDetail
{
	/** La règle et ses huit plaques se tiennent ensemble : en 21:9 le tout reste au milieu de l'atelier. */
	float EdgeOf(float Width) { return FMath::Max(72.f, (Width - 1840.f) * 0.5f); }
	constexpr float PlateTop = 244.f;
	constexpr float PlateH = 146.f;
	constexpr float PlatePitch = 162.f;
	constexpr float Between = 20.f;
	/** Graduations de la règle : le total d'une partie complète. */
	constexpr int32 Marks = 12;

	/** La règle à gauche, les plaques à droite ; en 4:3 la règle se serre. */
	float GaugeW(float Width) { return Width < 1700.f ? 372.f : 500.f; }
	float PlatesX(float Width) { return EdgeOf(Width) + GaugeW(Width) + 36.f; }

	constexpr float SayAt = 96.f;
	constexpr float SayEnd = 46.f;
	constexpr float SayLead = 1.24f;

	/** Taille et hauteur communes des huit effets : agrandis comme le joueur l'a demandé, jusqu'où la plaque la plus bavarde le tient. */
	struct FSaid
	{
		float Px = 22.f;
		float Down = 0.f;
	};
	FSaid Measure(IBSMenuCanvas& C, float W, const TArray<FString>& All)
	{
		FSaid Out;
		const FBSMenuTextStyle Base = BSMenuDraw::Body(Out.Px);
		const float Asked = C.TextWidth(TEXT("poinçon"), Base);
		C.bExactText = true;
		Out.Px = Out.Px * Asked / FMath::Max(C.TextWidth(TEXT("poinçon"), Base), 1.f);
		int32 Most = 1;
		const auto Lines = [&C, &Base, &All, W](float Px)
		{
			int32 N = 1;
			for (const FString& Text : All) { N = FMath::Max(N, C.Wrap(Text, Base.At(Px), W).Num()); }
			return N;
		};
		for (Most = Lines(Out.Px); Out.Px > 18.f && static_cast<float>(Most) * Out.Px * SayLead > PlateH - 64.f; Most = Lines(Out.Px)) { Out.Px -= 0.5f; }
		C.bExactText = false;
		// Une seule ligne sous le nom : le tout descend au milieu de la plaque, partout pareil
		Out.Down = FMath::Max((PlateH - 62.f - static_cast<float>(Most) * Out.Px * SayLead) * 0.5f, 0.f);
		return Out;
	}

	void Says(IBSMenuCanvas& C, float X, float Top, float W, const FString& Text, const FBSMenuTextStyle& Style)
	{
		C.bExactText = true;
		// Ligne par ligne, à la taille mesurée : un paragraphe s'agrandirait encore de lui-même et toucherait le bas de la plaque
		float Y = Top + Style.Px * 0.95f;
		for (const FString& Row : C.Wrap(Text, Style, W))
		{
			C.Text(X, Y, Row, Style);
			Y += Style.Px * SayLead;
		}
		C.bExactText = false;
	}

	/** Contour d'une plaque aux coins abattus. */
	void Outline(IBSMenuCanvas& C, const FBSMenuRect& R, float T, const FBSMenuColor& Tint)
	{
		const float K = 20.f * R.H / 152.f;
		C.Stroke({{R.X + K, R.Y}, {R.Right() - K, R.Y}, {R.Right(), R.Y + K}, {R.Right(), R.Bottom() - K}, {R.Right() - K, R.Bottom()}, {R.X + K, R.Bottom()}, {R.X, R.Bottom() - K}, {R.X, R.Y + K}, {R.X + K, R.Y}}, T, Tint);
	}
}

int32 FBSMenuBench::Count() const
{
	int32 Sum = 0;
	for (const FBSMenuTrial& Trial : Catalog.Trials) { Sum += Taken.Contains(Trial.Id) && WhyIdle(Trial).IsEmpty() ? Trial.Stamps : 0; }
	return Sum;
}

int32 FBSMenuBench::Kept() const
{
	for (const FBSMenuChoice& M : Catalog.Modes)
	{
		if (M.Id == Mode && M.Waves > 0 && M.Waves < Hearth.ShortWave) { return FMath::Min(Count(), Hearth.ShortStamps); }
	}
	return Count();
}

FString FBSMenuBench::WhyIdle(const FBSMenuTrial& Trial) const
{
	if (!Trial.bNeedsLives) { return FString(); }
	for (const FBSMenuChoice& D : Catalog.Difficulties)
	{
		if (D.Id == Difficulty && D.Lives <= 0) { return BS_SAY("Déjà le cas en %s : rien à retirer, rien à gagner.", D.Label); }
	}
	return FString();
}

FString FBSMenuBench::Tally() const
{
	const int32 Stamps = Kept();
	return Stamps > 0 ? BS_COUNT(Stamps, "%d poinçon en jeu", "%d poinçons en jeu") : BS_TR("Sans épreuve");
}

FString FBSMenuBench::Names() const
{
	FString Out;
	for (const FBSMenuTrial& Trial : Catalog.Trials)
	{
		if (Taken.Contains(Trial.Id) && WhyIdle(Trial).IsEmpty()) { Out = Out.IsEmpty() ? Trial.Label : Out + FString(TEXT(", ")) + Trial.Label; }
	}
	return Out;
}

FString FBSMenuBench::Aim(bool& bReached) const
{
	const int32 Stamps = Kept();
	const bool bShort = Count() > Stamps;
	const FBSMenuHearthPiece* Next = nullptr;
	int32 Others = 0;
	for (const FBSMenuHearthPiece& P : Hearth.Bench)
	{
		// Une page se lit, elle ne se gagne pas : celle du Banc porte son nom, et la ligne semblait promettre le Banc lui-même
		if (P.bOwned || P.Kind == FString(TEXT("page"))) { continue; }
		if (Next != nullptr && P.Stamps > Stamps) { break; }
		Others += Next != nullptr ? 1 : 0; // gagner ouvre aussi toutes les marches d'avant : la plus haute est nommée
		Next = &P;
	}
	bReached = Next != nullptr && Stamps >= Next->Stamps;
	if (Next == nullptr) { return BS_TR("Le Banc n'a plus rien à te donner. Reste l'orgueil."); }
	const FString Prize = BSMenuHearth::KindName(Next->Kind) + FString(TEXT(" · ")) + Next->Name;
	if (bReached)
	{
		const FString All = Others == 0 ? Prize : BSLangue::Fill(BSLangue::Plural(Others, BS_TR("%s, et %d autre"), BS_TR("%s, et %d autres")), {Prize, FString::FromInt(Others)});
		return BS_SAY("Gagne ainsi et tu ouvres : %s", All);
	}
	if (bShort) { return BS_SAY("%d poinçons, en partie complète : %s", Next->Stamps, Prize); }
	return BSLangue::Fill(BSLangue::Plural(Next->Stamps, BS_TR("À %d poinçon : %s"), BS_TR("À %d poinçons : %s")), {FString::FromInt(Next->Stamps), Prize});
}

void FBSMenuBench::Build(TArray<FBSMenuItem>& Out, float Width) const
{
	using namespace BSMenuBenchDetail;
	const float X = PlatesX(Width);
	const float W = (Width - EdgeOf(Width) - X - Between) * 0.5f;
	for (int32 I = 0; I < Catalog.Trials.Num(); ++I)
	{
		FBSMenuItem It;
		It.Id = FString(TEXT("trial:")) + Catalog.Trials[I].Id;
		It.Label = Catalog.Trials[I].Label;
		It.Kind = EBSMenuItemKind::Custom;
		It.Rect = {X + (W + Between) * static_cast<float>(I % 2), PlateTop + PlatePitch * static_cast<float>(I / 2), W, PlateH};
		It.bOn = Taken.Contains(Catalog.Trials[I].Id);
		It.Note = bReadOnly ? FString() : WhyIdle(Catalog.Trials[I]);
		It.bEnabled = !bReadOnly && It.Note.IsEmpty();
		Out.Add(It);
	}
	FBSMenuItem Done;
	Done.Id = TEXT("bench.done");
	Done.Label = bReadOnly ? BS_TR("Retour à l'équipe") : BS_TR("Garder ces épreuves");
	Done.Kind = EBSMenuItemKind::Primary;
	Done.Rect = {X + W + Between, 916.f, W, 68.f}; // à droite, là où finit la lecture
	Out.Add(Done);
}

/** La règle d'acier : douze graduations, le gain écrit devant la sienne, et le curseur au nombre de poinçons en jeu. */
void FBSMenuBench::PaintGauge(IBSMenuCanvas& C, const FBSMenuRect& R) const
{
	using namespace BSMenuTint;
	using namespace BSMenuBenchDetail;
	BSMenuDraw::Matter(C, R, EBSMatter::Steel, 1.f);
	const int32 Now = FMath::Min(Kept(), Marks);
	const float Step = (R.H - 74.f) / static_cast<float>(Marks);
	const float Zero = R.Bottom() - 34.f;
	const float X = R.X + 22.f;
	const auto Y = [Zero, Step](int32 Mark) { return Zero - Step * static_cast<float>(Mark); };
	// Ce qui est déjà en jeu : la gorge de la règle se remplit de métal clair
	C.Box({X, Y(Marks), 6.f, Zero - Y(Marks)}, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
	C.Box({X, Y(Now), 6.f, Zero - Y(Now)}, SteelLight);
	for (int32 Mark = 0; Mark <= Marks; ++Mark)
	{
		const bool bIn = Mark <= Now;
		const float Long = Mark % 3 == 0 ? 26.f : 15.f;
		C.Box({X + 10.f, Y(Mark) - 1.f, Long, 2.f}, bIn ? SteelLight : FBSMenuColor{0.f, 0.f, 0.f, 0.7f});
		C.Box({X + 10.f, Y(Mark) + 1.f, Long, 1.f}, FBSMenuColor{0.8f, 0.9f, 1.f, 0.16f});
	}
	const float NumberX = X + 66.f;
	const float NameX = X + 84.f;
	for (const FBSMenuHearthPiece& P : Hearth.Bench)
	{
		if (P.Stamps < 1 || P.Stamps > Marks) { continue; }
		const bool bIn = P.Stamps <= Now;
		const float Base = Y(P.Stamps) + 8.f;
		C.Text(NumberX, Base, FString::FromInt(P.Stamps), BSMenuDraw::Number(22.f, bIn ? Ink : Soft).Aligned(EBSMenuAlign::Right));
		// Déjà à toi : éteint et coché ; à portée de ce choix : en or
		const FBSMenuColor Tone = P.bOwned ? Dim : (bIn ? GoldLight : Ink);
		C.TextFit(NameX, Base, R.Right() - 58.f - NameX, P.Name, BSMenuDraw::Strong(21.f, Tone), 18.f);
		const float Mid = Y(P.Stamps);
		if (P.bOwned) { C.Stroke({{R.Right() - 42.f, Mid}, {R.Right() - 35.f, Mid + 7.f}, {R.Right() - 22.f, Mid - 8.f}}, 3.f, SteelLight); }
		else { BSMenuHearth::PaintSign(C, P.Kind, {R.Right() - 32.f, Mid}, 21.f, bIn ? GoldLight : Soft); }
	}
	if (Now > 0) { C.Poly({{X + 6.f, Y(Now)}, {X - 12.f, Y(Now) - 11.f}, {X - 12.f, Y(Now) + 11.f}}, Ink); }
}

void FBSMenuBench::Paint(IBSMenuCanvas& C, const FBSMenuPage& Page, float Time) const
{
	using namespace BSMenuTint;
	using namespace BSMenuBenchDetail;
	const FBSMenuItem* Done = Page.Find(TEXT("bench.done"));
	if (Done == nullptr) { return; }
	const float Wide = C.Width();
	const float Edge = EdgeOf(Wide);
	const float X = PlatesX(Wide);
	const int32 Stamps = Kept();
	const bool bShort = Count() > Stamps;
	BSMenuDraw::Place(C, TEXT("banc.jpg"), 0.5f, 0.92f);
	C.Gradient({0.f, 0.f, Wide, 250.f}, false, {{0.f, InkGround.WithA(0.9f)}, {0.6f, InkGround.WithA(0.72f)}, {1.f, InkGround.WithA(0.f)}});
	C.Gradient({0.f, 860.f, Wide, 220.f}, false, {{0.f, InkGround.WithA(0.f)}, {0.6f, InkGround.WithA(0.8f)}, {1.f, InkGround.WithA(0.92f)}});
	C.Text(Edge, 112.f, BS_TR("Le Banc d'épreuve"), BSMenuDraw::Title(56.f));
	const FBSMenuTextStyle Big = BSMenuDraw::Number(64.f, Stamps > 0 ? Ink : Soft).Aligned(EBSMenuAlign::Right);
	const FString Total = FString::FromInt(Stamps);
	const FString Unit = BSLangue::Plural(Stamps, BS_TR("poinçon"), BS_TR("poinçons"));
	C.Text(Wide - Edge, 122.f, Unit, BSMenuDraw::Body(22.f, Soft).Aligned(EBSMenuAlign::Right));
	const float UnitW = C.TextWidth(Unit, BSMenuDraw::Body(22.f)) + 14.f;
	C.Text(Wide - Edge - UnitW, 122.f, Total, Big);
	const FString Rule = !bTeam ? BS_TR("Coche ce que tu acceptes de subir. Tout se cumule.")
		: bReadOnly ? BS_TR("L'hôte choisit. Gagne, et ces poinçons sont pour toi aussi.") : BS_TR("Coche ce que l'équipe va subir. Chacun gagne les poinçons.");
	C.TextFit(Edge, 156.f, Wide - 2.f * Edge - UnitW - 120.f, bShort ? BS_SAY("Partie courte : %d poinçons comptent, pas plus.", Stamps) : Rule,
		BSMenuDraw::Body(22.f, bShort ? GoldLight : Soft), 18.f);
	bool bReached = false;
	const FString Say = Aim(bReached);
	C.TextFit(X, 218.f, Wide - Edge - X, Say, BSMenuDraw::Strong(22.f, bReached ? GoldLight : Ink), 18.f);
	PaintGauge(C, {Edge, 192.f, GaugeW(Wide), Done->Rect.Bottom() - 192.f});
	const auto Told = [this](const FBSMenuTrial& Trial)
	{
		const FString Idle = WhyIdle(Trial);
		return !Idle.IsEmpty() ? Idle : (bTeam && !Trial.TeamText.IsEmpty() ? Trial.TeamText : Trial.Text);
	};
	TArray<FString> All;
	for (const FBSMenuTrial& Trial : Catalog.Trials) { All.Add(Told(Trial)); }
	const FSaid Shared = Measure(C, Done->Rect.W - SayAt - SayEnd, All);
	for (int32 I = 0; I < Page.Items.Num(); ++I)
	{
		const FBSMenuItem& It = Page.Items[I];
		if (It.Kind != EBSMenuItemKind::Custom || !Catalog.Trials.IsValidIndex(I)) { BSMenuDraw::Item(C, It, false, Time); continue; }
		const FBSMenuTrial& Trial = Catalog.Trials[I];
		const FString Idle = WhyIdle(Trial);
		const bool bDull = !Idle.IsEmpty() || (bReadOnly && !It.bOn);
		const FBSMenuRect& R = It.Rect;
		C.Glow({R.X + 8.f, R.Y + 10.f, R.W - 16.f, R.H - 12.f}, 16.f, FBSMenuColor{0.f, 0.f, 0.f, 0.65f});
		// Prise, la plaque sort de l'ombre et ses coups brillent ; sinon elle attend, plus sombre
		BSMenuDraw::ProofPlate(C, R, I, (bDull ? 0.44f : (It.bOn ? 1.f : 0.6f)) + (It.bOn ? 0.f : 0.16f * It.Glow) + 0.1f * It.Press);
		if (It.bOn) { Outline(C, R.Grow(-1.f), 2.f, SteelLight.WithA(0.55f)); }
		if (It.Glow > 0.01f) { Outline(C, R.Grow(4.f), 2.f, Ink.WithA(0.95f * It.Glow)); }
		const float PunchX = R.X + 52.f;
		for (int32 D = 0; D < Trial.Stamps; ++D)
		{
			const float Aside = Trial.Stamps > 1 ? 27.f * (D == 0 ? -1.f : 1.f) : 0.f;
			BSMenuDraw::Punch(C, {PunchX, R.Y + R.H * 0.5f + Aside}, 50.f, It.bOn ? 1.f : 0.f);
		}
		const float TextX = R.X + SayAt;
		const float Room = R.W - SayAt - SayEnd;
		C.TextFit(TextX, R.Y + 42.f + Shared.Down, Room, Trial.Label, BSMenuDraw::Title(29.f, bDull ? Soft : Ink), 22.f);
		Says(C, TextX, R.Y + 52.f + Shared.Down, Room, Told(Trial), BSMenuDraw::Body(Shared.Px, bDull ? Soft : Ink));
	}
}
