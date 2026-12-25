#include "UI/Hud/BSRunHudFocus.h"

namespace BSRunHudFocusDetail
{
	constexpr FBSMenuColor Night{0.02f, 0.03f, 0.05f, 1.f};
	constexpr FBSMenuColor Bone{0.96f, 0.94f, 0.88f, 1.f};
	constexpr FBSMenuColor Hot{1.f, 1.f, 1.f, 1.f};
	/** Les mâchoires se montrent ce nombre de ticks avant l'impact : le temps de les voir, pas d'encombrer. */
	constexpr int32 AheadTicks = 14;

	float Fade(float Age, float S) { return FMath::Clamp(1.f - Age / S, 0.f, 1.f); }

	void Bar(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuColor& Tint)
	{
		C.Box(R.Grow(1.5f), Night.WithA(0.85f * Tint.A));
		C.Box(R, Tint);
	}
}

void FBSRunHudCalm::Update(bool bBusy, float Dt)
{
	Quiet = bBusy ? 0.f : Quiet + Dt;
	Value = FMath::Clamp(Value + (Quiet < HoldS ? Dt / FMath::Max(InS, 0.01f) : -Dt / FMath::Max(OutS, 0.01f)), 0.f, 1.f);
}

void FBSRunHudFocus::Update(const FBSRunHudBeat& Beat, const float (&Ready)[Skills], float Dt)
{
	using namespace BSRunHudFocusDetail;
	const bool bAhead = Beat.ToStrike >= 0 && Beat.ToStrike <= AheadTicks;
	const bool bAfter = Beat.Since >= 0 && Beat.Since <= Beat.To;
	const bool bOn = Beat.To > 0 && (bAhead || bAfter);
	if (bOn) { Open = bAfter ? 1.f - static_cast<float>(Beat.Since) / static_cast<float>(FMath::Max(Beat.To, 1)) : 1.f; }
	Jaws = FMath::Clamp(Jaws + (bOn ? Dt / 0.05f : -Dt / 0.1f), 0.f, 1.f);
	SinceGain = bStarted && Beat.Heat > Heat ? 0.f : SinceGain + Dt;
	SinceLoss = bStarted && Beat.Heat == 0 && Heat >= 2 ? 0.f : SinceLoss + Dt;
	Heat = Beat.Heat;

	SinceDash = bStarted && Ready[0] >= 1.f && Dash < 1.f ? 0.f : SinceDash + Dt;
	Dash = Ready[0];
	SinceBack += Dt;
	for (int32 I = 1; I < Skills; ++I)
	{
		// L'esquive a son trait sous le viseur ; compétence et ultime montrent leur icône un instant
		if (bStarted && Ready[I] >= 1.f && Was[I] < 1.f && Was[I] >= 0.f)
		{
			Back = I;
			SinceBack = 0.f;
		}
		Was[I] = Ready[I];
	}
	bStarted = true;
}

float FBSRunHudFocus::Gain() const { return BSRunHudFocusDetail::Fade(SinceGain, VerdictS); }
float FBSRunHudFocus::Loss() const { return BSRunHudFocusDetail::Fade(SinceLoss, VerdictS); }

FBSRunHudFocus::FSeats FBSRunHudFocus::Seats(float X, float Y, float K, const FBSLockSpot& Lock)
{
	const float Long = 46.f * K;
	const float Side = 34.f * K;
	// Devant un boss aux bras levés, le viseur descend jusqu'à la lame : l'icône passe à sa gauche
	const bool bLow = Y > IBSMenuCanvas::Height * 0.6f;
	FSeats Out;
	Out.Dash = FBSMenuRect{X - Long * 0.5f - 1.5f, Y + 40.f * K - 1.5f, Long + 3.f, 3.f * K + 3.f};
	Out.Icon = FBSMenuRect{bLow ? X - 46.f * K - Side : X + 42.f * K, Y + 24.f * K, Side + 4.f * K, Side + 8.f * K};
	if (!Lock.bOn) { return Out; }
	const FVector2D Reach = FBSLockMark::Reach(Lock.R);
	const float Air = 6.f * K;
	const FBSMenuRect Tongs{Lock.X - static_cast<float>(Reach.X) - Air, Lock.Y - static_cast<float>(Reach.Y) - Air,
		2.f * (static_cast<float>(Reach.X) + Air), 2.f * (static_cast<float>(Reach.Y) + Air)};
	const auto Meets = [&Tongs](const FBSMenuRect& R) { return R.X < Tongs.Right() && R.Right() > Tongs.X && R.Y < Tongs.Bottom() && R.Bottom() > Tongs.Y; };
	if (Meets(Out.Dash)) { Out.Dash.Y = Tongs.Bottom(); }
	if (Meets(Out.Icon)) { Out.Icon.X = bLow ? Tongs.X - Out.Icon.W : Tongs.Right(); }
	return Out;
}

void FBSRunHudFocus::Paint(IBSMenuCanvas& C, float X, float Y, float K, float Alpha, bool bReduceMotion, bool bPhotosensitive, const FBSLockSpot& Lock) const
{
	using namespace BSRunHudFocusDetail;
	if (Alpha <= 0.01f) { return; }
	const FBSMenuLayer Layer(C, Alpha);
	const float Won = Gain();
	const float Lost = Loss();
	const float Show = FMath::Max(FMath::Max(Jaws, Won), Lost);
	const FSeats Seat = Seats(X, Y, K, Lock);
	if (Show > 0.01f && !Lock.bOn)
	{
		// Deux mors d'enclume se referment sur le viseur : cliquer avant qu'ils ne se touchent. Mouvements réduits : ils ne
		// glissent plus, ils s'épaississent dans la fenêtre
		const float Way = bReduceMotion ? 0.5f : Open;
		const float Far = (17.f + 17.f * Way + 10.f * Lost) * K;
		const float Tall = (bReduceMotion && Open < 1.f ? 20.f : 15.f) * K;
		const FBSMenuColor Tone = Won > 0.f ? Hot : Bone;
		const float A = Show * (Lost > 0.f && Won <= 0.f ? 0.75f : 0.95f);
		for (const float Side : {-1.f, 1.f})
		{
			const float In = X + Side * Far;
			const float Out = X + Side * (Far + 7.f * K);
			// Perte : chaque mors penche, le geste a cassé
			const float Tilt = Lost * 6.f * K * Side;
			const TArray<FBSMenuPoint> Jaw = {{In, Y - Tall * 0.32f + Tilt}, {Out, Y - Tall * 0.5f + Tilt}, {Out, Y + Tall * 0.5f + Tilt}, {In, Y + Tall * 0.32f + Tilt}};
			TArray<FBSMenuPoint> Rim = Jaw;
			Rim.Add(Jaw[0]);
			C.Stroke(Rim, 3.5f * K, Night.WithA(0.85f * A));
			C.Poly(Jaw, Tone.WithA(A));
		}
		if (Won > 0.f && !bPhotosensitive) { C.Glow({X - Far, Y - 2.f * K, 2.f * Far, 4.f * K}, 12.f * K, Hot.WithA(0.35f * Won)); }
	}
	const float Done = Fade(SinceDash, 0.22f);
	if (Dash >= 0.f && (Dash < 1.f || Done > 0.f))
	{
		// Esquive : le trait se remplit depuis le centre, puis s'éclaire et disparaît. Pas de trait : elle est prête
		const float Long = Seat.Dash.W - 3.f;
		const float Top = Seat.Dash.Y + 1.5f;
		C.Box(Seat.Dash, Night.WithA(0.85f * (Dash < 1.f ? 1.f : Done)));
		const float Part = Long * FMath::Clamp(Dash, 0.f, 1.f);
		C.Box({X - Part * 0.5f, Top, Part, 3.f * K}, (Dash < 1.f ? Bone.WithA(0.85f) : Hot.WithA(Done)));
	}
	const int32 Shown = Glint();
	if (Shown >= 0 && !Icons[Shown].IsEmpty() && C.ImageSize(Icons[Shown]).X > 0.f)
	{
		const float A = FMath::Clamp(SinceBack / 0.08f, 0.f, 1.f) * Fade(SinceBack - 0.5f, GlintS - 0.5f);
		const FBSMenuRect R{Seat.Icon.X + 2.f * K, Seat.Icon.Y + 2.f * K, 34.f * K, 34.f * K};
		C.Box(R.Grow(2.f * K), Night.WithA(0.85f * A));
		C.Image(Icons[Shown], R, {0.f, 0.f, 1.f, 1.f}, Hot.WithA(A));
		Bar(C, {R.X, R.Bottom() + 3.f * K, R.W, 2.f * K}, Bone.WithA(A));
	}
}
