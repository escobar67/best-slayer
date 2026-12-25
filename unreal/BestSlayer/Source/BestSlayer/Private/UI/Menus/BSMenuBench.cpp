#include "UI/Menus/BSMenuBench.h"

#include "UI/Menus/BSMenuDraw.h"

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
		if (D.Id == Difficulty && D.Lives <= 0) { return FString(TEXT("Déjà le cas en ")) + D.Label + FString(TEXT(" : rien à retirer, rien à gagner.")); }
	}
	return FString();
}

FString FBSMenuBench::Tally() const
{
	const int32 Stamps = Kept();
	return Stamps > 0 ? FString::FromInt(Stamps) + FString(Stamps > 1 ? TEXT(" poinçons en jeu") : TEXT(" poinçon en jeu")) : FString(TEXT("Sans épreuve"));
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
	for (const FBSMenuHearthPiece& P : Hearth.Bench) { if (Next == nullptr && !P.bOwned) { Next = &P; } }
	bReached = Next != nullptr && Stamps >= Next->Stamps;
	if (Next == nullptr) { return FString(TEXT("Le Banc n'a plus rien à te donner. Reste l'orgueil.")); }
	if (bReached) { return FString(TEXT("Gagne ainsi et tu ouvres : ")) + Next->Name; }
	if (bShort) { return FString::FromInt(Next->Stamps) + FString(TEXT(" poinçons, en partie complète : ")) + Next->Name; }
	return FString(TEXT("À ")) + FString::FromInt(Next->Stamps) + FString(Next->Stamps > 1 ? TEXT(" poinçons : ") : TEXT(" poinçon : ")) + Next->Name;
}

void FBSMenuBench::Build(TArray<FBSMenuItem>& Out, float X, float W) const
{
	for (int32 I = 0; I < Catalog.Trials.Num(); ++I)
	{
		FBSMenuItem It;
		It.Id = FString(TEXT("trial:")) + Catalog.Trials[I].Id;
		It.Label = Catalog.Trials[I].Label;
		It.Kind = EBSMenuItemKind::Custom;
		It.Rect = {X, 252.f + 82.f * static_cast<float>(I), W, 74.f};
		It.bOn = Taken.Contains(Catalog.Trials[I].Id);
		It.Note = bReadOnly ? FString() : WhyIdle(Catalog.Trials[I]);
		It.bEnabled = !bReadOnly && It.Note.IsEmpty();
		Out.Add(It);
	}
	FBSMenuItem Done;
	Done.Id = TEXT("bench.done");
	Done.Label = bReadOnly ? TEXT("Retour à l'équipe") : TEXT("Garder ces épreuves");
	Done.Kind = EBSMenuItemKind::Primary;
	Done.Rect = {X, 948.f, W, 68.f};
	Out.Add(Done);
}

void FBSMenuBench::Paint(IBSMenuCanvas& C, const FBSMenuPage& Page, float Time) const
{
	using namespace BSMenuTint;
	const FBSMenuItem* Done = Page.Find(TEXT("bench.done"));
	if (Done == nullptr) { return; }
	const float X = Done->Rect.X;
	const float W = Done->Rect.W;
	const int32 Stamps = Kept();
	const bool bShort = Count() > Stamps;
	C.Text(X, 118.f, FString(TEXT("Le Banc d'épreuve")), BSMenuDraw::Title(52.f));
	C.Text(X + W, 122.f, FString::FromInt(Stamps), BSMenuDraw::Number(64.f, Stamps > 0 ? SteelLight : Dim).Aligned(EBSMenuAlign::Right));
	C.Text(X + W, 152.f, FString(Stamps > 1 ? TEXT("poinçons") : TEXT("poinçon")), BSMenuDraw::Body(19.f, Dim).Aligned(EBSMenuAlign::Right));
	const TCHAR* const Rule = !bTeam ? TEXT("Coche ce que tu acceptes de subir. Tout se cumule.")
		: bReadOnly ? TEXT("L'hôte choisit. Gagne, et ces poinçons sont pour toi aussi.") : TEXT("Coche ce que l'équipe va subir. Chacun gagne les poinçons.");
	C.TextFit(X, 162.f, W - 120.f, bShort ? FString(TEXT("Partie courte : ")) + FString::FromInt(Stamps) + FString(TEXT(" poinçons comptent, pas plus.")) : FString(Rule),
		BSMenuDraw::Body(21.f, bShort ? GoldLight : Soft), 18.f);
	bool bReached = false;
	const FString Say = Aim(bReached);
	C.TextFit(X, 212.f, W, Say, BSMenuDraw::Strong(21.f, bReached ? GoldLight : Dim));
	for (int32 I = 0; I < Page.Items.Num(); ++I)
	{
		const FBSMenuItem& It = Page.Items[I];
		if (It.Kind != EBSMenuItemKind::Custom || !Catalog.Trials.IsValidIndex(I)) { BSMenuDraw::Item(C, It, false, Time); continue; }
		const FBSMenuTrial& Trial = Catalog.Trials[I];
		const FString Idle = WhyIdle(Trial);
		const bool bDull = !Idle.IsEmpty() || (bReadOnly && !It.bOn);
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
		if (ArtW > 0.f) { C.Image(Art, {R.Right() - R.H - 2.f, R.Y + 2.f, R.H - 4.f, R.H - 4.f}, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{1.f, 1.f, 1.f, bDull ? 0.45f : 1.f}); }
		C.TextFit(R.X + 84.f, R.Y + 33.f, R.W - 104.f - ArtW, Trial.Label, BSMenuDraw::Strong(22.f, bDull ? Dim : (It.bOn || It.Glow > 0.5f ? Ink : Soft)));
		const FString& Text = bTeam && !Trial.TeamText.IsEmpty() ? Trial.TeamText : Trial.Text;
		C.TextFit(R.X + 84.f, R.Y + 59.f, R.W - 104.f - ArtW, Idle.IsEmpty() ? Text : Idle, BSMenuDraw::Body(19.f, It.bOn ? Soft : Dim), 18.f);
	}
}
