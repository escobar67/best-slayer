#include "Enemies/BSNemesisFx.h"

#include "Vfx/BSVfxTypes.h"

namespace BSNemesisFxDetail
{
	const FVector2D Clean(0.0, -1.0); // V < 0 : forme nette
	const FLinearColor Gold(1.f, 0.56f, 0.07f);
	const FLinearColor Copper(0.40f, 0.215f, 0.115f);

	FLinearColor Bright(const FLinearColor& C, float Energy, const BSEnemyFx::FView& View) { return BSVfxMath::WithAlpha(C, Energy / FMath::Max(View.Ref, 0.01f)); }

	/** Trait plein de A à B, tourné vers la caméra ; bords adoucis sur sa largeur. */
	void Stroke(FBSVfxMesh& M, const FVector& A, const FVector& B, float Ra, float Rb, const FVector& Camera, const FLinearColor& Ca, const FLinearColor& Cb)
	{
		const FVector Side = FVector::CrossProduct((B - A).GetSafeNormal(), Camera - (A + B) * 0.5).GetSafeNormal();
		const FLinearColor Za = BSVfxMath::WithAlpha(Ca, 0.f), Zb = BSVfxMath::WithAlpha(Cb, 0.f);
		M.Quad(A - Side * Ra, A, B, B - Side * Rb, Za, Ca, Cb, Zb, Clean, Clean, Clean, Clean);
		M.Quad(A, A + Side * Ra, B + Side * Rb, B, Ca, Za, Zb, Cb, Clean, Clean, Clean, Clean);
	}

	struct FCardPlane
	{
		FVector At, Side, Up;
		double Size = 1.0;
		/** X, Y de −1 à 1 : d'un bord à l'autre de la carte. */
		FVector P(double X, double Y) const { return At + Side * (X * BSNemesisFx::HalfWidthCm * Size) + Up * (Y * BSNemesisFx::HalfHeightCm * Size); }
	};

	/** Face à la caméra, avec un balancement de papier au vent : jamais sur la tranche. */
	FCardPlane Facing(const FVector& At, double Size, float Sway, float Lean, const FVector& Camera)
	{
		const FVector To = (At - Camera).GetSafeNormal();
		const FVector Flat = FVector::CrossProduct(FVector(0, 0, 1), To).GetSafeNormal();
		const FVector Rise = FVector::CrossProduct(To, Flat);
		const FVector Turned = Flat * FMath::Cos(static_cast<double>(Sway)) + To * FMath::Sin(static_cast<double>(Sway));
		FCardPlane Out;
		Out.At = At;
		Out.Size = Size;
		Out.Side = Turned * FMath::Cos(static_cast<double>(Lean)) + Rise * FMath::Sin(static_cast<double>(Lean));
		Out.Up = Rise * FMath::Cos(static_cast<double>(Lean)) - Turned * FMath::Sin(static_cast<double>(Lean));
		return Out;
	}

	void Card(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FCardPlane& C, float Energy, const FLinearColor& Jewel, const BSEnemyFx::FView& View)
	{
		// Coin du haut coupé, comme le jeton d'un prêteur : la silhouette n'est pas celle d'une étiquette
		const FVector Edge[5] = {C.P(-1.0, -1.0), C.P(1.0, -1.0), C.P(1.0, 0.62), C.P(0.46, 1.0), C.P(-1.0, 1.0)};
		const FLinearColor Ink(0.013f, 0.010f, 0.008f, 0.94f);
		for (int32 I = 1; I < 4; ++I) { Dust.Tri(Edge[0], Edge[I], Edge[I + 1], Ink, Ink, Ink, Clean, Clean, Clean); }
		const float W = static_cast<float>(3.4 * C.Size);
		for (int32 I = 0; I < 5; ++I)
		{
			// Une lueur court le long du bord : la carte cherche à partir
			const float Run = 0.5f + 0.5f * FMath::Sin(View.TimeS * 3.1f - 1.2566f * static_cast<float>(I));
			const FLinearColor Tint = Bright(Gold, Energy * (0.65f + 0.7f * Run), View);
			Stroke(Glow, Edge[I], Edge[(I + 1) % 5], W, W, View.Camera, Tint, Tint);
		}
		// Emblème : un losange taillé, moitié claire et moitié sombre, à la couleur de la rareté. Le cadre reste d'or : c'est une récompense
		const FLinearColor Lightest = Bright(Jewel, Energy * 1.5f, View), Darkest = Bright(Jewel, Energy * 0.4f, View);
		const FVector Top = C.P(0.0, 0.52), Low = C.P(0.0, -0.52), Left = C.P(-0.5, 0.0), Right = C.P(0.5, 0.0);
		Glow.Tri(Top, Left, Low, Lightest, Lightest, Darkest, Clean, Clean, Clean);
		Glow.Tri(Top, Low, Right, Darkest, Darkest, Darkest, Clean, Clean, Clean);
	}
}

FLinearColor BSNemesisFx::PlainTint() { return BSNemesisFxDetail::Gold; }

FVector BSNemesisFx::Aloft(const FVector& Head, const FVector& Velocity, float TimeS)
{
	const FVector Flat(Velocity.X, Velocity.Y, 0.0);
	const double Fast = Flat.Size();
	const FVector Lag = Fast > 1.0 ? Flat * (-FMath::Min(Fast * 0.11, 55.0) / Fast) : FVector::ZeroVector;
	return Head + Lag + FVector(0.0, 0.0, static_cast<double>(LiftCm + 5.f * FMath::Sin(TimeS * 1.9f)));
}

void BSNemesisFx::Held(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FVector& At, const FVector& Hand, const FLinearColor& Tint, const BSEnemyFx::FView& View)
{
	using namespace BSNemesisFxDetail;
	const FCardPlane C = Facing(At, 1.0, 0.45f * FMath::Sin(View.TimeS * 1.3f), 0.10f * FMath::Sin(View.TimeS * 2.1f), View.Camera);
	Card(Glow, Dust, C, 0.8f, Tint, View); // éteinte tant qu'elle est prise, elle ne brille qu'une fois rendue
	// Le fil : noué à l'épaule, il monte en s'affaissant et barre la carte en croix
	const FLinearColor Wire = Bright(Copper, 2.4f, View);
	const FVector Knot = C.P(0.0, -1.0);
	const FVector Sag = (Hand + Knot) * 0.5 + C.Side * 16.0;
	FVector Last = Hand;
	constexpr int32 Bits = 6;
	for (int32 I = 1; I <= Bits; ++I)
	{
		const double T = static_cast<double>(I) / Bits;
		const FVector Next = Hand * ((1.0 - T) * (1.0 - T)) + Sag * (2.0 * T * (1.0 - T)) + Knot * (T * T);
		Stroke(Glow, Last, Next, 1.7f, 1.7f, View.Camera, Wire, Wire);
		if (I < Bits) { Stroke(Glow, Next - C.Side * 6.0 + C.Up * 3.0, Next + C.Side * 6.0 - C.Up * 3.0, 0.4f, 1.6f, View.Camera, Wire, Wire); }
		Last = Next;
	}
	// À peine devant la carte : le barbelé ne se perd pas dans l'emblème
	const FVector Front = (View.Camera - At).GetSafeNormal() * 3.0;
	const FVector Cross[4] = {C.P(-1.12, -0.86) + Front, C.P(1.12, 0.52) + Front, C.P(1.12, -0.80) + Front, C.P(-1.12, 0.74) + Front};
	for (int32 I = 0; I < 4; I += 2)
	{
		Stroke(Glow, Cross[I], Cross[I + 1], 2.3f, 2.3f, View.Camera, Wire, Wire);
		for (const double T : {0.22, 0.78})
		{
			const FVector Barb = Cross[I] + (Cross[I + 1] - Cross[I]) * T;
			Stroke(Glow, Barb - C.Up * 6.5, Barb + C.Up * 6.5, 0.4f, 1.9f, View.Camera, Wire, Wire);
		}
	}
}

void BSNemesisFx::Freed(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FVector& From, const FVector& To, float Age, const FLinearColor& Tint, const BSEnemyFx::FView& View)
{
	using namespace BSNemesisFxDetail;
	if (Age < 0.f || Age >= FlightS) { return; }
	const auto Place = [&From, &To](float A)
	{
		// Elle se redresse un instant, libre, puis file vers toi
		const float Wait = 0.26f;
		const double T = static_cast<double>(FMath::Clamp((A - Wait) / (FlightS - Wait), 0.f, 1.f));
		const double K = T * T;
		const FVector Over = (From + To) * 0.5 + FVector(0.0, 0.0, 130.0);
		const FVector Up(0.0, 0.0, 22.0 * static_cast<double>(FMath::Clamp(A / Wait, 0.f, 1.f)) * (1.0 - K));
		return From * ((1.0 - K) * (1.0 - K)) + Over * (2.0 * K * (1.0 - K)) + To * (K * K) + Up;
	};
	const FVector At = Place(Age);
	const float Share = Age / FlightS;
	const float Pop = 1.f + 0.35f * FMath::Clamp(1.f - Age / 0.22f, 0.f, 1.f);
	Card(Glow, Dust, Facing(At, static_cast<double>(FMath::Lerp(1.15f, 0.45f, Share * Share) * Pop), 0.f, 0.5f * Share, View.Camera), 2.4f, Tint, View);
	FVector Last = At;
	for (int32 I = 1; I <= 7; ++I)
	{
		const FVector Behind = Place(FMath::Max(Age - 0.022f * static_cast<float>(I), 0.f));
		const float Left = 1.f - static_cast<float>(I) / 7.f;
		if ((Behind - Last).Size() > 0.5)
		{
			Stroke(Glow, Last, Behind, 11.f * (Left + 0.143f), 11.f * Left, View.Camera, Bright(Gold, 1.3f * (Left + 0.143f), View), Bright(Gold, 1.3f * Left, View));
		}
		Last = Behind;
	}
	// Le fil cassé : quatre brins jetés au moment de la mort
	const float Snap = FMath::Clamp(1.f - Age / 0.3f, 0.f, 1.f);
	for (int32 I = 0; Snap > 0.f && I < 4; ++I)
	{
		const float A = 0.7f + 1.5708f * static_cast<float>(I);
		const FVector Way = FCardPlane(Facing(From, 1.0, 0.f, 0.f, View.Camera)).Side * FMath::Cos(A) + FVector(0.0, 0.0, 1.0) * FMath::Sin(A);
		const FVector Root = From + Way * static_cast<double>(22.f + 150.f * Age);
		Stroke(Glow, Root, Root + Way * static_cast<double>(30.f * Snap), 2.2f, 0.4f, View.Camera, Bright(Copper, 2.2f * Snap, View), Bright(Copper, 0.4f * Snap, View));
	}
}
