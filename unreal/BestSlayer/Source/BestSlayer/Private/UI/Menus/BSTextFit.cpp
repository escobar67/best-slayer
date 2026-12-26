#include "UI/Menus/BSTextFit.h"
#include "UI/BSComfort.h"

namespace BSTextFitDetail
{
	constexpr float Step = 0.05f;
	/** Hauteur des lettres au-dessus et au-dessous de la ligne de base, en part de la taille. */
	constexpr float Above = 0.7f;
	constexpr float Below = 0.22f;
	/** Jour laissé entre deux lignes d'un paragraphe agrandi. */
	constexpr float TightLeading = 1.24f;
	/** En dessous, un texte s'éteint ou s'allume : il ne gêne personne. */
	constexpr float Ghost = 0.12f;

	bool Touch(const FBSMenuRect& A, const FBSMenuRect& B, float Air)
	{
		return A.X < B.Right() + Air && B.X < A.Right() + Air && A.Y < B.Bottom() + Air && B.Y < A.Bottom() + Air;
	}

	bool Inside(const FBSMenuRect& In, const FBSMenuRect& Out, float Slack)
	{
		return In.X >= Out.X - Slack && In.Right() <= Out.Right() + Slack && In.Y >= Out.Y - Slack && In.Bottom() <= Out.Bottom() + Slack;
	}

	FBSMenuRect Bounds(const TArray<FBSMenuPoint>& Points, float Margin)
	{
		if (Points.Num() == 0) { return FBSMenuRect{}; }
		float X0 = Points[0].X, X1 = X0, Y0 = Points[0].Y, Y1 = Y0;
		for (const FBSMenuPoint& P : Points)
		{
			X0 = FMath::Min(X0, P.X);
			X1 = FMath::Max(X1, P.X);
			Y0 = FMath::Min(Y0, P.Y);
			Y1 = FMath::Max(Y1, P.Y);
		}
		return FBSMenuRect{X0, Y0, X1 - X0, Y1 - Y0}.Grow(Margin);
	}
}

FBSTextFit::FBSTextFit(IBSMenuCanvas& InInner, float InTextScale, bool bInContrast, float InSpread)
	: Inner(InInner), TextScale(InTextScale), bContrast(bInContrast), Spread(InSpread)
{
}

float FBSTextFit::Factor(float Px, float Share) const
{
	return Px <= 0.f ? 1.f : 1.f + (BSComfort::Grown(Px, TextScale) / Px - 1.f) * Share;
}

float FBSTextFit::TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const
{
	return Inner.TextWidth(Text, Style) * (bExactText || bPending ? 1.f : Factor(Style.Px, Spread));
}

float FBSTextFit::LeadingAt(const FLine& L, float K)
{
	return FMath::Max(L.Leading, L.Style.Px * K * BSTextFitDetail::TightLeading);
}

void FBSTextFit::Lay(FLine& L, float K) const
{
	L.K = K;
	if (L.MaxLines > 0)
	{
		// Une lettre deux fois plus grande dans la même largeur, c'est une largeur deux fois plus petite : une seule mesure
		L.Rows = Inner.Wrap(L.Text, L.Style, L.MaxWidth / K);
	}
}

FBSMenuRect FBSTextFit::BoxOf(const FLine& L, float K) const
{
	const float Px = L.Style.Px * K * L.Scale;
	float W = L.BaseWidth * K * L.Scale;
	float H = Px * (BSTextFitDetail::Above + BSTextFitDetail::Below);
	if (L.MaxLines > 0)
	{
		W = 0.f;
		for (const FString& Row : L.Rows) { W = FMath::Max(W, Inner.TextWidth(Row, L.Style) * K); }
		H += LeadingAt(L, K) * static_cast<float>(FMath::Max(FMath::Min(L.Rows.Num(), L.MaxLines) - 1, 0));
	}
	const float Share = L.Style.Align == EBSMenuAlign::Center ? 0.5f : (L.Style.Align == EBSMenuAlign::Right ? 1.f : 0.f);
	return FBSMenuRect{L.X - W * Share, L.Y - Px * BSTextFitDetail::Above, W, H};
}

float FBSTextFit::Paragraph(float X, float BaselineY, float MaxWidth, const FString& Text, const FBSMenuTextStyle& Style, float Leading, int32 MaxLines)
{
	if (Text.IsEmpty()) { return BaselineY; }
	FLine L;
	L.Text = Text;
	L.Style = Style;
	L.MaxWidth = MaxWidth;
	L.Leading = Leading;
	L.MaxLines = FMath::Max(MaxLines, 1);
	// Jamais plus de lignes que permis : mieux vaut des lettres un peu moins grandes qu'une phrase coupée
	const float Wanted = Factor(Style.Px, 1.f);
	Lay(L, 1.f);
	const int32 Allowed = FMath::Max(L.Rows.Num(), L.MaxLines);
	float Most = Wanted;
	for (Lay(L, Most); Most > 1.f && L.Rows.Num() > Allowed; Lay(L, Most)) { Most = FMath::Max(Most - BSTextFitDetail::Step, 1.f); }
	L.Most = Most;
	const float Laid = 1.f + (Most - 1.f) * Spread;
	Lay(L, Laid);
	const float Next = BaselineY + LeadingAt(L, Laid) * static_cast<float>(FMath::Min(L.Rows.Num(), L.MaxLines));
	L.K = Most;
	Pending = L;
	bPending = true;
	IBSMenuCanvas::Text(X, BaselineY, Text, Style);
	bPending = false;
	return Next;
}

void FBSTextFit::TextFit(float X, float BaselineY, float MaxWidth, const FString& Text, const FBSMenuTextStyle& Style, float MinPx)
{
	const float W = Inner.TextWidth(Text, Style);
	const float Wanted = Factor(Style.Px, 1.f);
	if (W > MaxWidth || W <= 0.f)
	{
		// Trop long dès l'origine : la règle de toujours (plus petit, puis « … »), sans agrandir
		bPending = true;
		Pending = FLine();
		IBSMenuCanvas::TextFit(X, BaselineY, MaxWidth, Text, Style, MinPx);
		bPending = false;
		return;
	}
	Pending = FLine();
	Pending.MaxWidth = MaxWidth;
	Pending.Most = FMath::Clamp(MaxWidth / W, 1.f, Wanted);
	bPending = true;
	IBSMenuCanvas::Text(X, BaselineY, Text, Style);
	bPending = false;
}

void FBSTextFit::DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float Scale)
{
	FLine L = bPending ? Pending : FLine();
	L.Text = Text;
	L.Style = Style;
	L.X = X;
	L.Y = BaselineY;
	L.Scale = Scale;
	L.BaseWidth = L.MaxLines > 0 ? 0.f : Inner.TextWidth(Text, Style);
	if (!bPending) { L.Most = bExactText ? 1.f : Factor(Style.Px, 1.f); }
	L.K = L.Most;
	FCommand C;
	C.Kind = EKind::Text;
	C.Text = Lines.Num();
	Lines.Add(L);
	Commands.Add(C);
}

void FBSTextFit::DrawBox(const FBSMenuRect& R, const FBSMenuColor& C)
{
	FCommand D;
	D.R = R;
	D.Color = C;
	// Contraste : les plaques sombres sous les textes s'épaississent
	if (bContrast && C.R + C.G + C.B < 0.6f && C.A > 0.25f) { D.Color.A = 1.f - (1.f - C.A) * 0.4f; }
	Commands.Add(D);
}

void FBSTextFit::DrawGradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops)
{
	FCommand D;
	D.Kind = EKind::Gradient;
	D.R = R;
	D.bAlongX = bAlongX;
	D.Stops = Stops;
	for (const FBSMenuStop& S : Stops) { D.Color.A = FMath::Min(D.Color.A, S.Color.A); }
	Commands.Add(D);
}

void FBSTextFit::DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint)
{
	FCommand D;
	D.Kind = EKind::Image;
	D.R = R;
	D.Uv = Uv;
	D.Color = Tint;
	D.Name = Path;
	Commands.Add(D);
}

void FBSTextFit::DrawGlow(const FBSMenuRect& R, float InSpread, const FBSMenuColor& C)
{
	FCommand D;
	D.Kind = EKind::Glow;
	D.R = R;
	D.Color = C;
	D.Amount = InSpread;
	Commands.Add(D);
}

void FBSTextFit::DrawPoly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C)
{
	FCommand D;
	D.Kind = EKind::Poly;
	D.R = BSTextFitDetail::Bounds(Points, 0.f);
	D.Color = C;
	D.Points = Points;
	Commands.Add(D);
}

void FBSTextFit::DrawStroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C)
{
	FCommand D;
	D.Kind = EKind::Stroke;
	D.R = BSTextFitDetail::Bounds(Points, T * 0.5f);
	D.Color = C;
	D.Points = Points;
	D.Amount = T;
	Commands.Add(D);
}

void FBSTextFit::DrawMesh(const FBSMenuMeshRef& M, const FBSMenuPlace& At, float Alpha)
{
	FCommand D;
	D.Kind = EKind::Mesh;
	const FBSMenuRect Own = BSTextFitDetail::Bounds(M->Points, 0.f);
	D.R = FBSMenuRect{At.X + Own.X * At.K, At.Y + Own.Y * At.K, Own.W * At.K, Own.H * At.K};
	D.Color.A = Alpha;
	D.Shape = M;
	D.Place = At;
	Commands.Add(D);
}

int32 FBSTextFit::Solve()
{
	using namespace BSTextFitDetail;
	Wrong.Reset();
	const FBSMenuRect Screen{0.f, 0.f, Width(), Height};
	TArray<int32> At;
	for (int32 I = 0; I < Commands.Num(); ++I)
	{
		if (Commands[I].Text >= 0) { At.Add(I); }
	}
	TArray<FBSMenuRect> Base;
	TArray<FBSMenuRect> Now;
	for (FLine& L : Lines)
	{
		Lay(L, 1.f);
		Base.Add(BoxOf(L, 1.f));
		Lay(L, L.Most);
		Now.Add(BoxOf(L, L.Most));
	}
	// Une matière est posée en plusieurs morceaux (coins, bords, milieu) : pour les textes, c'est une seule plaque
	TArray<FBSMenuRect> Shapes;
	for (int32 I = 0; I < Commands.Num();)
	{
		FBSMenuRect Whole = Commands[I].R;
		int32 End = I + 1;
		if (Commands[I].Kind == EKind::Image && Commands[I].Name.Contains(TEXT("/Data/matieres/")))
		{
			for (; End < Commands.Num() && Commands[End].Kind == EKind::Image && Commands[End].Name == Commands[I].Name && Touch(Commands[End].R, Whole, 1.f); ++End)
			{
				const FBSMenuRect& Piece = Commands[End].R;
				const float X0 = FMath::Min(Whole.X, Piece.X);
				const float Y0 = FMath::Min(Whole.Y, Piece.Y);
				Whole = FBSMenuRect{X0, Y0, FMath::Max(Whole.Right(), Piece.Right()) - X0, FMath::Max(Whole.Bottom(), Piece.Bottom()) - Y0};
			}
		}
		for (; I < End; ++I) { Shapes.Add(Whole); }
	}
	const auto Quiet = [this](const FLine& L) { return L.bCovered || L.Style.Color.A < Ghost; };
	// 1. Chaque texte contre les formes : rester dans son cadre, ne rien toucher de nouveau
	for (int32 I = 0; I < Lines.Num(); ++I)
	{
		FLine& L = Lines[I];
		const FBSMenuRect Home = Base[I];
		FBSMenuRect Frame = Screen;
		TArray<FBSMenuRect> Walls;
		bool bAstride = false;
		for (int32 J = 0; J < Commands.Num(); ++J)
		{
			const FCommand& C = Commands[J];
			const FBSMenuRect& Form = Shapes[J];
			if (C.Text >= 0 || C.Kind == EKind::Glow) { continue; }
			const bool bPlate = C.Kind == EKind::Box || C.Kind == EKind::Gradient || C.Kind == EKind::Image;
			if (J > At[I])
			{
				// Une fenêtre opaque posée par-dessus : ce texte est au second plan
				if (C.Kind == EKind::Box && C.Color.A > 0.6f && Inside(Home, Form, 0.f)) { L.bCovered = true; break; }
			}
			else if (bPlate && Form.H >= Home.H * 0.9f && Form.H >= 20.f && Inside(Home, Form, 1.f))
			{
				if (Form.W * Form.H < Frame.W * Frame.H) { Frame = Form; }
				continue;
			}
			// À cheval sur le bord d'une plaque : la mise en page a poussé ce texte dehors
			bAstride = bAstride || (J < At[I] && bPlate && C.Color.A >= 0.1f && Form.H >= 20.f && Form.W >= 40.f && Touch(Home, Form, -2.f));
			if (C.Color.A < 0.1f || Touch(Home, Form, 0.f)) { continue; }
			// Un mot agrandi garde 8 px avec son voisin de gauche ou de droite (curseur, icône), s'il les avait
			const FBSMenuRect Wide{Form.X - 8.f, Form.Y, Form.W + 16.f, Form.H};
			const FBSMenuRect& Wall = Touch(Home, Wide, 0.f) ? Form : Wide;
			if (Touch(Now[I], Wall, 0.f)) { Walls.Add(Wall); }
		}
		if (Quiet(L)) { continue; }
		const bool bHomeInside = Inside(Home, Frame, 1.f);
		// L'air de chaque côté fait partie du dessin : un texte agrandi ne colle pas au bord de sa plaque
		const float Air = FMath::Clamp(FMath::Min(Home.X - Frame.X, Frame.Right() - Home.Right()) * 0.5f, 0.f, 12.f);
		Frame.X += Air;
		Frame.W -= 2.f * Air;
		for (;;)
		{
			bool bBad = bHomeInside && !Inside(Now[I], Frame, 1.f);
			for (const FBSMenuRect& Wall : Walls) { bBad = bBad || Touch(Now[I], Wall, 0.f); }
			if (!bBad || L.K <= 1.f) { break; }
			Lay(L, FMath::Max(L.K - Step, 1.f));
			Now[I] = BoxOf(L, L.K);
		}
		if (!Inside(Now[I], Screen, 2.f) || bAstride) { Wrong.Add(L.Text); }
	}
	// Deux textes d'une même ligne gardent une espace entre eux, s'ils l'avaient : « Maîtrise » et « Rang 3 » ne se collent pas
	const auto Near = [this, &Base, &Now](int32 I, int32 J)
	{
		if (FMath::Abs(Lines[I].Y - Lines[J].Y) > 12.f) { return Touch(Now[I], Now[J], 0.f); }
		const float Home = FMath::Max(Base[I].X - Base[J].Right(), Base[J].X - Base[I].Right());
		const float Word = FMath::Clamp(FMath::Min(Home, 0.45f * FMath::Min(Lines[I].Style.Px * Lines[I].K, Lines[J].Style.Px * Lines[J].K)), 0.f, 18.f);
		const FBSMenuRect Wide{Now[J].X - Word, Now[J].Y, Now[J].W + 2.f * Word, Now[J].H};
		return Touch(Now[I], Wide, 0.f);
	};
	// 2. Les textes entre eux : le plus agrandi des deux cède
	for (int32 I = 0; I < Lines.Num(); ++I)
	{
		if (Quiet(Lines[I])) { continue; }
		for (int32 J = I + 1; J < Lines.Num(); ++J)
		{
			if (Quiet(Lines[J]) || !Near(I, J)) { continue; }
			while (Near(I, J) && (Lines[I].K > 1.f || Lines[J].K > 1.f))
			{
				const int32 Yield = Lines[I].K >= Lines[J].K ? I : J;
				Lay(Lines[Yield], FMath::Max(Lines[Yield].K - Step, 1.f));
				Now[Yield] = BoxOf(Lines[Yield], Lines[Yield].K);
			}
			if (Touch(Now[I], Now[J], -1.f)) { Wrong.Add(Lines[I].Text + FString(TEXT(" / ")) + Lines[J].Text); }
		}
	}
	// 3. Une même colonne ou une même rangée garde une même taille : la plus petite retenue
	const auto Figure = [](const FLine& L) { return L.MaxLines <= 0 && !L.Text.IsEmpty() && (*L.Text)[0] >= '0' && (*L.Text)[0] <= '9'; };
	for (bool bMoved = true; bMoved;)
	{
		bMoved = false;
		for (int32 I = 0; I < Lines.Num(); ++I)
		{
			if (Quiet(Lines[I]) || Lines[I].Most <= 1.f) { continue; }
			for (int32 J = 0; J < Lines.Num(); ++J)
			{
				const FLine& A = Lines[I];
				const FLine& B = Lines[J];
				// Un tableau de chiffres : toutes ses cases à la même taille, la meilleure valeur en gras comprise
				const bool bFigures = I != J && !Quiet(B) && Figure(A) && Figure(B) && FMath::Abs(A.Style.Px - B.Style.Px) < 0.1f
					&& A.Style.Align == EBSMenuAlign::Right && B.Style.Align == EBSMenuAlign::Right && (FMath::Abs(A.X - B.X) < 2.f || FMath::Abs(A.Y - B.Y) < 1.f);
				const bool bKin = I != J && !Quiet(B) && A.Style.Font == B.Style.Font && FMath::Abs(A.Style.Px - B.Style.Px) < 0.1f
					&& A.Style.Align == B.Style.Align && (FMath::Abs(A.X - B.X) < 2.f || (A.Style.Align != EBSMenuAlign::Right && FMath::Abs(A.Y - B.Y) < 1.f));
				if ((bKin || bFigures) && B.K < A.K - 0.001f && A.K > 1.f)
				{
					Lay(Lines[I], FMath::Max(B.K, 1.f));
					bMoved = true;
				}
			}
		}
	}
	return Wrong.Num();
}

void FBSTextFit::Replay()
{
	for (const FCommand& C : Commands)
	{
		switch (C.Kind)
		{
		case EKind::Box: Inner.Box(C.R, C.Color); break;
		case EKind::Gradient: Inner.Gradient(C.R, C.bAlongX, C.Stops); break;
		case EKind::Image: Inner.Image(C.Name, C.R, C.Uv, C.Color); break;
		case EKind::Glow: Inner.Glow(C.R, C.Amount, C.Color); break;
		case EKind::Poly: Inner.Poly(C.Points, C.Color); break;
		case EKind::Stroke: Inner.Stroke(C.Points, C.Amount, C.Color); break;
		case EKind::Mesh: Inner.Mesh(C.Shape, C.Place, C.Color.A); break;
		case EKind::Text:
		{
			const FLine& L = Lines[C.Text];
			FBSMenuTextStyle Style = L.Style.At(L.Style.Px * L.K);
			if (bContrast)
			{
				// Les gris montent vers l'ivoire, sans perdre leur teinte (un prix refusé reste rouge)
				const auto Lift = [](float V) { return V + (1.f - V) * 0.45f; };
				Style.Color = FBSMenuColor{Lift(Style.Color.R), Lift(Style.Color.G), Lift(Style.Color.B), FMath::Min(Style.Color.A * 1.3f, 1.f)};
				Style.Shadow = FMath::Max(Style.Shadow * 1.6f, 3.f);
			}
			if (L.MaxLines <= 0)
			{
				Inner.Text(L.X, L.Y, L.Text, Style, L.Scale);
				break;
			}
			const float Lead = LeadingAt(L, L.K);
			for (int32 I = 0; I < L.Rows.Num() && I < L.MaxLines; ++I)
			{
				const bool bCut = I == L.MaxLines - 1 && L.Rows.Num() > L.MaxLines;
				Inner.Text(L.X, L.Y + Lead * static_cast<float>(I), bCut ? L.Rows[I] + FString(TEXT(" …")) : L.Rows[I], Style);
			}
			break;
		}
		}
	}
}

float FBSTextFit::SmallestPx() const
{
	float Out = 0.f;
	for (const FLine& L : Lines)
	{
		const float Px = L.Style.Px * L.K;
		if (!L.bCovered && L.Style.Color.A >= BSTextFitDetail::Ghost) { Out = Out <= 0.f ? Px : FMath::Min(Out, Px); }
	}
	return Out;
}

float FBSTextFit::MeanGrowth() const
{
	float Sum = 0.f;
	int32 N = 0;
	for (const FLine& L : Lines)
	{
		if (L.bCovered || L.Style.Px > 28.f || L.Most <= 1.f) { continue; }
		Sum += L.K;
		++N;
	}
	return N > 0 ? Sum / static_cast<float>(N) : 1.f;
}
