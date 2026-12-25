#include "UI/Menus/BSMenuCanvas.h"
#include "Core/BSLangue.h"

void IBSMenuCanvas::Box(const FBSMenuRect& R, const FBSMenuColor& C)
{
	const FBSMenuColor Faded = C.Fade(CurrentAlpha);
	if (R.W > 0.f && R.H > 0.f && Faded.A > 0.002f)
	{
		DrawBox(Shifted(R), Faded);
	}
}

void IBSMenuCanvas::Frame(const FBSMenuRect& R, float T, const FBSMenuColor& C)
{
	Box(FBSMenuRect{R.X, R.Y, R.W, T}, C);
	Box(FBSMenuRect{R.X, R.Bottom() - T, R.W, T}, C);
	Box(FBSMenuRect{R.X, R.Y + T, T, R.H - 2.f * T}, C);
	Box(FBSMenuRect{R.Right() - T, R.Y + T, T, R.H - 2.f * T}, C);
}

void IBSMenuCanvas::Gradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops)
{
	if (R.W <= 0.f || R.H <= 0.f || Stops.Num() < 2 || CurrentAlpha <= 0.002f)
	{
		return;
	}
	TArray<FBSMenuStop> Faded;
	for (const FBSMenuStop& S : Stops)
	{
		Faded.Add(FBSMenuStop{S.At, S.Color.Fade(CurrentAlpha)});
	}
	DrawGradient(Shifted(R), bAlongX, Faded);
}

void IBSMenuCanvas::Image(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint)
{
	const FBSMenuColor Faded = Tint.Fade(CurrentAlpha);
	if (R.W > 0.f && R.H > 0.f && Faded.A > 0.002f && !Path.IsEmpty())
	{
		DrawImage(Path, Shifted(R), Uv, Faded);
	}
}

void IBSMenuCanvas::ImageCover(const FString& Path, const FBSMenuRect& R, const FBSMenuPoint& Focus, const FBSMenuColor& Tint)
{
	const FBSMenuPoint Size = ImageSize(Path);
	if (Size.X <= 0.f || Size.Y <= 0.f || R.W <= 0.f || R.H <= 0.f)
	{
		return;
	}
	const float K = FMath::Max(R.W / Size.X, R.H / Size.Y);
	const float U = FMath::Min(R.W / (Size.X * K), 1.f);
	const float V = FMath::Min(R.H / (Size.Y * K), 1.f);
	Image(Path, R, FBSMenuRect{(1.f - U) * FMath::Clamp(Focus.X, 0.f, 1.f), (1.f - V) * FMath::Clamp(Focus.Y, 0.f, 1.f), U, V}, Tint);
}

void IBSMenuCanvas::Text(float X, float BaselineY, const FString& InText, const FBSMenuTextStyle& Style, float Scale)
{
	const FBSMenuTextStyle Faded = Style.Tint(Style.Color.Fade(CurrentAlpha));
	if (!InText.IsEmpty() && Faded.Color.A > 0.002f && Style.Px > 0.f)
	{
		DrawTextLine(X + ShiftX, BaselineY + ShiftY, InText, Faded, Scale);
	}
}

void IBSMenuCanvas::Glow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C)
{
	const FBSMenuColor Faded = C.Fade(CurrentAlpha);
	if (Spread > 0.f && Faded.A > 0.002f)
	{
		DrawGlow(Shifted(R), Spread, Faded);
	}
}

TArray<FBSMenuPoint> IBSMenuCanvas::Shifted(const TArray<FBSMenuPoint>& Points) const
{
	TArray<FBSMenuPoint> Out;
	for (const FBSMenuPoint& P : Points)
	{
		Out.Add(FBSMenuPoint{P.X + ShiftX, P.Y + ShiftY});
	}
	return Out;
}

void IBSMenuCanvas::Poly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C)
{
	const FBSMenuColor Faded = C.Fade(CurrentAlpha);
	if (Points.Num() >= 3 && Faded.A > 0.002f)
	{
		DrawPoly(Shifted(Points), Faded);
	}
}

void IBSMenuCanvas::Stroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C)
{
	const FBSMenuColor Faded = C.Fade(CurrentAlpha);
	if (Points.Num() >= 2 && T > 0.f && Faded.A > 0.002f)
	{
		DrawStroke(Shifted(Points), T, Faded);
	}
}

void IBSMenuCanvas::Mesh(const FBSMenuMeshRef& M, const FBSMenuPlace& At, float Alpha)
{
	if (M != nullptr && M->Tris.Num() > 0 && Alpha * CurrentAlpha > 0.002f) { DrawMesh(M, FBSMenuPlace{At.K, At.X + ShiftX, At.Y + ShiftY}, Alpha * CurrentAlpha); }
}

void IBSMenuCanvas::DrawMesh(const FBSMenuMeshRef& M, const FBSMenuPlace& At, float Alpha)
{
	for (int32 I = 0; I + 2 < M->Tris.Num(); I += 3)
	{
		TArray<FBSMenuPoint> Points;
		FBSMenuColor Mean{0.f, 0.f, 0.f, 0.f};
		for (int32 K = 0; K < 3; ++K)
		{
			const int32 V = static_cast<int32>(M->Tris[I + K]);
			const FBSMenuPoint& P = M->Points[V];
			const FBSMenuColor& C = M->Colors[V];
			Points.Add(FBSMenuPoint{At.X + P.X * At.K, At.Y + P.Y * At.K});
			Mean = FBSMenuColor{Mean.R + C.R / 3.f, Mean.G + C.G / 3.f, Mean.B + C.B / 3.f, Mean.A + C.A * Alpha / 3.f};
		}
		if (Mean.A > 0.002f) { DrawPoly(Points, Mean); }
	}
}

void IBSMenuCanvas::Circle(const FBSMenuPoint& Center, float Radius, float T, const FBSMenuColor& C)
{
	constexpr int32 Sides = 48;
	const bool bRing = T > 0.f;
	TArray<FBSMenuPoint> Points;
	for (int32 I = 0; I < (bRing ? Sides + 1 : Sides); ++I)
	{
		const float A = 6.2831853f * static_cast<float>(I % Sides) / static_cast<float>(Sides);
		Points.Add(FBSMenuPoint{Center.X + Radius * FMath::Cos(A), Center.Y + Radius * FMath::Sin(A)});
	}
	if (bRing)
	{
		Stroke(Points, T, C);
	}
	else
	{
		Poly(Points, C);
	}
}

TArray<FString> IBSMenuCanvas::Wrap(const FString& InText, const FBSMenuTextStyle& Style, float MaxWidth) const
{
	TArray<FString> Lines;
	FString Line;
	const int32 N = InText.Len();
	const TCHAR* P = *InText;
	int32 Start = 0;
	for (int32 I = 0; I <= N; ++I)
	{
		const bool bEnd = I == N;
		const bool bBreak = !bEnd && P[I] == '\n';
		if (!bEnd && !bBreak && (P[I] != ' ' || BSLangue::IsGlue(InText, I)))
		{
			continue;
		}
		const FString Word = InText.Mid(Start, I - Start);
		Start = I + 1;
		if (!Word.IsEmpty())
		{
			const FString Tried = Line.IsEmpty() ? Word : Line + FString(TEXT(" ")) + Word;
			if (!Line.IsEmpty() && TextWidth(Tried, Style) > MaxWidth)
			{
				Lines.Add(Line);
				Line = Word;
			}
			else
			{
				Line = Tried;
			}
		}
		if (bBreak || (bEnd && !Line.IsEmpty()))
		{
			Lines.Add(Line);
			Line = FString();
		}
	}
	return Lines;
}

float IBSMenuCanvas::Paragraph(float X, float BaselineY, float MaxWidth, const FString& InText, const FBSMenuTextStyle& Style, float Leading, int32 MaxLines)
{
	const TArray<FString> Lines = Wrap(InText, Style, MaxWidth);
	float Y = BaselineY;
	for (int32 I = 0; I < Lines.Num() && I < MaxLines; ++I)
	{
		const bool bCut = I == MaxLines - 1 && Lines.Num() > MaxLines;
		Text(X, Y, bCut ? Lines[I] + FString(TEXT(" …")) : Lines[I], Style);
		Y += Leading;
	}
	return Y;
}

void IBSMenuCanvas::TextFit(float X, float BaselineY, float MaxWidth, const FString& InText, const FBSMenuTextStyle& Style, float MinPx)
{
	const float W = TextWidth(InText, Style);
	if (W <= MaxWidth || W <= 0.f)
	{
		Text(X, BaselineY, InText, Style);
		return;
	}
	const FBSMenuTextStyle Small = Style.At(FMath::Max(Style.Px * MaxWidth / W, FMath::Min(MinPx, Style.Px)));
	if (TextWidth(InText, Small) <= MaxWidth + 1.f)
	{
		Text(X, BaselineY, InText, Small);
		return;
	}
	// Trop long même au plancher : on garde les mots entiers qui tiennent
	const TArray<FString> Lines = Wrap(InText, Small, MaxWidth - TextWidth(FString(TEXT(" …")), Small));
	if (Lines.Num() == 1 && Lines[0] == InText)
	{
		// Un seul mot (un pseudo) ne se coupe pas : il rapetisse
		Text(X, BaselineY, InText, Style.At(Style.Px * MaxWidth / W));
	}
	else if (Lines.Num() > 0)
	{
		Text(X, BaselineY, Lines[0] + FString(TEXT(" …")), Small);
	}
}

FBSMenuLayer::FBSMenuLayer(IBSMenuCanvas& InCanvas, float Alpha, float Dx, float Dy)
	: Canvas(InCanvas), SavedAlpha(InCanvas.CurrentAlpha), SavedX(InCanvas.ShiftX), SavedY(InCanvas.ShiftY)
{
	Canvas.CurrentAlpha = SavedAlpha * FMath::Clamp(Alpha, 0.f, 1.f);
	Canvas.ShiftX = SavedX + Dx;
	Canvas.ShiftY = SavedY + Dy;
}

FBSMenuLayer::~FBSMenuLayer()
{
	Canvas.CurrentAlpha = SavedAlpha;
	Canvas.ShiftX = SavedX;
	Canvas.ShiftY = SavedY;
}
