#include "Enemies/BSEnemyFx.h"

#include "Enemies/BSEnemySpecialBrains.h"
#include "Vfx/BSVfxConfig.h"
#include "Vfx/BSVfxSim.h"

namespace BSEnemyFxDetail
{
	const FVector UpAxis(0, 0, 1);
	/** V < 0 : forme nette, sans bruit. */
	constexpr float Crisp = -1.f;
	constexpr float Pi2 = 6.2831853f;

	FVector2D Uv(float Across, float Along, int32 Seed)
	{
		return FVector2D(Across, FMath::Clamp(Along, 0.f, 0.999f) + 10.f * static_cast<float>(1 + Seed % 8));
	}

	FLinearColor Lit(const FLinearColor& C, float Energy, float Ref) { return BSVfxMath::WithAlpha(C, Energy / FMath::Max(Ref, 0.01f)); }

	FBSVfxEmit Emit(float Count, float Speed = 1.f, float Size = 1.f, float Life = 1.f, float RadiusCm = 0.f, float Alpha = 1.f, float DelayS = 0.f)
	{
		FBSVfxEmit E;
		E.Count = FMath::Max(FMath::RoundToInt(Count), 1);
		E.Speed = Speed;
		E.Size = Size;
		E.Life = Life;
		E.Radius = RadiusCm;
		E.Alpha = Alpha;
		E.DelayS = DelayS;
		return E;
	}

	FBSVfxBurst Open(const FBSVfxBurst& Base, float Deg)
	{
		FBSVfxBurst B = Base;
		B.SpreadDeg = Deg;
		return B;
	}

	void Lamp(FBSVfxSim& Sim, const FVector& At, const FLinearColor& Color, float Energy, float RangeCm, float LifeS, float DelayS = 0.f)
	{
		FBSVfxLight L;
		L.At = At;
		L.Color = Color;
		L.Energy = Energy;
		L.RangeCm = RangeCm;
		L.Life = LifeS;
		L.Rise = 0.03f;
		L.DelayS = DelayS;
		Sim.Add(L);
	}

	/** Ruban de A à B tourné vers la caméra. Ra, Rb : demi-largeurs ; Seed < 0 : bords doux sans bruit. */
	void Ribbon(FBSVfxMesh& M, const FVector& A, const FVector& B, float Ra, float Rb, const FVector& Camera, const FLinearColor& Ca, const FLinearColor& Cb,
		int32 Seed, float Va = 0.f, float Vb = 1.f)
	{
		const FVector Axis = (B - A).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(Axis, Camera - (A + B) * 0.5).GetSafeNormal();
		if (Seed >= 0)
		{
			M.Quad(A - Side * Ra, A + Side * Ra, B + Side * Rb, B - Side * Rb, Ca, Ca, Cb, Cb,
				Uv(-1.f, Va, Seed), Uv(1.f, Va, Seed), Uv(1.f, Vb, Seed), Uv(-1.f, Vb, Seed));
			return;
		}
		// Sans bruit, le dégradé vient des couleurs : clair au centre, éteint aux bords
		const FLinearColor Za = BSVfxMath::WithAlpha(Ca, 0.f), Zb = BSVfxMath::WithAlpha(Cb, 0.f);
		const FVector2D T(0.0, Crisp);
		M.Quad(A - Side * Ra, A, B, B - Side * Rb, Za, Ca, Cb, Zb, T, T, T, T);
		M.Quad(A, A + Side * Ra, B + Side * Rb, B, Ca, Za, Zb, Cb, T, T, T, T);
	}

	/** Rideau debout de A à B : braise au pied, déchirée vers le haut. */
	void Curtain(FBSVfxMesh& M, const FVector& A, const FVector& B, float Ha, float Hb, const FLinearColor& Ca, const FLinearColor& Cb, int32 Seed, float Va, float Vb)
	{
		// Le pied est au centre du bruit (U = 0), le haut sur son bord (U = 1)
		M.Quad(A, B, B + UpAxis * Hb, A + UpAxis * Ha, Ca, Cb, BSVfxMath::WithAlpha(Cb, 0.f), BSVfxMath::WithAlpha(Ca, 0.f),
			Uv(0.f, Va, Seed), Uv(0.f, Vb, Seed), Uv(1.f, Vb, Seed), Uv(1.f, Va, Seed));
	}

	/** Trait au sol, épais de Half × 2, net et doux aux bords. */
	void GroundLine(FBSVfxMesh& M, const FVector& A, const FVector& B, float HalfA, float HalfB, const FLinearColor& Ca, const FLinearColor& Cb)
	{
		const FVector Dir = BSVfxMath::Flat(B - A);
		const FVector Side(-Dir.Y, Dir.X, 0.0);
		const FLinearColor Za = BSVfxMath::WithAlpha(Ca, 0.f), Zb = BSVfxMath::WithAlpha(Cb, 0.f);
		const FVector2D T(0.0, Crisp);
		M.Quad(A - Side * HalfA, A, B, B - Side * HalfB, Za, Ca, Cb, Zb, T, T, T, T);
		M.Quad(A, A + Side * HalfA, B + Side * HalfB, B, Ca, Za, Zb, Cb, T, T, T, T);
	}

	/** Écart latéral de la crevasse (−1 à 1) au point I de son tracé : brisée, jamais une ligne droite. */
	float Jag(int32 Seed, int32 I) { return (BSVfxMath::Hash(Seed * 31 + I, 5) - 0.5f) * 1.1f * ((I % 2) == 0 ? 1.f : -0.7f) + 0.25f * FMath::Sin(static_cast<float>(I + Seed) * 1.7f); }
}

namespace BSEnemyFx
{
	using namespace BSEnemyFxDetail;

	// --- Tank --------------------------------------------------------------------------------------------------------

	void SlamCone(FBSVfxMesh& Glow, const FVector& Feet, const FVector& Fwd, float ReachCm, float HalfDeg, float Progress, float TimeS,
		const FLinearColor& Color, float Ref)
	{
		const float K = FMath::Clamp(Progress, 0.f, 1.f);
		const float Beat = 0.85f + 0.15f * FMath::Sin(TimeS * (10.f + 16.f * K));
		const FVector Floor = Feet + UpAxis * 3.0;
		const FLinearColor Hot = BSVfxMath::Mix(Color, FLinearColor(1.f, 0.55f, 0.3f), 0.35f);
		constexpr int32 Slices = 14;
		constexpr int32 Rings = 6;
		auto Ray = [&](int32 I) { return BSVfxMath::Yaw(Fwd, HalfDeg * (2.f * static_cast<float>(I) / Slices - 1.f)); };

		const float Front = ReachCm * K;
		for (int32 I = 0; I < Slices; ++I)
		{
			const FVector D0 = Ray(I), D1 = Ray(I + 1);
			// Voile : toute la zone d'emblée, à peine ; la part remplie, franche et mouvante
			for (int32 J = 0; J < Rings; ++J)
			{
				const float R0 = ReachCm * static_cast<float>(J) / Rings, R1 = ReachCm * static_cast<float>(J + 1) / Rings;
				auto Fill = [&](float A, float B, float Energy)
				{
					if (B - A < 0.5f)
					{
						return;
					}
					// Plus dense vers le bord : le pied du Tank reste lisible
					const FLinearColor Ca = Lit(Color, Energy * (0.35f + 0.65f * A / ReachCm), Ref);
					const FLinearColor Cb = Lit(Color, Energy * (0.35f + 0.65f * B / ReachCm), Ref);
					Glow.Quad(Floor + D0 * A, Floor + D1 * A, Floor + D1 * B, Floor + D0 * B, Ca, Ca, Cb, Cb,
						Uv(0.25f, A / ReachCm, I), Uv(0.25f, A / ReachCm, I + 1), Uv(0.25f, B / ReachCm, I + 1), Uv(0.25f, B / ReachCm, I));
				};
				Fill(R0, R1, 0.045f);
				Fill(R0, FMath::Min(R1, Front), (0.16f + 0.16f * K) * Beat);
			}
			// Front qui avance : braises debout, plus hautes à l'approche du coup
			if (Front > 12.f)
			{
				const FLinearColor C = Lit(Hot, (0.55f + 0.9f * K) * Beat, Ref);
				const float V0 = static_cast<float>(I) / Slices, V1 = static_cast<float>(I + 1) / Slices;
				Curtain(Glow, Floor + D0 * Front, Floor + D1 * Front, 14.f + 26.f * K, 14.f + 26.f * K, C, C, 3, V0, V1);
				GroundLine(Glow, Floor + D0 * Front, Floor + D1 * Front, 5.f, 5.f, C, C);
			}
			// Limite exacte de la portée
			const FLinearColor Edge = Lit(Color, 0.55f + 0.5f * K, Ref);
			GroundLine(Glow, Floor + D0 * ReachCm, Floor + D1 * ReachCm, 3.5f, 3.5f, Edge, Edge);
		}
		for (int32 S = -1; S <= 1; S += 2)
		{
			const FVector D = BSVfxMath::Yaw(Fwd, HalfDeg * static_cast<float>(S));
			const FVector A = Floor + D * 25.0, B = Floor + D * ReachCm;
			GroundLine(Glow, A, B, 2.f, 4.f, Lit(Color, 0.25f, Ref), Lit(Color, 0.8f + 0.5f * K, Ref));
			Curtain(Glow, A, B, 3.f, 16.f + 14.f * K, Lit(Color, 0.2f, Ref), Lit(Hot, 0.5f + 0.5f * K, Ref), S + 5, 0.f, 0.99f);
		}
	}

	// --- Fissureur ---------------------------------------------------------------------------------------------------

	void Fissure(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSFissure& Zone, int32 Seed, const FView& View, const FFissureLook& Look)
	{
		const float Since = Zone.Age - Zone.Telegraph;
		const float Warn = FMath::Clamp(Zone.Age / FMath::Max(Zone.Telegraph, 0.01f), 0.f, 1.f);
		const float Heat = Since <= Zone.Rush ? 1.f : FMath::Clamp(1.f - (Since - Zone.Rush) / FMath::Max(Zone.BurnTime, 0.01f), 0.f, 1.f);
		const float Reach = Since < 0.f ? 0.f : FBSFissure::Reach(Since, Zone.Rush, Zone.LengthCm);
		const FVector Side(-Zone.Dir.Y, Zone.Dir.X, 0.0);
		const FVector Floor = Zone.Origin + UpAxis * 3.0;
		const int32 Steps = FMath::Clamp(FMath::RoundToInt(Zone.LengthCm / 40.f), 6, 20);
		auto Spine = [&](int32 I, float Lift)
		{
			const float T = static_cast<float>(I) / static_cast<float>(Steps);
			const float Pinch = FMath::Min(1.f, 5.f * FMath::Min(T, 1.f - T) + 0.15f);
			return Floor + Zone.Dir * (Zone.LengthCm * T) + Side * (Zone.HalfWidthCm * 0.34f * Jag(Seed, I) * Pinch) + UpAxis * Lift;
		};

		// Terre noircie : bouffées sombres couchées, en chapelet sur tout le couloir
		const float Scorch = 0.62f * (Since < 0.f ? Warn : FMath::Min(1.f, 0.35f + Heat));
		const int32 Blots = FMath::Max(FMath::RoundToInt(Zone.LengthCm / (Zone.HalfWidthCm * 0.9f)), 3);
		for (int32 I = 0; I < Blots; ++I)
		{
			const FVector C = Zone.Origin + UpAxis * 1.5 + Zone.Dir * (Zone.LengthCm * (static_cast<float>(I) + 0.5f) / static_cast<float>(Blots));
			const FVector X = Zone.Dir * (Zone.HalfWidthCm * 1.15f), Y = Side * (Zone.HalfWidthCm * 1.12f);
			const FLinearColor Soot(0.012f, 0.009f, 0.008f, Scorch);
			const float Cell = 10.f * static_cast<float>(1 + (Seed + I * 3) % 8);
			Dust.Quad(C - X - Y, C + X - Y, C + X + Y, C - X + Y, Soot, Soot, Soot, Soot,
				FVector2D(0, Cell), FVector2D(0.999, Cell), FVector2D(0.999, Cell + 0.999f), FVector2D(0, Cell + 0.999f));
		}

		// Bords exacts du couloir : deux liserés de braise, plus vifs à l'approche de l'éruption
		if (Since < 0.f)
		{
			const FLinearColor C = Lit(Look.Omen, 0.18f + 0.55f * Warn * Warn, View.Ref);
			const FVector End = Floor + Zone.Dir * Zone.LengthCm;
			for (int32 S = -1; S <= 1; S += 2)
			{
				const FVector Off = Side * (Zone.HalfWidthCm * static_cast<float>(S));
				GroundLine(Glow, Floor + Off, End + Off, 2.5f, 2.5f, C, C);
				Curtain(Glow, Floor + Off, End + Off, 5.f + 9.f * Warn, 5.f + 9.f * Warn, C, C, Seed + S + 2, 0.f, 0.99f);
			}
			GroundLine(Glow, Floor - Side * Zone.HalfWidthCm, Floor + Side * Zone.HalfWidthCm, 2.f, 2.f, C, C);
			GroundLine(Glow, End - Side * Zone.HalfWidthCm, End + Side * Zone.HalfWidthCm, 2.f, 2.f, C, C);
		}

		// Fêlure : elle court et se ramifie pendant l'annonce ; elle s'ouvre avec le front, puis refroidit
		const float Flick = 0.88f + 0.12f * FMath::Sin(View.TimeS * 17.f + static_cast<float>(Seed));
		for (int32 I = 0; I < Steps; ++I)
		{
			const float T0 = static_cast<float>(I) / static_cast<float>(Steps);
			const FVector A = Spine(I, 1.f), B = Spine(I + 1, 1.f);
			const bool bOpened = Reach > T0 * Zone.LengthCm;
			if (!bOpened)
			{
				const float Grown = FMath::Clamp(Warn * 1.6f - T0 * 0.6f, 0.f, 1.f);
				if (Grown <= 0.f)
				{
					continue;
				}
				const FLinearColor C = Lit(Look.Hot, (0.35f + 1.5f * Warn) * Grown * Flick, View.Ref);
				GroundLine(Glow, A, B, 2.f + 4.f * Warn, 2.f + 4.f * Warn, C, C);
				// Rameaux vers les bords : la largeur du couloir se lit dans la terre elle-même
				const float S = (I % 2) == 0 ? 1.f : -1.f;
				const float Out = Zone.HalfWidthCm * (0.5f + 0.4f * BSVfxMath::Hash(Seed + I, 9)) * Grown;
				const FVector Mid = B + Side * (S * Out * 0.5f) + Zone.Dir * (14.f * Jag(Seed + 3, I));
				const FVector Tip = B + Side * (S * Out) + Zone.Dir * (30.f * Jag(Seed + 7, I));
				GroundLine(Glow, B, Mid, 2.5f, 1.8f, C, BSVfxMath::WithAlpha(C, C.A * 0.7f));
				GroundLine(Glow, Mid, Tip, 1.8f, 0.6f, BSVfxMath::WithAlpha(C, C.A * 0.7f), BSVfxMath::WithAlpha(C, C.A * 0.15f));
				continue;
			}
			// Lave : lèvres sombres et rouges, veine claire au fond ; elle se referme en refroidissant
			const float Fresh = FMath::Clamp(1.f - (Reach - T0 * Zone.LengthCm) / 160.f, 0.f, 1.f) * (Since <= Zone.Rush + 0.15f ? 1.f : 0.f);
			const float Half = Zone.HalfWidthCm * (0.34f + 0.12f * Jag(Seed + 11, I)) * (0.45f + 0.55f * Heat);
			const float V0 = T0, V1 = static_cast<float>(I + 1) / static_cast<float>(Steps);
			const FLinearColor Lava = Lit(Look.Molten, (1.1f * Heat + 0.8f * Fresh) * Flick, View.Ref);
			const FVector Oa = Side * Half;
			Glow.Quad(A - Oa, A + Oa, B + Oa, B - Oa, Lava, Lava, Lava, Lava,
				Uv(-0.95f, V0, Seed), Uv(0.95f, V0, Seed), Uv(0.95f, V1, Seed), Uv(-0.95f, V1, Seed));
			const FLinearColor Core = Lit(Look.Hot, (1.7f * Heat * Heat + 2.2f * Fresh) * Flick, View.Ref);
			Glow.Quad(A - Oa * 0.4, A + Oa * 0.4, B + Oa * 0.4, B - Oa * 0.4, Core, Core, Core, Core,
				Uv(-0.8f, V0, Seed + 2), Uv(0.8f, V0, Seed + 2), Uv(0.8f, V1, Seed + 2), Uv(-0.8f, V1, Seed + 2));
			// Chaleur debout : flammes basses au passage du front, puis simple air brûlant
			const float High = 26.f * Heat + 120.f * Fresh;
			const FLinearColor Flame = Lit(BSVfxMath::Mix(Look.Molten, Look.Hot, 0.6f), 0.45f * Heat + 1.3f * Fresh, View.Ref);
			Curtain(Glow, A, B, High, High * (0.8f + 0.4f * BSVfxMath::Hash(Seed + I, 13)), Flame, Flame, Seed + I, V0, V1);
		}
	}

	void DigBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float Strength, const FLinearColor& Hot)
	{
		const FVector P = At + UpAxis * 25.0;
		const FLinearColor Dirt(0.055f, 0.04f, 0.03f), Haze(0.05f, 0.042f, 0.036f);
		Sim.Burst(Open(Cfg.Bursts.Debris, 50.f), Emit(12.f * Strength, 1.f, 1.2f * Strength, 1.f, 60.f), P, UpAxis, Dirt);
		Sim.Burst(Open(Cfg.Bursts.Rock, 38.f), Emit(5.f * Strength, 0.8f, Strength, 1.f, 45.f), P, UpAxis, Cfg.Stone);
		Sim.Burst(Open(Cfg.Bursts.Smoke, 70.f), Emit(5.f * Strength, 1.f, 1.2f, 1.1f, 70.f, 0.75f), P + UpAxis * 20.0, UpAxis, Haze);
		Sim.Burst(Cfg.Bursts.Embers, Emit(9.f * Strength, 1.f, 1.f, 0.9f, 50.f), P, UpAxis, Hot);
		if (Strength > 1.f)
		{
			// Il ressort : la terre crache avant lui, c'est le signal de le punir
			Sim.Burst(Open(Cfg.Bursts.Sparks, 35.f), Emit(12.f, 0.9f, 1.f), P, UpAxis, Hot);
			Lamp(Sim, P + UpAxis * 40.0, Hot, 2.6f, 500.f, 0.35f);
		}
	}

	void TunnelTrail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FLinearColor& Hot)
	{
		const FVector P = At + UpAxis * 10.0;
		Sim.Burst(Open(Cfg.Bursts.Debris, 40.f), Emit(8.f, 0.75f, 1.5f, 0.9f, 45.f), P, UpAxis, FLinearColor(0.055f, 0.04f, 0.03f));
		Sim.Burst(Open(Cfg.Bursts.Smoke, 60.f), Emit(2.f, 0.6f, 1.2f, 0.9f, 30.f, 0.7f), P, UpAxis, FLinearColor(0.05f, 0.042f, 0.036f));
		Sim.Burst(Cfg.Bursts.Embers, Emit(4.f, 0.7f, 1.f, 0.8f, 35.f), P, UpAxis, Hot);
	}

	void FissureCrust(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSFissure& Zone, float Along)
	{
		Sim.Burst(Open(Cfg.Bursts.Debris, 30.f), Emit(3.f, 0.5f, 0.7f, 0.7f, Zone.HalfWidthCm * 0.5f),
			Zone.Origin + Zone.Dir * (Zone.LengthCm * Along) + UpAxis * 8.0, UpAxis, FLinearColor(0.055f, 0.04f, 0.03f));
	}

	void FissureErupt(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSFissure& Zone, const FFissureLook& Look)
	{
		const int32 Vents = FMath::Clamp(FMath::RoundToInt(Zone.LengthCm / 65.f), 4, 10);
		const FVector Side(-Zone.Dir.Y, Zone.Dir.X, 0.0);
		for (int32 I = 0; I < Vents; ++I)
		{
			const float T = (static_cast<float>(I) + 0.5f) / static_cast<float>(Vents);
			const float Delay = Zone.Rush * T;
			const float Sway = BSVfxMath::Hash(I, 21) - 0.5f;
			const FVector P = Zone.Origin + Zone.Dir * (Zone.LengthCm * T) + Side * (Zone.HalfWidthCm * 0.6f * Sway) + UpAxis * 5.0;
			FBSVfxTongue Jet;
			Jet.Base = P;
			Jet.HeightCm = 120.f + 80.f * BSVfxMath::Hash(I, 22);
			Jet.RadiusCm = 17.f + 7.f * BSVfxMath::Hash(I, 23);
			Jet.Lean = Zone.Dir * 0.25 + Side * (0.3f * Sway);
			Jet.Life = 0.34f + 0.12f * BSVfxMath::Hash(I, 24);
			Jet.Energy = 2.6f;
			Jet.DelayS = Delay;
			Jet.Ramp.Core = BSVfxMath::Mix(Look.Hot, FLinearColor(1.f, 0.8f, 0.45f), 0.5f);
			Jet.Ramp.Body = Look.Hot;
			Jet.Ramp.Deep = Look.Molten;
			Sim.Add(Jet);
			const FVector Up = UpAxis + Zone.Dir * 0.35;
			Sim.Burst(Open(Cfg.Bursts.Debris, 34.f), Emit(3.f, 1.05f, 1.2f, 1.f, 25.f, 1.f, Delay), P, Up, Cfg.Stone);
			Sim.Burst(Open(Cfg.Bursts.Sparks, 32.f), Emit(5.f, 0.8f, 1.f, 1.f, 20.f, 1.f, Delay), P, Up, Look.Hot);
			Sim.Burst(Cfg.Bursts.Embers, Emit(3.f, 0.9f, 1.f, 1.2f, 30.f, 1.f, Delay), P, UpAxis, Look.Hot);
			Sim.Burst(Open(Cfg.Bursts.Smoke, 40.f), Emit(1.f, 0.9f, 1.f, 1.3f, 20.f, 0.6f, Delay), P + UpAxis * 30.0, UpAxis, FLinearColor(0.045f, 0.036f, 0.032f));
		}
		Lamp(Sim, Zone.Origin + Zone.Dir * (Zone.LengthCm * 0.3f) + UpAxis * 60.0, Look.Hot, 3.2f, 620.f, 0.4f);
		Lamp(Sim, Zone.Origin + Zone.Dir * (Zone.LengthCm * 0.8f) + UpAxis * 60.0, Look.Hot, 3.2f, 620.f, 0.45f, Zone.Rush * 0.7f);
	}

	// --- Soigneur ----------------------------------------------------------------------------------------------------

	void HealColumn(FBSVfxMesh& Glow, const FVector& Top, float K, float Scale, const FView& View, const FLinearColor& Color)
	{
		// Un phare : on le voit au-dessus de la mêlée, il dit « soin en cours » avant que le soin parte
		const float High = 260.f * Scale;
		const FVector Tip = Top + UpAxis * High;
		Ribbon(Glow, Top, Tip, 7.f * Scale, 24.f * Scale, View.Camera, Lit(Color, 0.15f + 0.85f * K, View.Ref), Lit(Color, 0.02f, View.Ref), 2);
		Ribbon(Glow, Top, Top + UpAxis * (High * 0.8f), 2.f * Scale, 5.f * Scale, View.Camera, Lit(Color, 0.35f + 1.8f * K, View.Ref), Lit(Color, 0.f, View.Ref), -1);
		// Halo de la lanterne : croix d'éclats fine, pas une boule
		for (int32 I = 0; I < 6; ++I)
		{
			const float A = Pi2 * static_cast<float>(I) / 6.f + View.TimeS * 0.6f;
			const FVector To = (Top - View.Camera).GetSafeNormal();
			FVector U, V;
			BSVfxMath::Basis(To, U, V);
			const FVector D = U * FMath::Cos(A) + V * FMath::Sin(A);
			const float Long = (22.f + 38.f * K) * Scale * (I % 2 == 0 ? 1.f : 0.6f);
			Ribbon(Glow, Top + D * (6.f * Scale), Top + D * Long, 2.4f * Scale, 0.3f, View.Camera, Lit(Color, 0.5f + 1.4f * K, View.Ref), Lit(Color, 0.f, View.Ref), -1);
		}
	}

	void HealFilament(FBSVfxMesh& Glow, const FVector& From, const FVector& To, float K, const FView& View, const FLinearColor& Color)
	{
		const FVector Run = To - From;
		if (Run.Size() < 5.0)
		{
			return;
		}
		constexpr int32 Steps = 16;
		FVector U, V;
		BSVfxMath::Basis(Run.GetSafeNormal(), U, V);
		auto Point = [&](float T, float Phase)
		{
			const float Belly = FMath::Sin(T * Pi2 * 0.5f);
			const float A = T * Pi2 * 1.5f - View.TimeS * 5.f + Phase;
			return From + Run * T + UpAxis * (55.f * Belly) + (U * FMath::Cos(A) + V * FMath::Sin(A)) * (11.f * Belly);
		};
		for (int32 Strand = 0; Strand < 2; ++Strand)
		{
			for (int32 I = 0; I < Steps; ++I)
			{
				const float T0 = static_cast<float>(I) / Steps, T1 = static_cast<float>(I + 1) / Steps;
				// Le filament pousse de la lanterne vers l'allié pendant la préparation
				const float Grown = FMath::Clamp(K * 2.2f - T0 * 1.2f, 0.f, 1.f);
				// Perles de vie : elles filent vers celui qui sera soigné
				const float Bead = FMath::Pow(FMath::Max(0.f, FMath::Sin((T0 * 3.f - View.TimeS * 1.8f) * Pi2)), 6.f);
				const float E = (0.25f + 0.7f * K + 1.6f * Bead * K) * Grown * (Strand == 0 ? 1.f : 0.6f);
				const float R = (Strand == 0 ? 4.5f : 3.f) * (0.7f + 0.5f * K) + 4.f * Bead;
				const FLinearColor C = Lit(Color, E, View.Ref);
				Ribbon(Glow, Point(T0, Strand * 3.14f), Point(T1, Strand * 3.14f), R, R, View.Camera, C, C, -1);
			}
		}
	}

	void HealBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, bool bLantern, const FLinearColor& Color)
	{
		Sim.Burst(Cfg.Bursts.Embers, Emit(bLantern ? 12.f : 18.f, 1.1f, 1.2f, 1.2f, bLantern ? 10.f : 40.f), At, UpAxis, Color);
		Sim.Burst(Cfg.Bursts.Flare, Emit(1.f, 1.f, bLantern ? 1.5f : 1.1f), At, UpAxis, Color);
		Lamp(Sim, At, Color, bLantern ? 3.f : 1.6f, bLantern ? 650.f : 320.f, 0.45f);
		if (bLantern)
		{
			return;
		}
		// Le corps soigné : trois filets nacrés qui montent autour de lui
		for (int32 I = 0; I < 3; ++I)
		{
			const float A = Pi2 * static_cast<float>(I) / 3.f + 0.4f;
			FBSVfxTongue Rise;
			Rise.Base = At + FVector(FMath::Cos(A), FMath::Sin(A), 0.0) * 34.0 - UpAxis * 80.0;
			Rise.HeightCm = 150.f;
			Rise.RadiusCm = 7.f;
			Rise.Life = 0.55f;
			Rise.Energy = 1.6f;
			Rise.DelayS = 0.05f * static_cast<float>(I);
			Rise.Ramp.Core = Rise.Ramp.Body = Color;
			Rise.Ramp.Deep = BSVfxMath::Mix(Color, FLinearColor(0.1f, 0.35f, 0.3f), 0.6f);
			Sim.Add(Rise);
		}
	}

	// --- Volant ------------------------------------------------------------------------------------------------------

	void DiveLine(FBSVfxMesh& Glow, const FVector& From, const FVector& Tip, float K, const FView& View, const FLinearColor& Color, const FDiveLook& Look)
	{
		const FVector Run = Tip - From;
		const double Far = Run.Size();
		if (Far < 20.0)
		{
			return;
		}
		const FVector Dir = Run / Far;
		const float Pulse = 0.85f + 0.15f * FMath::Sin(View.TimeS * 22.f);
		const float E = (0.12f + Look.LineAlpha * K) * Pulse;
		const float Wide = 0.6f + 0.8f * K;
		Ribbon(Glow, From, Tip, Look.LineRadius * Wide, Look.TipRadius * Wide, View.Camera, Lit(Color, E * 0.5f, View.Ref), Lit(Color, E * 1.6f, View.Ref), 4);
		Ribbon(Glow, From, Tip, 1.5f, 1.5f + 1.5f * K, View.Camera, Lit(Color, E, View.Ref), Lit(Color, E * 3.f, View.Ref), -1);
		// Chevrons : la direction et l'urgence se lisent sans regarder le Volant
		constexpr int32 Marks = 5;
		for (int32 I = 0; I < Marks; ++I)
		{
			const float T = BSVfxMath::Wrap(static_cast<float>(I) / Marks + View.TimeS * (0.5f + 1.3f * K), 1.f);
			const FVector P = From + Run * T;
			const FVector Side = FVector::CrossProduct(Dir, View.Camera - P).GetSafeNormal();
			const float Size = (10.f + 9.f * K) * (1.f - 0.35f * T);
			const FLinearColor C = Lit(Color, (0.5f + 2.2f * K) * FMath::Sin(T * Pi2 * 0.5f), View.Ref);
			for (int32 S = -1; S <= 1; S += 2)
			{
				Ribbon(Glow, P + Dir * Size, P + Side * (Size * static_cast<float>(S)) - Dir * (Size * 0.4f), 2.6f, 0.8f, View.Camera, C, BSVfxMath::WithAlpha(C, C.A * 0.4f), -1);
			}
		}
	}

	void DiveStreak(FBSVfxMesh& Glow, const FVector& From, const FVector& Body, float Fade, const FView& View, const FLinearColor& Color, const FDiveLook& Look)
	{
		if (Fade <= 0.f || (Body - From).Size() < 5.0)
		{
			return;
		}
		const FLinearColor Tail = Lit(Color, 0.f, View.Ref), Head = Lit(Color, 1.5f * Fade, View.Ref);
		Ribbon(Glow, From, Body, Look.StreakRadius * 0.2f, Look.StreakRadius, View.Camera, Tail, Head, 1);
		Ribbon(Glow, From, Body, 1.f, Look.StreakRadius * 0.28f, View.Camera, Tail, Lit(BSVfxMath::Mix(Color, FLinearColor(1.f, 0.7f, 0.5f), 0.5f), 2.4f * Fade, View.Ref), -1);
		// Bouts d'ailes : deux filets qui donnent l'envergure et la vitesse
		const FVector Dir = (Body - From).GetSafeNormal();
		const FVector Side(-BSVfxMath::Flat(Dir).Y, BSVfxMath::Flat(Dir).X, 0.0);
		const double Long = FMath::Min((Body - From).Size(), 320.0);
		for (int32 S = -1; S <= 1; S += 2)
		{
			const FVector Tip = Body + Side * (95.0 * S);
			Ribbon(Glow, Tip - Dir * Long, Tip, 0.5f, 3.f, View.Camera, Tail, Lit(Color, 0.9f * Fade, View.Ref), -1);
		}
	}

	void DiveStart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir)
	{
		Sim.Burst(Open(Cfg.Bursts.Smoke, 55.f), Emit(5.f, 1.1f, 0.9f, 0.6f, 60.f, 0.45f), At, Dir * -1.0, FLinearColor(0.09f, 0.08f, 0.08f));
	}

	void DiveLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, const FLinearColor& Color, float Strength)
	{
		const FVector P = At + UpAxis * 12.0;
		const FVector Out = BSVfxMath::Flat(Dir) + UpAxis * 0.8;
		Sim.Burst(Open(Cfg.Bursts.Smoke, 80.f), Emit(9.f * Strength, 1.5f, 1.1f, 1.f, 50.f, 0.75f), P, UpAxis * 0.5 + BSVfxMath::Flat(Dir) * 0.5, FLinearColor(0.07f, 0.062f, 0.055f));
		Sim.Burst(Open(Cfg.Bursts.Debris, 48.f), Emit(14.f * Strength, 1.f, 1.1f, 1.f, 40.f), P, Out, Cfg.Stone);
		Sim.Burst(Open(Cfg.Bursts.Rock, 40.f), Emit(4.f * Strength, 0.7f, 0.9f, 1.f, 30.f), P, Out, Cfg.Stone);
		if (Strength < 1.f)
		{
			return; // un corps qui tombe : poussière et gravats, ni éclat ni cratère
		}
		Sim.Burst(Open(Cfg.Bursts.Sparks, 45.f), Emit(12.f, 0.9f, 1.f, 1.f, 20.f), P, Out, Color);
		Lamp(Sim, P + UpAxis * 30.0, Color, 1.8f, 420.f, 0.25f);
		FBSVfxCrater Mark;
		Mark.At = At;
		Mark.RadiusCm = 85.f;
		Mark.YawDeg = FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(Dir.Y, Dir.X)));
		Mark.Life = 4.f;
		Mark.Alpha = 0.5f;
		Sim.Add(Mark);
	}
}
