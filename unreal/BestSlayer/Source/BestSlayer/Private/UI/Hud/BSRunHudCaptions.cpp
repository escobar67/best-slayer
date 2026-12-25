#include "UI/Hud/BSRunHudCaptions.h"
#include "Core/BSLangue.h"

#include "UI/BSComfort.h"
#include "UI/Hud/BSRunHudBoard.h"
#include "UI/Menus/BSMenuDraw.h"

void FBSRunHudCaptions::Load(const FBSFlatJson& Hud)
{
	Words.Reset();
	LifeS = Hud.NumberOr(TEXT("sound_captions.life_s"), LifeS);
	FarCm = Hud.NumberOr(TEXT("sound_captions.far_m"), FarCm / 100.f) * 100.f;
	for (int32 I = 0; I < 64; ++I)
	{
		const FString Row = FString(TEXT("sound_captions.lines.")) + FString::FromInt(I) + FString(TEXT("."));
		FWord W;
		W.Cue = Hud.TextOr(Row + FString(TEXT("cue")), FString());
		if (W.Cue.IsEmpty()) { break; }
		W.Text = Hud.TextOr(Row + FString(TEXT("text")), FString());
		W.Rank = Hud.IntOr(Row + FString(TEXT("rank")), 1);
		Words.Add(W);
	}
}

void FBSRunHudCaptions::Hear(const FString& Cue, const FVector& At, bool bPlace, const FString& Who)
{
	const FString Own = Who.IsEmpty() ? FString() : Cue + FString(TEXT("@")) + Who;
	// Du plus précis au plus vague : « boss.windup@contremaitre.ram », « boss.windup@contremaitre », « boss.windup »
	const FWord* Mine = nullptr;
	int32 Best = 0;
	for (const FWord& W : Words)
	{
		const int32 Fits = Own.IsEmpty() ? 0 : (W.Cue == Own ? 3 : (W.Cue.Contains(TEXT("@")) && Own.StartsWith(W.Cue + FString(TEXT("."))) ? 2 : 0));
		const int32 Score = FMath::Max(Fits, W.Cue == Cue ? 1 : 0);
		if (Score > Best) { Best = Score; Mine = &W; }
	}
	if (Mine == nullptr || Mine->Text.IsEmpty()) { return; }
	for (FOne& One : Lines)
	{
		if (One.Text == Mine->Text)
		{
			// Trente ennemis qui préparent un coup : une ligne qui se tient à jour, pas trente
			One.At = At;
			One.bPlace = bPlace;
			One.Age = FMath::Min(One.Age, 0.15f);
			return;
		}
	}
	FOne New;
	New.Text = Mine->Text;
	New.Rank = Mine->Rank;
	New.At = At;
	New.bPlace = bPlace;
	if (Lines.Num() >= MaxLines)
	{
		int32 Low = 0;
		for (int32 I = 1; I < Lines.Num(); ++I)
		{
			if (Lines[I].Rank < Lines[Low].Rank || (Lines[I].Rank == Lines[Low].Rank && Lines[I].Age > Lines[Low].Age)) { Low = I; }
		}
		if (Lines[Low].Rank > New.Rank) { return; }
		Lines.RemoveAt(Low);
	}
	int32 Place = 0;
	while (Place < Lines.Num() && Lines[Place].Rank >= New.Rank) { ++Place; }
	Lines.Insert(New, Place);
}

void FBSRunHudCaptions::Update(float Dt)
{
	for (int32 I = Lines.Num() - 1; I >= 0; --I)
	{
		Lines[I].Age += Dt;
		if (Lines[I].Age >= LifeS) { Lines.RemoveAt(I); }
	}
}

float FBSRunHudCaptions::TurnTo(const FVector& At, const FVector& Ear, float YawDeg)
{
	const float Dx = static_cast<float>(At.X - Ear.X);
	const float Dy = static_cast<float>(At.Y - Ear.Y);
	float Turn = FMath::RadiansToDegrees(FMath::Atan2(Dy, Dx)) - YawDeg;
	while (Turn > 180.f) { Turn -= 360.f; }
	while (Turn < -180.f) { Turn += 360.f; }
	return Turn;
}

FString FBSRunHudCaptions::Side(float TurnDeg)
{
	const float Off = FMath::Abs(TurnDeg);
	if (Off < 35.f) { return FString(); }
	if (Off > 140.f) { return BS_TR("derrière"); }
	return (TurnDeg < 0.f ? BS_TR("à gauche") : BS_TR("à droite"));
}

void FBSRunHudCaptions::Paint(IBSMenuCanvas& C, float X, float Bottom, const FVector& Ear, float YawDeg, float Alpha, float Ceiling) const
{
	if (Alpha <= 0.01f) { return; }
	constexpr FBSMenuColor Night{0.027f, 0.035f, 0.051f, 1.f};
	float Base = Bottom - 9.f;
	for (const FOne& One : Lines)
	{
		const double Dx = One.At.X - Ear.X;
		const double Dy = One.At.Y - Ear.Y;
		if (One.bPlace && Dx * Dx + Dy * Dy > static_cast<double>(FarCm) * static_cast<double>(FarCm)) { continue; }
		if (Base - 23.f < Ceiling) { break; } // la place est prise plus haut
		const FBSMenuLayer Fade(C, Alpha * FMath::Clamp(One.Age / 0.08f + 0.2f, 0.f, 1.f) * FMath::Clamp((LifeS - One.Age) / 0.35f, 0.f, 1.f));
		const float Turn = One.bPlace ? TurnTo(One.At, Ear, YawDeg) : 0.f;
		const FString Where = One.bPlace ? Side(Turn) : FString();
		const FString Text = Where.IsEmpty() ? One.Text : One.Text + FString(TEXT(", ")) + Where;
		FBSMenuTextStyle Style = BSMenuDraw::Strong(21.f, BSMenuTint::Ink);
		Style.Shadow = 2.f;
		const float Room = One.bPlace ? 30.f : 0.f;
		C.Box({X, Base - 23.f, C.TextWidth(Text, Style) + Room + 22.f, 32.f}, Night.WithA(0.8f));
		if (One.bPlace)
		{
			// Pointe tournée vers le son, vue de dessus : haut = devant
			const float T = FMath::DegreesToRadians(Turn);
			const float S = FMath::Sin(T);
			const float K = -FMath::Cos(T);
			const FBSMenuPoint O{X + 20.f, Base - 7.f};
			C.Poly({{O.X + S * 10.f, O.Y + K * 10.f}, {O.X - S * 7.f - K * 7.f, O.Y - K * 7.f + S * 7.f}, {O.X - S * 3.f, O.Y - K * 3.f}}, BSMenuTint::Ink);
			C.Poly({{O.X + S * 10.f, O.Y + K * 10.f}, {O.X - S * 7.f + K * 7.f, O.Y - K * 7.f - S * 7.f}, {O.X - S * 3.f, O.Y - K * 3.f}}, BSMenuTint::Ink);
		}
		C.Text(X + 11.f + Room, Base, Text, Style);
		Base -= 37.f;
	}
}

void FBSRunHudCaptions::PaintOver(IBSMenuCanvas& C, const FBSMenuRect& Over, float Zoom, const FVector& Ear, float YawDeg, float Alpha) const
{
	if (Lines.Num() == 0) { return; }
	// Ils s'agrandissent en bloc : leurs plaques et leurs flèches suivent les mots
	const float K = FMath::Max(Zoom, 0.1f) * BSComfort::Get().TextScale;
	const bool bWas = C.bExactText;
	C.bExactText = true;
	{
		FBSRunHudZoom Big(C, K, 0.f, 0.f);
		Paint(Big, Over.X / K, (Over.Y - 6.f) / K, Ear, YawDeg, Alpha, IBSMenuCanvas::Height * 0.5f / K);
	}
	C.bExactText = bWas;
}
