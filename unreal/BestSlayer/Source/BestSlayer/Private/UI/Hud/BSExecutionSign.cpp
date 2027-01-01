#include "UI/Hud/BSExecutionSign.h"

#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSExecutionSignDetail
{
	constexpr FBSMenuColor SignInk{0.027f, 0.035f, 0.051f, 1.f};
	/** Ivoire : l'or reste aux récompenses ramassées. */
	constexpr FBSMenuColor SignBone{0.86f, 0.82f, 0.73f, 1.f};
	constexpr FBSMenuColor SignPale{1.f, 0.975f, 0.91f, 1.f};
	/** Taille de la lame, lisible devant un boss de neuf mètres. */
	constexpr float Size = 2.f;
	constexpr float BladeHalfW = 11.f;
	constexpr float BladeTop = 46.f;
	constexpr float BladeTip = 34.f;
	constexpr float RimPx = 4.5f;
	constexpr float KeyH = 80.f;
	constexpr float BeatsPerS = 2.f;
	constexpr float RiseS = 0.22f;
	/** À l'ouverture, son contour s'écarte et s'éteint (s). */
	constexpr float BurstS = 0.5f;
	/** Sous son centre, le signe descend jusqu'au bas de sa touche ; il ne monte pas plus haut que la barre du boss. */
	constexpr float FootPx = 190.f;
	constexpr float RoofPx = 230.f;
	/** Écart au héros sous lequel il monte en entier, puis au-delà duquel il ne bouge plus. */
	constexpr float NearPx = 120.f;
	constexpr float FarPx = 190.f;
}

void FBSExecutionSign::ClearOf(float HeadX, float HeadY)
{
	using namespace BSExecutionSignDetail;
	const float Free = FMath::Max(HeadY - FootPx * Zoom, RoofPx * Zoom);
	const float Over = 1.f - FMath::Clamp((FMath::Abs(X - HeadX) / FMath::Max(Zoom, 0.1f) - NearPx) / (FarPx - NearPx), 0.f, 1.f);
	if (Free < Y) { Y = FMath::Lerp(Y, Free, Over); }
}

float FBSExecutionSign::Gap() const
{
	using namespace BSExecutionSignDetail;
	const float Wide = 34.f;
	const float Shut = 22.f;
	if (bCalm) { return Shut; }
	const float Beat = 0.5f + 0.5f * FMath::Cos(AgeS * BeatsPerS * 2.f * PI);
	return FMath::Lerp(Shut, Wide, Beat);
}

void FBSExecutionSign::Paint(IBSMenuCanvas& C) const
{
	using namespace BSExecutionSignDetail;
	const float In = bCalm ? 1.f : FMath::Clamp(AgeS / RiseS, 0.f, 1.f);
	const float A = Alpha * FMath::Min(In * 3.f, 1.f) * (bInReach ? 1.f : 0.75f);
	if (A <= 0.01f) { return; }
	// Il s'abat sur le boss, rebondit, puis bat
	const float Beat = bCalm ? 0.f : 0.05f * (0.5f - 0.5f * FMath::Cos(AgeS * BeatsPerS * 2.f * PI)) + 0.18f * FMath::Sin(PI * FMath::Clamp((AgeS - RiseS) / 0.2f, 0.f, 1.f));
	const float K = Zoom * Size * (1.f + 0.9f * (1.f - In) + Beat);
	const auto At = [this, K](float Dx, float Dy) { return FBSMenuPoint{X + Dx * K, Y + Dy * K}; };
	if (bInReach) { C.Glow({X - 6.f * K, Y - 34.f * K, 12.f * K, 60.f * K}, 26.f * K, SignBone.WithA(0.28f * A)); }

	// La lame, pointe en bas : talon, garde, fil clair d'un seul côté
	const auto Blade = [&](float Grow, const FBSMenuColor& Tint)
	{
		C.Poly({At(-BladeHalfW - Grow, -18.f), At(0.f, -18.f - BladeHalfW - Grow), At(BladeHalfW + Grow, -18.f), At(0.f, BladeTip + Grow * 2.2f)}, Tint);
		C.Poly({At(-3.f - Grow, -BladeTop - Grow), At(3.f + Grow, -BladeTop - Grow), At(3.f + Grow, -24.f), At(-3.f - Grow, -24.f)}, Tint);
		C.Poly({At(-17.f - Grow, -30.f - Grow), At(17.f + Grow, -30.f - Grow), At(13.f + Grow, -24.f + Grow), At(-13.f - Grow, -24.f + Grow)}, Tint);
	};
	if (const float Spread = AgeS / BurstS; !bCalm && Spread < 1.f)
	{
		// Un losange net qui s'écarte, sans voile sur le boss
		const float Out = 10.f + 34.f * Spread;
		const TArray<FBSMenuPoint> Edge = {At(0.f, -18.f - BladeHalfW - Out), At(BladeHalfW + Out, -12.f), At(0.f, BladeTip + Out * 1.4f), At(-BladeHalfW - Out, -12.f), At(0.f, -18.f - BladeHalfW - Out)};
		C.Stroke(Edge, 4.f * K * (1.f - Spread), SignPale.WithA(0.9f * A * (1.f - Spread)));
	}
	Blade(RimPx, SignInk.WithA(0.92f * A));
	Blade(0.f, SignBone.WithA(A));
	C.Poly({At(0.f, -18.f - BladeHalfW), At(BladeHalfW, -18.f), At(0.f, BladeTip)}, SignPale.WithA(A));

	// Deux mâchoires qui se referment sur elle
	const float Open = Gap();
	for (const float Side : {-1.f, 1.f})
	{
		const TArray<FBSMenuPoint> Jaw = {At(Side * (Open + 12.f), -24.f), At(Side * Open, 0.f), At(Side * (Open + 12.f), 24.f)};
		C.Stroke(Jaw, 11.f * K, SignInk.WithA(0.9f * A));
		C.Stroke(Jaw, 4.5f * K, (bInReach ? SignPale : SignBone).WithA(A));
	}
	if (bInReach && !Key.IsEmpty())
	{
		const float H = KeyH * Zoom;
		BSKeyGlyph::Draw(C, X - BSKeyGlyph::Width(C, Key, H) * 0.5f, Y + (BladeTip + 18.f) * Zoom * Size + H * 0.5f, Key, H, A);
	}
}
