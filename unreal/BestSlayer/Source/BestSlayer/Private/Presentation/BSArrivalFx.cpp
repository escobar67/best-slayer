#include "Presentation/BSArrivalFx.h"

#include "Vfx/BSVfxRecipes.h"

namespace BSArrivalFxDetail
{
	const FVector UpAxis(0, 0, 1);
	const FVector2D Crisp(0.0, -1.0);
	constexpr double MeterCm = 100.0;
	constexpr float Golden = 2.39996f;
	constexpr float TwoPi = 6.2831853f;

	FBSVfxEmit Make(float Count, float Speed = 1.f, float Size = 1.f, float Life = 1.f, float RadiusCm = 0.f, float Alpha = 1.f)
	{
		FBSVfxEmit E;
		E.Count = FMath::Max(FMath::RoundToInt(Count), 1);
		E.Speed = Speed;
		E.Size = Size;
		E.Life = Life;
		E.Radius = RadiusCm;
		E.Alpha = Alpha;
		return E;
	}

	FBSVfxBurst Spread(const FBSVfxBurst& Base, float Deg)
	{
		FBSVfxBurst B = Base;
		B.SpreadDeg = Deg;
		return B;
	}

	void Flash(FBSVfxSim& Sim, const FVector& At, const FLinearColor& Color, float Energy, float RangeCm, float LifeS)
	{
		FBSVfxLight Lamp;
		Lamp.At = At;
		Lamp.Color = Color;
		Lamp.Energy = Energy;
		Lamp.RangeCm = RangeCm;
		Lamp.Life = LifeS;
		Lamp.Rise = 0.03f;
		Sim.Add(Lamp);
	}

	/** Coordonnée d'un bruit déchiré : travers −1 à 1, long 0 à 1, graine 0 à 7. */
	FVector2D Torn(float Across, float Along, int32 Seed)
	{
		return FVector2D(Across, FMath::Clamp(Along, 0.f, 0.999f) + 10.f * static_cast<float>(1 + Seed % 8));
	}

	FLinearColor Lum(const FLinearColor& C, float Energy, float Ref)
	{
		return BSVfxMath::WithAlpha(C, Energy / FMath::Max(Ref, 0.01f));
	}
}

namespace BSArrivalFx
{
	using namespace BSArrivalFxDetail;

	// --- Porte de forge ---------------------------------------------------------------------------------------------

	void DoorStrike(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Look, const FBSDoorFrame& Door, int32 Index)
	{
		const float K = 1.f + 0.45f * static_cast<float>(Index);
		const FLinearColor Dust = Look.Color(TEXT("dust_color"));
		const FVector Fwd = Door.Out;
		for (int32 J = 0; J < 3; ++J)
		{
			const float A = static_cast<float>(Index * 3 + J) * Golden;
			const float X = FMath::Sin(A) * 2.4f;
			Sim.Burst(Spread(Cfg.Bursts.Smoke, 30.f), Make(3.f * K, 0.5f, 0.9f, 1.8f, 60.f, 0.8f), Door.At(X, 0.6f, 9.5f), Fwd * 0.4 - UpAxis, Dust);
			Sim.Burst(Cfg.Bursts.Debris, Make(6.f * K, 0.6f, 1.2f), Door.At(X * 0.8f, 0.4f, 8.f + FMath::Cos(A) * 1.5f), Fwd - UpAxis * 0.3, Cfg.Stone);
		}
		Sim.Burst(Cfg.Bursts.Scrap, Make(6.f * K, 0.8f, 1.4f), Door.At(0.f, 0.4f, 3.6f), Fwd + UpAxis * 0.3, Cfg.Metal);
		const FLinearColor Hot = BSVfxMath::HexToLinear(TEXT("#FFB45A"), FLinearColor(1.f, 0.45f, 0.1f));
		for (int32 S = -1; S <= 1; S += 2)
		{
			for (int32 H = 0; H < 2; ++H)
			{
				Sim.Burst(Cfg.Bursts.Sparks, Make(5.f * K, 0.7f, 1.2f), Door.At(3.18f * static_cast<float>(S), 0.3f, H == 0 ? 1.4f : 5.f),
					Fwd - Door.Across() * static_cast<double>(S), Hot);
			}
		}
		// La fente crache un trait d'étincelles vers la cour
		Sim.Burst(Spread(Cfg.Bursts.Sparks, 18.f), Make(8.f * K, 0.9f, 1.3f), Door.At(0.f, 0.3f, 3.2f), Fwd + UpAxis * 0.15, Hot);
	}

	void DoorBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Look, const FBSDoorFrame& Door)
	{
		const FVector Fwd = Door.Out;
		const FLinearColor Hot = BSVfxMath::HexToLinear(TEXT("#FFB45A"), FLinearColor(1.f, 0.45f, 0.1f));
		const FLinearColor Steam = Look.Color(TEXT("steam_color"));
		const FLinearColor Forge = Look.Color(TEXT("glow_color"));
		Sim.Burst(Cfg.Bursts.Scrap, Make(22.f, 1.5f, 1.9f, 1.2f, 120.f), Door.At(0.f, 0.6f, 3.f), Fwd + UpAxis * 0.5, Cfg.Metal);
		Sim.Burst(Cfg.Bursts.Sparks, Make(44.f, 1.4f, 1.5f, 1.3f, 60.f), Door.At(0.f, 0.4f, 3.3f), Fwd, Hot);
		for (int32 K = 0; K < 3; ++K)
		{
			Sim.Burst(Spread(Cfg.Bursts.Smoke, 40.f), Make(9.f, 2.2f, 1.5f, 2.f, 90.f, 0.7f),
				Door.At(static_cast<float>(K - 1) * 1.8f, 0.4f, 1.2f + static_cast<float>(K) * 1.6f), Fwd + UpAxis * 0.25, Steam);
		}
		Sim.Burst(Spread(Cfg.Bursts.Embers, 70.f), Make(28.f, 2.f, 1.4f, 1.8f, 150.f), Door.At(0.f, 0.5f, 4.f), Fwd, Forge);
		Flash(Sim, Door.At(0.f, 1.6f, 3.5f), Forge, 9.f, 1800.f, 0.35f);
	}

	void DoorLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Look, const FVector& Hinge, const FVector& Tip)
	{
		const FLinearColor Dust = Look.Color(TEXT("dust_color"));
		for (int32 K = 0; K < 5; ++K)
		{
			const FVector P = Hinge + (Tip - Hinge) * (static_cast<double>(K) / 4.0);
			const float A = static_cast<float>(K) * Golden;
			const FVector D(FMath::Cos(A), FMath::Sin(A), 0.0);
			Sim.Burst(Spread(Cfg.Bursts.Smoke, 70.f), Make(8.f, 1.8f, 1.2f, 1.4f, 90.f), P + UpAxis * 10.0, D + UpAxis * 0.4, Dust);
			Sim.Burst(Cfg.Bursts.Debris, Make(10.f, 1.f, 1.5f, 1.f, 70.f), P + UpAxis * 10.0, UpAxis + D * 0.5, Cfg.Stone);
		}
	}

	// --- Saut géant -------------------------------------------------------------------------------------------------

	void LeapGust(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Ground)
	{
		const FLinearColor Dust = Arrival.Color(TEXT("dust_color"));
		for (int32 J = 0; J < 8; ++J)
		{
			const float A = (static_cast<float>(J) + 0.6f * BSVfxMath::Hash(J, 11)) * TwoPi / 8.f;
			const FVector D(FMath::Cos(A), FMath::Sin(A), 0.0);
			Sim.Burst(Cfg.Bursts.Smoke, Make(Arrival.N(TEXT("gust_dust"), 4.f), 1.8f, 0.8f, 0.9f), Ground + D * 250.0 + UpAxis * 10.0, D + UpAxis * 0.15, Dust);
		}
	}

	void LeapImpact(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Ground)
	{
		const FBSVfxSignature& Look = Cfg.SignatureOf(TEXT("mere_crachat"));
		const FLinearColor Dust = Arrival.Color(TEXT("dust_color"));
		const FLinearColor Stone = Arrival.Color(TEXT("debris_color"));
		const FLinearColor Slime = Arrival.Color(TEXT("slime_color"));
		BSVfxRecipes::BossDisc(Sim, Cfg, Look, Ground, 700.f, true);
		const float Reach = Arrival.N(TEXT("shock_radius_m"), 16.f);
		for (int32 J = 0; J < 8; ++J)
		{
			const float A = (static_cast<float>(J) + 0.5f * BSVfxMath::Hash(J, 12)) * TwoPi / 8.f;
			const FVector D(FMath::Cos(A), FMath::Sin(A), 0.0);
			Sim.Burst(Cfg.Bursts.Debris, Make(Arrival.N(TEXT("land_debris"), 16.f) * 0.7f, 2.2f, 2.6f, 1.5f, 120.f), Ground + D * 260.0 + UpAxis * 20.0, UpAxis + D * 0.7, Stone);
			Sim.Burst(Cfg.Bursts.Smoke, Make(Arrival.N(TEXT("land_dust"), 10.f) * 0.8f, 3.4f, 2.6f, 1.7f, 180.f, 0.8f), Ground + D * 340.0 + UpAxis * 25.0, D + UpAxis * 0.25, Dust);
			// L'onde d'air court au ras du sol jusqu'à sa portée : bouffées de plus en plus loin et tard, jamais un anneau
			for (int32 Ring = 1; Ring <= 3; ++Ring)
			{
				const float Share = (static_cast<float>(Ring) + 0.6f * BSVfxMath::Hash(J * 4 + Ring, 13)) / 3.6f;
				FBSVfxEmit Far = Make(3.f, 2.2f, 2.f, 1.1f, 120.f, 0.7f * (1.25f - Share));
				Far.DelayS = Arrival.N(TEXT("shock_life_s"), 0.9f) * Share * 0.6f;
				Sim.Burst(Cfg.Bursts.Smoke, Far, Ground + D * (static_cast<double>(Reach * Share) * MeterCm) + UpAxis * 15.0, D + UpAxis * 0.1, Dust);
			}
		}
		for (int32 J = 0; J < 5; ++J)
		{
			const float A = static_cast<float>(J) * TwoPi / 5.f + 0.7f;
			const FVector D(FMath::Cos(A), FMath::Sin(A), 0.0);
			Sim.Burst(Spread(Cfg.Bursts.Sparks, 30.f), Make(Arrival.N(TEXT("land_slime"), 10.f), 2.f, 2.6f, 1.2f, 160.f), Ground + UpAxis * 120.0, UpAxis * 0.8 + D, Slime);
		}
		Sim.Burst(Spread(Cfg.Bursts.Smoke, 25.f), Make(12.f, 4.5f, 2.4f, 1.8f, 260.f, 0.6f), Ground + UpAxis * 40.0, UpAxis, Dust);
		Flash(Sim, Ground + UpAxis * 150.0, Arrival.Color(TEXT("flash_color")), Arrival.N(TEXT("flash_energy"), 6.f),
			Arrival.N(TEXT("flash_range_m"), 14.f) * 100.f, Arrival.N(TEXT("flash_fade_s"), 0.6f));
	}

	// --- Sortie de terre --------------------------------------------------------------------------------------------

	/** Dalle qui se soulève, tient, puis retombe. */
	void HeavedSlab(FBSVfxSim& Sim, const FVector& At, const FVector& Out, float SizeCm, float HoldS, const FLinearColor& Stone)
	{
		FBSVfxSpike P;
		P.Base = At;
		P.Dir = (Out * 0.85 + UpAxis).GetSafeNormal();
		P.HeightCm = SizeCm;
		P.WidthCm = SizeCm * 0.95f;
		P.Rise = 0.07f;
		P.Hold = HoldS;
		P.Fall = 0.5f;
		P.bSolid = true;
		P.Color = Stone;
		Sim.Add(P);
	}

	void GroundPulse(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Ground, int32 Index, float K)
	{
		const FLinearColor Dust = Arrival.Color(TEXT("dust_color"));
		const FLinearColor Stone = Arrival.Color(TEXT("debris_color"));
		const FBSVfxSignature& Look = Cfg.SignatureOf(TEXT("contremaitre"));
		const float Reach = Arrival.N(TEXT("ring_m"), 2.8f) * 100.f * (0.6f + 0.4f * K);
		Sim.FloorZ = static_cast<float>(Ground.Z);
		for (int32 J = 0; J < 4; ++J)
		{
			const float A = static_cast<float>(Index * 4 + J) * Golden;
			const FVector D(FMath::Cos(A), FMath::Sin(A), 0.0);
			const FVector At = Ground + D * static_cast<double>(Reach * (0.55f + 0.45f * BSVfxMath::Hash(Index * 4 + J, 21)));
			HeavedSlab(Sim, At, D, FMath::Lerp(22.f, 80.f, K) * (0.7f + 0.6f * BSVfxMath::Hash(Index * 4 + J, 22)), 0.35f, Stone);
			Sim.Burst(Cfg.Bursts.Smoke, Make(Arrival.N(TEXT("pulse_dust"), 3.f) * (0.4f + 0.6f * K), 0.8f, 1.f + 0.6f * K, 1.2f, 60.f), At + UpAxis * 12.0, UpAxis + D * 0.4, Dust);
			Sim.Burst(Cfg.Bursts.Debris, Make(Arrival.N(TEXT("pulse_debris"), 6.f) * 0.5f * (0.4f + 0.6f * K), 0.7f + 0.5f * K, 1.2f, 1.f, 40.f), At + UpAxis * 12.0, UpAxis, Stone);
		}
		Sim.Burst(Cfg.Bursts.Embers, Make(Arrival.N(TEXT("pulse_embers"), 8.f) * K, 1.2f, 1.f, 1.2f, 180.f), Ground + UpAxis * 20.0, UpAxis, Look.Ember);
		Flash(Sim, Ground + UpAxis * 60.0, Look.Light, Arrival.N(TEXT("light_energy"), 2.5f) * K, Arrival.N(TEXT("light_range_m"), 9.f) * 100.f, 0.35f);
	}

	void GroundBreak(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Ground)
	{
		const FLinearColor Dust = Arrival.Color(TEXT("dust_color"));
		const FLinearColor Stone = Arrival.Color(TEXT("debris_color"));
		const FBSVfxSignature& Look = Cfg.SignatureOf(TEXT("contremaitre"));
		BSVfxRecipes::BossDisc(Sim, Cfg, Look, Ground, 480.f, true);
		const float Reach = Arrival.N(TEXT("shock_radius_m"), 11.f);
		for (int32 J = 0; J < 9; ++J)
		{
			const float A = (static_cast<float>(J) + 0.7f * BSVfxMath::Hash(J, 23)) * TwoPi / 9.f;
			const FVector D(FMath::Cos(A), FMath::Sin(A), 0.0);
			HeavedSlab(Sim, Ground + D * (230.0 + 130.0 * static_cast<double>(BSVfxMath::Hash(J, 24))), D, FMath::Lerp(70.f, 150.f, BSVfxMath::Hash(J, 25)), 1.1f, Stone);
			Sim.Burst(Cfg.Bursts.Debris, Make(Arrival.N(TEXT("reveal_debris"), 14.f) * 0.5f, 1.9f, 2.f, 1.4f, 90.f), Ground + D * 200.0 + UpAxis * 25.0, UpAxis + D * 0.6, Stone);
			// L'air chassé court au ras du sol, par bouffées de plus en plus loin : jamais un anneau
			for (int32 Step = 1; Step <= 2; ++Step)
			{
				const float Share = (static_cast<float>(Step) + 0.5f * BSVfxMath::Hash(J * 3 + Step, 26)) / 2.6f;
				FBSVfxEmit Far = Make(2.f, 1.8f, 1.6f, 1.1f, 110.f, 0.7f * (1.25f - Share));
				Far.DelayS = Arrival.N(TEXT("shock_life_s"), 0.75f) * Share * 0.6f;
				Sim.Burst(Cfg.Bursts.Smoke, Far, Ground + D * static_cast<double>(Reach * Share * 100.f) + UpAxis * 15.0, D + UpAxis * 0.1, Dust);
			}
		}
		Sim.Burst(Spread(Cfg.Bursts.Smoke, 30.f), Make(Arrival.N(TEXT("reveal_dust"), 8.f), 3.6f, 2.2f, 1.7f, 220.f, 0.6f), Ground + UpAxis * 40.0, UpAxis, Dust);
		Sim.Burst(Spread(Cfg.Bursts.Embers, 60.f), Make(Arrival.N(TEXT("reveal_embers"), 20.f), 2.4f, 1.3f, 1.6f, 200.f), Ground + UpAxis * 60.0, UpAxis, Look.Ember);
		Flash(Sim, Ground + UpAxis * 200.0, Look.Light, Arrival.N(TEXT("light_flash"), 9.f), Arrival.N(TEXT("light_range_m"), 9.f) * 150.f, Arrival.N(TEXT("light_fade_s"), 0.8f));
	}

	// --- Très grande Faille -----------------------------------------------------------------------------------------

	void RiftTremor(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Foot, const FVector& Side, float K)
	{
		const double Reach = static_cast<double>(Arrival.N(TEXT("dust_spread_m"), 3.5f) * (0.5f + 0.5f * K)) * MeterCm;
		for (int32 S = -1; S <= 1; S += 2)
		{
			const FVector P = Foot + Side * (Reach * S) + UpAxis * 10.0;
			Sim.Burst(Cfg.Bursts.Smoke, Make(Arrival.N(TEXT("tremor_dust"), 4.f) * (0.4f + K), 0.9f, 1.1f, 1.4f, 80.f), P, UpAxis + Side * (0.4 * S), Arrival.Color(TEXT("dust_color")));
			Sim.Burst(Cfg.Bursts.Debris, Make(Arrival.N(TEXT("tremor_debris"), 5.f) * (0.4f + K), 0.8f, 1.2f, 1.f, 80.f), P, UpAxis, Arrival.Color(TEXT("debris_color")));
		}
	}

	void RiftEmerge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Foot, const FVector& Toward)
	{
		const FLinearColor Violet = Arrival.Color(TEXT("color"));
		const FVector Heart = Foot + UpAxis * 350.0;
		Sim.Burst(Cfg.Bursts.Sparks, Make(48.f, 1.3f, 1.7f, 1.5f, 160.f), Heart, Toward + UpAxis * 0.2, Violet);
		Sim.Burst(Spread(Cfg.Bursts.Embers, 80.f), Make(30.f, 2.4f, 1.6f, 1.8f, 220.f), Heart, Toward, Violet);
		Sim.Burst(Cfg.Bursts.Smoke, Make(10.f, 2.2f, 1.6f, 1.4f, 200.f, 0.7f), Foot + UpAxis * 30.0, Toward + UpAxis * 0.2, Arrival.Color(TEXT("dust_color")));
		Sim.Burst(Cfg.Bursts.Flare, Make(1.f, 1.f, Arrival.N(TEXT("portal.flash_size"), 14.f) * 0.6f, 1.6f), Heart, UpAxis, Violet);
		Flash(Sim, Heart + Toward * 200.0, Violet, Arrival.N(TEXT("portal.light_energy"), 6.f) * 1.6f, 1800.f, 0.4f);
	}

	// --- Assemblage du Grand Recycleur ------------------------------------------------------------------------------

	void ScrapWait(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& At)
	{
		Sim.Burst(Cfg.Bursts.Sparks, Make(2.f, 0.5f, 0.8f, 0.7f, 50.f), At + UpAxis * 25.0, UpAxis, Arrival.Color(TEXT("spark_color")));
		Sim.Burst(Cfg.Bursts.Smoke, Make(1.f, 0.4f, 0.6f, 0.8f, 60.f, 0.5f), At + UpAxis * 8.0, UpAxis, Cfg.Stone);
	}

	void ScrapLift(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& At, bool bBig)
	{
		const float K = bBig ? 1.8f : 1.f;
		Sim.Burst(Spread(Cfg.Bursts.Smoke, 75.f), Make(4.f * K, 1.4f, 0.9f * K, 1.2f, 70.f * K, 0.8f), At + UpAxis * 10.0, UpAxis, Cfg.Stone);
		Sim.Burst(Cfg.Bursts.Debris, Make(5.f * K, 0.9f, K, 1.f, 60.f * K), At + UpAxis * 15.0, UpAxis, Cfg.Stone);
		Sim.Burst(Cfg.Bursts.Sparks, Make(6.f * K, 0.8f, 1.1f, 1.f, 40.f), At + UpAxis * 40.0, UpAxis, Arrival.Color(TEXT("spark_color")));
	}

	void ScrapTrail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& At)
	{
		Sim.Burst(Spread(Cfg.Bursts.Embers, 80.f), Make(1.f, 0.4f, 1.1f, 0.8f, 30.f), At, UpAxis * -1.0, Arrival.Color(TEXT("glow_color")));
	}

	void ScrapSnap(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& At, const FVector& Out, bool bBig)
	{
		const float K = bBig ? 2.f : 1.f;
		const FLinearColor Hot = Arrival.Color(TEXT("spark_color"));
		Sim.Burst(Cfg.Bursts.Sparks, Make(Arrival.N(TEXT("snap_sparks"), 14.f) * K, 1.f, 1.2f, 1.f, 20.f), At, Out + UpAxis * 0.4, Hot);
		Sim.Burst(Cfg.Bursts.Scrap, Make(2.f * K, 0.7f, 0.9f), At, Out + UpAxis * 0.3, Cfg.Metal);
		Sim.Burst(Cfg.Bursts.Flare, Make(1.f, 1.f, Arrival.N(TEXT("snap_flare_m"), 1.6f) * (bBig ? 1.4f : 1.f), 0.5f), At, Out, Hot);
	}

	void PartSet(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& At)
	{
		const FLinearColor Glow = Arrival.Color(TEXT("glow_color"));
		Sim.Burst(Spread(Cfg.Bursts.Sparks, 85.f), Make(10.f, 0.8f, 1.f, 0.8f, 60.f), At, UpAxis, Arrival.Color(TEXT("spark_color")));
		Sim.Burst(Spread(Cfg.Bursts.Smoke, 85.f), Make(2.f, 0.7f, 0.8f, 1.f, 60.f, 0.35f), At, UpAxis, Arrival.Color(TEXT("steam_color")));
		Flash(Sim, At, Glow, Arrival.N(TEXT("flash_energy"), 3.f) * 0.6f, 600.f, 0.25f);
	}

	void Join(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Feet)
	{
		const FLinearColor Steam = Arrival.Color(TEXT("steam_color"));
		const FLinearColor Glow = Arrival.Color(TEXT("glow_color"));
		const double Tall = static_cast<double>(Arrival.N(TEXT("body_height_m"), 4.6f)) * MeterCm;
		const float Puffs = Arrival.N(TEXT("steam_count"), 26.f) / 6.f;
		for (int32 J = 0; J < 6; ++J)
		{
			// Jets rasants par les jointures, à des hauteurs différentes : la pression s'échappe, pas une couronne
			const float A = static_cast<float>(J) * Golden;
			const FVector D(FMath::Cos(A), FMath::Sin(A), 0.0);
			const FVector From = Feet + D * 90.0 + UpAxis * (Tall * (0.2 + 0.12 * static_cast<double>(J)));
			Sim.Burst(Spread(Cfg.Bursts.Smoke, 16.f), Make(Puffs, 3.2f, 1.1f, 1.3f, 20.f, 0.75f), From, D + UpAxis * 0.15, Steam);
			Sim.Burst(Cfg.Bursts.Sparks, Make(5.f, 1.1f, 1.2f, 1.f, 20.f), From, D + UpAxis * 0.4, Arrival.Color(TEXT("spark_color")));
			Sim.Burst(Cfg.Bursts.Smoke, Make(3.f, 2.f, 1.6f, 1.4f, 80.f, 0.7f), Feet + D * 160.0 + UpAxis * 12.0, D + UpAxis * 0.15, Cfg.Stone);
		}
		const FVector Heart = Feet + UpAxis * (Tall * 0.6);
		Sim.Burst(Cfg.Bursts.Flare, Make(1.f, 1.f, 3.2f, 1.f), Heart, UpAxis, Glow);
		Flash(Sim, Heart, Glow, Arrival.N(TEXT("flash_energy"), 3.f), Arrival.N(TEXT("flash_range"), 10.f) * 100.f, 0.5f);
	}

	void ScrapLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Scraps, const FVector& At)
	{
		Sim.Burst(Spread(Cfg.Bursts.Smoke, 80.f), Make(Scraps.N(TEXT("land_dust"), 8.f), 1.6f, 1.2f, 1.4f, 90.f), At + UpAxis * 15.0, UpAxis, Scraps.Color(TEXT("dust_color")));
		Sim.Burst(Cfg.Bursts.Sparks, Make(Scraps.N(TEXT("land_sparks"), 10.f), 0.9f, 1.1f, 1.f, 50.f), At + UpAxis * 40.0, UpAxis, Scraps.Color(TEXT("spark_color")));
		Sim.Burst(Cfg.Bursts.Debris, Make(8.f, 1.f, 1.3f, 1.f, 80.f), At + UpAxis * 15.0, UpAxis, Cfg.Stone);
	}

	void SawSparks(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Saw, const FVector& At, const FVector& Along, int32 Count, bool bBurst)
	{
		const FLinearColor Hot = Saw.Color(TEXT("spark_color"));
		Sim.Burst(Spread(Cfg.Bursts.Sparks, Saw.N(TEXT("stream.spread_deg"), 24.f)), Make(static_cast<float>(Count), bBurst ? 1.3f : 0.9f, bBurst ? 1.3f : 0.9f, 0.8f, 10.f), At, Along, Hot);
		if (bBurst)
		{
			Flash(Sim, At, Saw.Color(TEXT("stream.light_color")), Saw.N(TEXT("stream.light_energy"), 1.6f), Saw.N(TEXT("stream.light_range_m"), 2.6f) * 100.f, 0.18f);
		}
	}

	// --- Décors de lumière ------------------------------------------------------------------------------------------

	void DrawSawBlur(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Saw, const FSawDisc& Disc, float EnergyRef)
	{
		if (Disc.Share <= 0.01f || !Saw.Json.BoolOr(TEXT("blur.enabled"), true))
		{
			return;
		}
		constexpr int32 Slices = 28;
		constexpr int32 Trails = 7;
		const float Alpha = Saw.N(TEXT("blur.alpha"), 0.7f) * Disc.Share;
		const FLinearColor Metal = Saw.Color(TEXT("blur.metal"));
		const FLinearColor Shine = Saw.Color(TEXT("blur.shine"));
		const float HotRim = Saw.N(TEXT("blur.hot_rim"), 0.45f);
		const FVector Axis = Disc.Axis.GetSafeNormal();
		const FVector U = FVector::CrossProduct(Axis, FMath::Abs(Axis.Z) < 0.9 ? UpAxis : FVector(1, 0, 0)).GetSafeNormal();
		const FVector V = FVector::CrossProduct(Axis, U);
		const FVector2D Middle(0.5, 0.5);
		for (int32 Face = 0; Face < 2; ++Face)
		{
			const FVector Hub = Disc.Center + Axis * static_cast<double>(Face == 0 ? Disc.FaceA : Disc.FaceB);
			const auto Rim = [&](float Angle, float Radius) { return Hub + (U * FMath::Cos(Angle) + V * FMath::Sin(Angle)) * static_cast<double>(Radius * Disc.RadiusCm); };
			// Voile de métal : moyeu net, dents fondues en une couronne plus dense
			const float Radii[] = {0.2f, 0.42f, 0.8f, 1.f};
			const float Veil[] = {0.f, 0.55f, 0.9f, 0.f};
			for (int32 I = 0; I < Slices; ++I)
			{
				const float A0 = TwoPi * static_cast<float>(I) / static_cast<float>(Slices);
				const float A1 = TwoPi * static_cast<float>(I + 1) / static_cast<float>(Slices);
				for (int32 B = 0; B < 3; ++B)
				{
					const FLinearColor In = BSVfxMath::WithAlpha(Metal, Alpha * Veil[B]);
					const FLinearColor Out = BSVfxMath::WithAlpha(Metal, Alpha * Veil[B + 1]);
					Dust.Quad(Rim(A0, Radii[B]), Rim(A1, Radii[B]), Rim(A1, Radii[B + 1]), Rim(A0, Radii[B + 1]), In, In, Out, Out, Middle, Middle, Middle, Middle);
				}
			}
			// Traînées qui filent dans le sens de rotation : tête vive, queue qui s'efface ; la dernière est le bord chauffé
			for (int32 K = 0; K < Trails; ++K)
			{
				const bool bRim = K == Trails - 1;
				const float R0 = bRim ? 0.86f : 0.3f + 0.085f * static_cast<float>(K) + 0.03f * BSVfxMath::Hash(K, 61);
				const float R1 = bRim ? 0.97f : R0 + 0.035f + 0.03f * BSVfxMath::Hash(K, 62);
				const float Long = bRim ? 3.6f : FMath::Lerp(1.1f, 2.6f, BSVfxMath::Hash(K, 63));
				const float Head = Disc.AngleRad + TwoPi * BSVfxMath::Hash(K, 64) + (Face == 0 ? 0.f : 1.7f);
				const float Power = Alpha * (bRim ? HotRim * 2.2f : FMath::Lerp(0.5f, 1.1f, BSVfxMath::Hash(K, 65)));
				constexpr int32 Steps = 9;
				for (int32 I = 0; I < Steps; ++I)
				{
					const float S0 = static_cast<float>(I) / static_cast<float>(Steps);
					const float S1 = static_cast<float>(I + 1) / static_cast<float>(Steps);
					const float A0 = Head - Disc.Dir * Long * S0;
					const float A1 = Head - Disc.Dir * Long * S1;
					const FLinearColor Near = Lum(Shine, Power * (1.f - S0) * (1.f - S0), EnergyRef);
					const FLinearColor Far = Lum(Shine, Power * (1.f - S1) * (1.f - S1), EnergyRef);
					Glow.Quad(Rim(A0, R0), Rim(A0, R1), Rim(A1, R1), Rim(A1, R0), Near, Near, Far, Far, Crisp, Crisp, Crisp, Crisp);
				}
			}
		}
	}

	void DrawForgeGlow(FBSVfxMesh& Glow, const FBSVfxSheet& Look, const FBSDoorFrame& Door, float Energy, float EnergyRef)
	{
		if (Energy <= 0.005f)
		{
			return;
		}
		const FLinearColor Forge = Look.Color(TEXT("glow_color"));
		const FLinearColor Core = BSVfxMath::Mix(Forge, BSVfxMath::HexToLinear(TEXT("#FFE2A8"), Forge), Look.N(TEXT("core_mix"), 0.35f));
		const float Back = -Look.Json.NumberOr(TEXT("back_m"), 2.2f);
		const float Heights[] = {0.f, 0.6f, 3.7f, 7.f, 10.5f};
		const FLinearColor Tones[] = {Lum(Core, Energy * 0.7f, EnergyRef), Lum(BSVfxMath::Mix(Core, Forge, 0.5f), Energy * 0.5f, EnergyRef), Lum(Forge, Energy * 0.26f, EnergyRef),
			Lum(Forge, Energy * 0.08f, EnergyRef), Lum(Forge, Energy * 0.01f, EnergyRef)};
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector A = Door.At(-3.1f, Back, Heights[I]);
			const FVector B = Door.At(3.1f, Back, Heights[I]);
			const FVector C = Door.At(3.1f, Back, Heights[I + 1]);
			const FVector D = Door.At(-3.1f, Back, Heights[I + 1]);
			Glow.Quad(A, B, C, D, Tones[I], Tones[I], Tones[I + 1], Tones[I + 1], Crisp, Crisp, Crisp, Crisp);
		}
		// Le feu vit : rideaux de flammes déchirés par le bruit qui monte, du ras du sol à la voûte
		for (int32 K = 0; K < 5; ++K)
		{
			const float X = -2.5f + 1.25f * static_cast<float>(K);
			const float High = FMath::Lerp(3.6f, 7.2f, BSVfxMath::Hash(K, 91));
			const float Near = Back + 0.25f + 0.1f * static_cast<float>(K % 2);
			const FLinearColor Low = Lum(Core, Energy * 1.2f, EnergyRef);
			const FLinearColor Tip = Lum(Forge, 0.f, EnergyRef);
			const FLinearColor MidTone = Lum(Forge, Energy * 0.9f, EnergyRef);
			Glow.Quad(Door.At(X - 0.95f, Near, 0.f), Door.At(X + 0.95f, Near, 0.f), Door.At(X + 0.75f, Near, High * 0.45f), Door.At(X - 0.75f, Near, High * 0.45f),
				Low, Low, MidTone, MidTone, Torn(-1.f, 0.f, K), Torn(1.f, 0.f, K), Torn(1.f, 0.45f, K), Torn(-1.f, 0.45f, K));
			Glow.Quad(Door.At(X - 0.75f, Near, High * 0.45f), Door.At(X + 0.75f, Near, High * 0.45f), Door.At(X + 0.35f, Near, High), Door.At(X - 0.35f, Near, High),
				MidTone, MidTone, Tip, Tip, Torn(-1.f, 0.45f, K), Torn(1.f, 0.45f, K), Torn(1.f, 1.f, K), Torn(-1.f, 1.f, K));
		}
	}

	namespace
	{
		/** Forme de la Faille : amande verticale au bord déchiqueté qui frémit. */
		struct FRiftShape
		{
			FVector Heart;
			FVector Side;
			FVector Back;
			float HalfWide = 0.f;
			float HalfTall = 0.f;
			float Time = 0.f;

			/** Dent du bord n° I (0 à 1), qui glisse d'une valeur à l'autre plusieurs fois par seconde. */
			float Jag(int32 I, float Rate) const
			{
				const float Beat = Time * Rate + 7.f * BSVfxMath::Hash(I, 21);
				const int32 Step = FMath::FloorToInt(Beat);
				return FMath::Lerp(BSVfxMath::Hash(I, 30 + Step % 61), BSVfxMath::Hash(I, 30 + (Step + 1) % 61), BSVfxMath::SmoothStep(0.f, 1.f, Beat - static_cast<float>(Step)));
			}
			/** Point à l'angle A et au rayon R (1 = bord), enfoncé de DepthCm. */
			FVector At(float A, float R, float DepthCm) const
			{
				const float C = FMath::Cos(A);
				const float S = FMath::Sin(A);
				// Pointes en haut et en bas : l'amande d'une déchirure, pas une ellipse parfaite
				const float Pinch = 1.f - 0.22f * S * S * S * S;
				return Heart + Side * static_cast<double>(C * R * Pinch * HalfWide) + FVector(0, 0, static_cast<double>(S * R * HalfTall)) + Back * static_cast<double>(DepthCm);
			}
		};
	}

	void DrawRift(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Arrival, const FRift& Rift, const FVector& Camera)
	{
		if (Rift.Open <= 0.002f)
		{
			return;
		}
		const float Born = FMath::Clamp(Rift.Open / 0.05f, 0.f, 1.f);
		const float Wide = Rift.Open;
		const float Tall = FMath::Clamp(0.5f + 1.4f * Rift.Open, 0.f, 1.f) * Born;
		const float Ref = Rift.EnergyRef;
		FRiftShape Shape;
		Shape.HalfTall = Arrival.N(TEXT("portal.length"), 15.f) * 50.f * Tall;
		Shape.HalfWide = Arrival.N(TEXT("portal.half_width"), 5.f) * 100.f * FMath::Max(Wide, 0.02f);
		Shape.Heart = Rift.Foot + UpAxis * static_cast<double>(Arrival.N(TEXT("portal.lift"), 0.6f) * 100.f + Arrival.N(TEXT("portal.length"), 15.f) * 50.f);
		Shape.Back = Rift.Toward * -1.0;
		Shape.Side = FVector::CrossProduct(UpAxis, Rift.Toward).GetSafeNormal();
		Shape.Time = Rift.TimeS;
		const FLinearColor Violet = Arrival.Color(TEXT("color"));
		const FLinearColor White = BSVfxMath::Mix(Violet, FLinearColor(1.f, 1.f, 1.f), 0.72f);
		const FLinearColor Deep(Violet.R * 0.22f, Violet.G * 0.12f, Violet.B * 0.34f);
		const FLinearColor Ink(0.012f, 0.004f, 0.03f);
		constexpr int32 Segments = 64;
		constexpr float DepthMax = 260.f;
		const auto DepthOf = [](float R) { return (1.f - R) * (1.f - R) * DepthMax; };

		// 1. L'autre côté : un gouffre presque noir, plus transparent vers le bord déchiré
		const float InkRings[] = {0.f, 0.45f, 0.8f, 0.97f};
		const float InkAlpha[] = {1.f, 1.f, 1.f, 0.9f};
		for (int32 K = 0; K < 3; ++K)
		{
			for (int32 I = 0; I < Segments; I += 2)
			{
				const float A0 = TwoPi * static_cast<float>(I) / static_cast<float>(Segments);
				const float A1 = TwoPi * static_cast<float>(I + 2) / static_cast<float>(Segments);
				const FLinearColor C0 = BSVfxMath::WithAlpha(Ink, InkAlpha[K] * Born);
				const FLinearColor C1 = BSVfxMath::WithAlpha(Ink, InkAlpha[K + 1] * Born);
				const FVector2D Full(0.5, 10.5);
				Dust.Quad(Shape.At(A0, InkRings[K], DepthOf(InkRings[K]) + 15.f), Shape.At(A1, InkRings[K], DepthOf(InkRings[K]) + 15.f),
					Shape.At(A1, InkRings[K + 1], DepthOf(InkRings[K + 1]) + 15.f), Shape.At(A0, InkRings[K + 1], DepthOf(InkRings[K + 1]) + 15.f), C0, C0, C1, C1, Full, Full, Full, Full);
			}
		}

		// 2. Le tourbillon : bras qui s'enroulent vers le fond, déchirés par le bruit, plus vifs près du bord
		const float SpinRad = Rift.TimeS * 1.1f;
		constexpr int32 Arms = 9;
		constexpr int32 ArmSteps = 14;
		for (int32 Arm = 0; Arm < Arms; ++Arm)
		{
			const float Start = TwoPi * (static_cast<float>(Arm) + 0.5f * BSVfxMath::Hash(Arm, 3)) / static_cast<float>(Arms) - SpinRad * FMath::Lerp(0.8f, 1.3f, BSVfxMath::Hash(Arm, 4));
			const float Thick = FMath::Lerp(0.035f, 0.12f, BSVfxMath::Hash(Arm, 5));
			const float Energy = FMath::Lerp(0.28f, 0.95f, BSVfxMath::Hash(Arm, 6));
			const FLinearColor Tone = BSVfxMath::Mix(Deep, Violet, FMath::Lerp(0.45f, 1.f, BSVfxMath::Hash(Arm, 7)));
			for (int32 K = 0; K < ArmSteps; ++K)
			{
				FVector P[2][2];
				FLinearColor C[2];
				float Along[2];
				for (int32 E = 0; E < 2; ++E)
				{
					const float U = static_cast<float>(K + E) / static_cast<float>(ArmSteps);
					const float R = FMath::Lerp(0.98f, 0.05f, FMath::Pow(U, 0.85f));
					const float A = Start - 3.6f * U - 1.1f * U * U;
					const float H = Thick * (0.35f + 0.65f * R);
					P[E][0] = Shape.At(A, FMath::Max(R - H, 0.f), DepthOf(R));
					P[E][1] = Shape.At(A, FMath::Min(R + H, 1.f), DepthOf(R));
					C[E] = Lum(Tone, Energy * (0.12f + 0.88f * R * R) * FMath::Clamp(U * 6.f, 0.f, 1.f) * Born, Ref);
					Along[E] = U;
				}
				Glow.Quad(P[0][0], P[0][1], P[1][1], P[1][0], C[0], C[0], C[1], C[1], Torn(-1.f, Along[0], Arm), Torn(1.f, Along[0], Arm), Torn(1.f, Along[1], Arm), Torn(-1.f, Along[1], Arm));
			}
		}
		// Cœur : une lueur lointaine au fond de l'entonnoir
		for (int32 I = 0; I < Segments; I += 4)
		{
			const float A0 = TwoPi * static_cast<float>(I) / static_cast<float>(Segments);
			const float A1 = TwoPi * static_cast<float>(I + 4) / static_cast<float>(Segments);
			const FLinearColor Hot = Lum(BSVfxMath::Mix(Violet, White, 0.2f), 0.45f * Born, Ref);
			const FLinearColor None = BSVfxMath::WithAlpha(Violet, 0.f);
			Glow.Tri(Shape.At(0.f, 0.f, DepthMax), Shape.At(A0, 0.16f, DepthOf(0.16f)), Shape.At(A1, 0.16f, DepthOf(0.16f)), Hot, None, None, Crisp, Crisp, Crisp);
		}

		// 3. Le bord : trait blanc-violet déchiqueté, halo vers l'extérieur, lueur vers l'intérieur
		const float EdgeEnergy = Arrival.N(TEXT("portal.glow"), 3.6f) * Born * (1.f + 0.12f * FMath::Sin(Rift.TimeS * 17.f));
		const auto Edge = [&Shape](int32 I)
		{
			const int32 Tooth = I % Segments;
			// Grands lambeaux fixes, dents qui frémissent : une déchirure, pas un cadre ovale
			const float Lobe = 0.16f * (BSVfxMath::Hash(Tooth / 4, 25) - 0.5f) + 0.12f * (BSVfxMath::Hash(Tooth / 2, 26) - 0.5f);
			const float Sharp = Tooth % 2 == 0 ? 0.13f : 0.035f;
			return 1.f + Lobe + Sharp * (Shape.Jag(Tooth, 5.f) - 0.35f);
		};
		// Épaisseurs en cm, ramenées au rayon : la fente fine garde un trait net
		const float LineShare = 7.f / FMath::Max(Shape.HalfWide, 40.f);
		for (int32 I = 0; I < Segments; ++I)
		{
			const float A0 = TwoPi * static_cast<float>(I) / static_cast<float>(Segments);
			const float A1 = TwoPi * static_cast<float>(I + 1) / static_cast<float>(Segments);
			const float R0 = Edge(I);
			const float R1 = Edge(I + 1);
			const float Pulse = 0.65f + 0.7f * Shape.Jag(I + 100, 3.f);
			const FLinearColor Line = Lum(White, EdgeEnergy * Pulse, Ref);
			const FLinearColor Fire = Lum(Violet, EdgeEnergy * 0.55f * Pulse, Ref);
			const FLinearColor Halo = Lum(Violet, EdgeEnergy * 0.075f, Ref);
			const FLinearColor None = BSVfxMath::WithAlpha(Violet, 0.f);
			const auto Band = [&](float In, float Out, const FLinearColor& Ci, const FLinearColor& Co)
			{
				Glow.Quad(Shape.At(A0, R0 + In, 0.f), Shape.At(A1, R1 + In, 0.f), Shape.At(A1, R1 + Out, 0.f), Shape.At(A0, R0 + Out, 0.f), Ci, Ci, Co, Co, Crisp, Crisp, Crisp, Crisp);
			};
			Band(-LineShare, LineShare, Line, Line);
			Band(LineShare, LineShare * 4.f, Fire, None);
			Band(-LineShare * 4.f, -LineShare, None, Fire);
			Band(LineShare, LineShare + 0.5f, Halo, None);
			Band(-0.22f, -LineShare, None, Halo);
		}
		// 4. Filaments : éclairs brefs qui s'arrachent du bord
		for (int32 F = 0; F < 14; ++F)
		{
			const float Beat = Rift.TimeS * 2.6f + BSVfxMath::Hash(F, 41);
			const int32 Life = FMath::FloorToInt(Beat);
			const float U = Beat - static_cast<float>(Life);
			const float A = TwoPi * BSVfxMath::Hash(F, 42 + Life % 97);
			const float Length = FMath::Lerp(90.f, 330.f, BSVfxMath::Hash(F, 150 + Life % 97)) * FMath::Clamp(Rift.Open * 2.f, 0.25f, 1.f);
			const float Fade = (1.f - U) * FMath::Clamp(U * 8.f, 0.f, 1.f) * Born;
			FVector Prev = Shape.At(A, 1.f, 0.f);
			const FVector Outward = (Shape.At(A, 1.1f, 0.f) - Shape.Heart).GetSafeNormal();
			const FVector Lateral = FVector::CrossProduct(Outward, Rift.Toward).GetSafeNormal();
			for (int32 K = 1; K <= 5; ++K)
			{
				const float Share = static_cast<float>(K) / 5.f;
				const float Sway = (BSVfxMath::Hash(F * 7 + K, 60 + Life % 31) - 0.5f) * Length * 0.35f;
				const FVector Next = Shape.At(A, 1.f, 0.f) + Outward * static_cast<double>(Length * Share) + Lateral * static_cast<double>(Sway) + Rift.Toward * static_cast<double>(Length * 0.25f * Share);
				const FVector Edge2 = FVector::CrossProduct(Next - Prev, Prev - Camera).GetSafeNormal() * static_cast<double>(5.f * (1.15f - Share));
				const FLinearColor C0 = Lum(White, 3.2f * Fade * (1.2f - Share), Ref);
				const FLinearColor C1 = Lum(Violet, 3.2f * Fade * (1.f - Share), Ref);
				Glow.Quad(Prev - Edge2, Prev + Edge2, Next + Edge2 * 0.6, Next - Edge2 * 0.6, C0, C0, C1, C1, Crisp, Crisp, Crisp, Crisp);
				Prev = Next;
			}
		}

		// 5. L'air est aspiré : traits qui spiralent vers le cœur, et braises violettes qui montent du sol
		const int32 Motes = FMath::RoundToInt(Arrival.N(TEXT("portal.suction_count"), 64.f) * FMath::Clamp(Rift.Open, 0.f, 1.f));
		const float SuctionCm = Arrival.N(TEXT("portal.suction_radius"), 8.f) * 100.f;
		for (int32 M = 0; M < Motes; ++M)
		{
			const float U = FMath::Fmod(Rift.TimeS * FMath::Lerp(0.45f, 0.8f, BSVfxMath::Hash(M, 71)) + BSVfxMath::Hash(M, 72), 1.f);
			const auto Where = [&](float Share)
			{
				const float A = TwoPi * BSVfxMath::Hash(M, 73) - 2.2f * Share * Share;
				const float Far = 1.f - Share * Share;
				const FVector Rim = Shape.At(A, 0.35f, 0.f);
				return Rim + (Rim - Shape.Heart).GetSafeNormal() * static_cast<double>(SuctionCm * Far) + Rift.Toward * static_cast<double>(SuctionCm * 0.55f * Far * BSVfxMath::Hash(M, 74));
			};
			const FVector Head = Where(U);
			if (Head.Z < Rift.Foot.Z)
			{
				continue;
			}
			const FVector Tail = Where(FMath::Max(U - 0.05f, 0.f));
			const FVector Half = FVector::CrossProduct(Head - Tail, Head - Camera).GetSafeNormal() * 2.6;
			const FLinearColor Bright = Lum(BSVfxMath::Mix(Violet, White, 0.4f), 2.4f * FMath::Sin(U * PI), Ref);
			Glow.Tri(Head - Half, Head + Half, Tail, Bright, Bright, BSVfxMath::WithAlpha(Violet, 0.f), Crisp, Crisp, Crisp);
		}
		const int32 Embers = FMath::RoundToInt(Arrival.N(TEXT("portal.embers_count"), 48.f) * FMath::Clamp(Rift.Open, 0.f, 1.f));
		const float RiseCm = Arrival.N(TEXT("portal.embers_rise"), 2.2f) * 260.f;
		for (int32 M = 0; M < Embers; ++M)
		{
			const float U = FMath::Fmod(Rift.TimeS * FMath::Lerp(0.3f, 0.6f, BSVfxMath::Hash(M, 81)) + BSVfxMath::Hash(M, 82), 1.f);
			const float X = (BSVfxMath::Hash(M, 83) * 2.f - 1.f) * Shape.HalfWide * 1.5f + 20.f * FMath::Sin(Rift.TimeS * 2.f + static_cast<float>(M));
			const FVector P = Rift.Foot + Shape.Side * static_cast<double>(X) + Rift.Toward * static_cast<double>(260.f * BSVfxMath::Hash(M, 84)) + UpAxis * static_cast<double>(RiseCm * U);
			const FVector View = (P - Camera).GetSafeNormal();
			const FVector R = FVector::CrossProduct(UpAxis, View).GetSafeNormal() * 2.4;
			const FVector H = UpAxis * 5.0;
			const FLinearColor C = Lum(Violet, 3.f * FMath::Sin(U * PI) * (0.6f + 0.4f * FMath::Sin(Rift.TimeS * 11.f + static_cast<float>(M) * 1.7f)), Ref);
			Glow.Quad(P - H, P + R, P + H, P - R, C, C, C, C, Crisp, Crisp, Crisp, Crisp);
		}
	}
}
