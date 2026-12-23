#include "Vfx/BSDemainFx.h"

namespace BSDemainFxDetail
{
	using namespace BSVfxMath;

	const FVector DemainUp(0.0, 0.0, 1.0);
	/** Lance maîtresse : à hauteur d'épaule, d'un côté du corps (cm). */
	constexpr double LanceHeight = 128.0;
	constexpr double LanceSide = 84.0;
	/** Lance fine, presque sous la caméra d'épaule : vue de dos, elle ne coupe pas le corps (cm). */
	constexpr double ThinSide = 82.0;

	FBSVfxSpear Lance(const FBSVfxConfig& Cfg, float NearCm, const FVector& Start, const FVector& Axis, float LengthCm, float WidthM, float LifeS, float Energy)
	{
		FBSVfxSpear S;
		S.From = Start;
		S.Dir = Axis;
		S.LengthCm = LengthCm;
		S.WidthCm = WidthM * CmPerM;
		S.Life = LifeS;
		S.Energy = Energy * Cfg.Demain9.N(TEXT("aaa.volume_energy"));
		S.Ramp = Cfg.DemainRamp;
		S.NearCm = NearCm;
		return S;
	}

	/** Même dégradé, tiré vers le bleu nuit : le passé, plus pâle que le présent. */
	FBSVfxRamp Bluish(const FBSVfxRamp& Ramp, float Part)
	{
		FBSVfxRamp R = Ramp;
		R.Core = Mix(Ramp.Body, Ramp.Deep, FMath::Clamp(Part, 0.f, 1.f));
		R.Body = Ramp.Deep;
		return R;
	}

	void Glint(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float Energy, float RangeCm, float LifeS)
	{
		FBSVfxLight L;
		L.At = At;
		L.Color = Cfg.DemainRamp.Body;
		L.Energy = Energy;
		L.RangeCm = RangeCm;
		L.Life = LifeS;
		L.Rise = 0.02f;
		Sim.Add(L);
	}

	void Star(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float SizeM)
	{
		FBSVfxEmit E;
		E.Count = 1;
		E.Size = SizeM;
		Sim.Burst(Cfg.Bursts.Flare, E, At, DemainUp, Cfg.DemainRamp.Core);
	}
}

void FBSDemainFx::Dash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& InDir, float ClearCm, float RightCm, float LeftCm)
{
	using namespace BSDemainFxDetail;
	const FBSVfxSheet& S = Cfg.Demain9;
	const FBSVfxSheet& U = Cfg.DemainHeld;
	const FVector F = Flat(InDir);
	const FVector Side = Yaw(F, 90.f);
	const int32 N = S.I(TEXT("aaa.step.lances"));
	const float Length = U.N(TEXT("dash.lance_length")) * CmPerM;
	for (int32 I = 0; I < N; ++I)
	{
		const float K = static_cast<float>(I) / static_cast<float>(FMath::Max(N - 1, 1));
		const float Across = (K - 0.5f) * 2.f;
		// Elles filent devant l'héroïne puis restent derrière elle : la direction du dash se lit dès la première image
		const float Wide = FMath::Min(U.N(TEXT("dash.lance_side")) * CmPerM * FMath::Abs(Across), Across > 0.f ? RightCm : LeftCm); // un mur longé les serre
		const FVector Start = Feet + Side * static_cast<double>(Across < 0.f ? -Wide : Wide) + DemainUp * FMath::Lerp(50.f, 140.f, K) - F * 60.0;
		const float Long = FMath::Min(Length * (I % 2 == 0 ? 0.85f : 1.f), ClearCm + 60.f); // le mur arrête la pointe
		FBSVfxSpear L = Lance(Cfg, NearEye, Start, F, Long, U.N(TEXT("dash.lance_width")), U.N(TEXT("dash.lance_life_s")), 1.1f);
		L.Sweep = 0.3f;
		Sim.Add(L);
	}
	Sim.TimeShards(Feet + DemainUp * 90.0, S.I(TEXT("aaa.kick.shards")), 3.f, 0.2f, Cfg.DemainRamp.Body);
	Glint(Sim, Cfg, Feet + DemainUp * 100.0, U.N(TEXT("dash.light")), 350.f, 0.14f);
	Trail(Cfg, F);
}

void FBSDemainFx::Trail(const FBSVfxConfig& Cfg, const FVector& InWay)
{
	Way = BSVfxMath::Flat(InWay);
	TrailS = Cfg.Demain9.N(TEXT("aaa.step.trail_s"));
}

void FBSDemainFx::Leap(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Start, const FVector& Finish)
{
	const float Gone = static_cast<float>((Finish - Start).Size());
	if (Gone < 30.f)
	{
		return;
	}
	Trail(Cfg, Finish - Start);
	// Le pas ne dure qu'un instant : la traîne se pose d'un coup sur tout le trajet, déjà vieillie au départ
	const int32 N = FMath::Clamp(FMath::CeilToInt(Gone / 80.f), 2, 20);
	for (int32 I = 0; I <= N; ++I)
	{
		const float K = static_cast<float>(I) / static_cast<float>(N);
		FeedTrails(Sim, Cfg, Start + (Finish - Start) * static_cast<double>(K), 0.45f * (1.f - K));
	}
}

void FBSDemainFx::FeedTrails(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float Worn) const
{
	using namespace BSDemainFxDetail;
	const FBSVfxSheet& S = Cfg.Demain9;
	const FBSVfxSheet& U = Cfg.DemainHeld;
	const FVector Chest = Feet + DemainUp * static_cast<double>(S.N(TEXT("aaa.step.trail_height")) * CmPerM);
	const float Radius = S.N(TEXT("aaa.step.trail_radius")) * CmPerM;
	const float Life = U.N(TEXT("dash.trail_life_s"));
	const float Energy = S.N(TEXT("aaa.trail_energy")) * U.N(TEXT("dash.trail_gain"));
	// Argent bleuté, jamais blanc plein : le corps se lit au travers, vu de derrière
	const FBSVfxRamp Silver = Bluish(Cfg.DemainRamp, 0.35f);
	// Vue de dos, la traîne centrale ferait une tache sur le corps : elle s'efface et les filets s'écartent
	const float InLine = FMath::Abs(static_cast<float>(FVector::DotProduct(Way, Flat(Feet - Camera))));
	const float Back = FMath::Clamp((InLine - 0.6f) / 0.35f, 0.f, 1.f);
	Sim.FeedTrail(TrailKey, Chest, Radius, Life, Energy * FMath::Lerp(1.f, 0.3f, Back), Silver, Worn * Life, NearEye);
	// Deux filets plus vifs de part et d'autre des épaules : ils bordent la silhouette sans la couvrir
	const FVector Side = Yaw(Way, 90.f);
	const double Wide = static_cast<double>(U.N(TEXT("dash.strand_side")) * CmPerM * FMath::Lerp(1.f, 1.7f, Back));
	const float Thin = FMath::Lerp(0.35f, 0.24f, Back);
	Sim.FeedTrail(TrailKey + 1, Chest + Side * Wide + DemainUp * 34.0, Radius * Thin, Life * 1.15f, Energy * 1.7f, Silver, Worn * Life, NearEye);
	Sim.FeedTrail(TrailKey + 2, Chest - Side * Wide - DemainUp * 30.0, Radius * Thin, Life * 1.15f, Energy * 1.7f, Silver, Worn * Life, NearEye);
}

void FBSDemainFx::LungeStart(const FVector& InFrom, const FVector& InDir, bool bHeavy, bool bLeft)
{
	From = InFrom;
	Last = InFrom;
	Clear = 100000.f;
	SideClear = SideOpen;
	OtherClear = SideOpen;
	Hand = bLeft ? -1.f : 1.f;
	TrailS = 0.f;
	Dir = BSVfxMath::Flat(InDir);
	Way = Dir;
	bLunge = true;
	bHeavyLunge = bHeavy;
}

FVector FBSDemainFx::Axis(const FVector& Feet) const
{
	// Pente, marche ou glissade sur un mur : la lance va où va le corps
	const FVector Run = Feet - From;
	return Run.Size() > 60.0 ? Run.GetSafeNormal() : Dir;
}

bool FBSDemainFx::PassLeft(const FVector& Feet, const FVector& Along, const FVector& Eye, float RightCm, float LeftCm)
{
	const FVector Right = BSVfxMath::Yaw(BSVfxMath::Flat(Along), 90.f);
	const bool bEyeRight = FVector::DotProduct(Eye - Feet, Right) >= 0.0;
	const float Wanted = bEyeRight ? LeftCm : RightCm;
	const float Other = bEyeRight ? RightCm : LeftCm;
	return Wanted < 100.f && Other > Wanted ? !bEyeRight : bEyeRight;
}

FVector FBSDemainFx::Beside(const FVector& Feet) const
{
	return BSVfxMath::Yaw(BSVfxMath::Flat(Axis(Feet)), 90.f * Hand);
}

float FBSDemainFx::Room(float SideCm)
{
	return FMath::Clamp((SideCm - 8.f) / 92.f, 0.f, 1.f);
}

FVector FBSDemainFx::Shoulder(const FVector& Feet) const
{
	using namespace BSDemainFxDetail;
	return Feet + DemainUp * LanceHeight + Beside(Feet) * (LanceSide * static_cast<double>(Room(SideClear)));
}

void FBSDemainFx::Lances(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, bool bHold) const
{
	using namespace BSDemainFxDetail;
	const FBSVfxSheet& S = Cfg.Demain9;
	const FBSVfxSheet& U = Cfg.DemainHeld;
	const FVector Along = Axis(Feet);
	const FVector Side = Beside(Feet) * static_cast<double>(Room(SideClear));
	const float Lead = FMath::Min(U.N(TEXT("lunge.lead")) * CmPerM, Clear);
	const float Run = static_cast<float>((Feet - From).Size()) + Lead;
	const float Width = S.N(TEXT("aaa.thrust.width")) * (bHeavyLunge ? U.N(TEXT("lunge.heavy_width")) : 1.f);
	const float Life = S.N(TEXT("aaa.thrust.life_s"));
	const auto Put = [&](FBSVfxSpear L)
	{
		if (L.LengthCm < L.WidthCm * 3.f)
		{
			return; // trop courte pour se lire comme une lance : une tache
		}
		L.Sweep = 0.001f; // déjà déployée : c'est la ruée qui l'étire
		if (bHold)
		{
			Sim.Hold(L);
		}
		else
		{
			Sim.Add(L);
		}
	};
	// Lance maîtresse, de côté pour que le corps ne la cache pas, puis ses échos en retard, plus bas et plus bleus : le passé suit
	const int32 Echoes = S.I(TEXT("aaa.thrust.echoes"));
	for (int32 I = 0; I <= Echoes; ++I)
	{
		const float K = static_cast<float>(I);
		const FVector Base = From + DemainUp * (LanceHeight - 30.0 * K) + Side * (LanceSide - 16.0 * K);
		FBSVfxSpear L = Lance(Cfg, NearEye, Base, Along, Run - K * U.N(TEXT("lunge.echo_lag")) * CmPerM, Width * (1.f - 0.22f * K), Life, FMath::Pow(U.N(TEXT("lunge.echo_fade")), K));
		if (I > 0)
		{
			L.Ramp = Bluish(Cfg.DemainRamp, 0.5f * K);
		}
		Put(L);
	}
	// Une seule fine lance de l'autre côté : elle encadre le corps sans le couvrir
	FBSVfxSpear Thin = Lance(Cfg, NearEye, From + DemainUp * 84.0 - Beside(Feet) * (ThinSide * static_cast<double>(Room(OtherClear))), Along, Run * 0.8f, Width * 0.4f, Life, 0.5f);
	Thin.Ramp = Bluish(Cfg.DemainRamp, 0.5f);
	Put(Thin);
}

void FBSDemainFx::LungeEnd(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& To, float ClearCm)
{
	using namespace BSDemainFxDetail;
	if (!bLunge)
	{
		return;
	}
	const FBSVfxSheet& U = Cfg.DemainHeld;
	Clear = ClearCm;
	Lances(Sim, Cfg, To, false);
	bLunge = false;
	TrailS = 0.f;
	// Un point, au bout de la lance maîtresse, devant le mur s'il y en a un
	const float Power = bHeavyLunge ? 1.25f : 1.f;
	const FVector Along = Axis(To);
	const FVector At = Shoulder(To) + Along * static_cast<double>(FMath::Min(U.N(TEXT("lunge.lead")) * CmPerM, Clear));
	Star(Sim, Cfg, At, U.N(TEXT("lunge.star")) * Power);
	Sim.TimeShards(At, FMath::RoundToInt(U.N(TEXT("lunge.shards")) * Power), 4.5f, 0.2f, Cfg.DemainRamp.Body);
	Glint(Sim, Cfg, At, U.N(TEXT("lunge.light")) * Power, 400.f, 0.14f);
}

void FBSDemainFx::DrawPulse(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FPulse& Pulse) const
{
	using namespace BSDemainFxDetail;
	const FBSVfxSheet& U = Cfg.DemainHeld;
	const float K = Pulse.Ratio;
	const FVector Chest = Feet + DemainUp * 105.0;
	// Toutes finissent au bord du buste, jamais deux fois au même angle
	const int32 N = FMath::RoundToInt(FMath::Lerp(U.N(TEXT("charge.needles_min")), U.N(TEXT("charge.needles_max")), K));
	const float Length = FMath::Lerp(U.N(TEXT("charge.length_min")), U.N(TEXT("charge.length_max")), K) * CmPerM;
	const float Reach = U.N(TEXT("charge.reach")) * CmPerM;
	for (int32 I = 0; I < N; ++I)
	{
		const float Age = Pulse.Age - 0.03f * static_cast<float>(I % 3);
		if (Age <= 0.f)
		{
			continue;
		}
		const int32 Seed = Pulse.Turn * 17 + I;
		const float Angle = 360.f * (static_cast<float>(I) + 0.7f * Hash(Seed, 3)) / static_cast<float>(FMath::Max(N, 1)) + 47.f * static_cast<float>(Pulse.Turn);
		const FVector Out = (Yaw(FVector(1, 0, 0), Angle) + DemainUp * FMath::Lerp(-0.25f, 0.9f, Hash(Seed, 5))).GetSafeNormal();
		const float Long = Length * FMath::Lerp(0.75f, 1.2f, Hash(Seed, 7));
		FBSVfxSpear L = Lance(Cfg, NearEye, Chest + Out * static_cast<double>(Reach + Long), Out * -1.0, Long, FMath::Lerp(0.07f, 0.13f, K), U.N(TEXT("charge.life_s")), FMath::Lerp(0.8f, 1.5f, K));
		if (Age >= L.Life)
		{
			continue;
		}
		L.Sweep = 0.55f;
		L.Age = Age;
		L.Seed = 2000 + Seed;
		Sim.Hold(L);
	}
}

void FBSDemainFx::ChargeHands(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float Ratio) const
{
	using namespace BSDemainFxDetail;
	const FBSVfxSheet& U = Cfg.DemainHeld;
	const float K = FMath::Clamp(Ratio, 0.f, 1.f);
	const int32 N = U.I(TEXT("charge.hands"));
	const float Tall = FMath::Lerp(U.N(TEXT("charge.hand_min")), U.N(TEXT("charge.hand_max")), K) * CmPerM;
	// Une seule lampe continue, portée par le corps : elle enfle avec la charge, sans clignoter
	FBSVfxLight Glow;
	Glow.At = Feet + DemainUp * 105.0;
	Glow.Color = Cfg.DemainRamp.Body;
	Glow.Energy = FMath::Lerp(0.3f, U.N(TEXT("charge.light")), K);
	Glow.RangeCm = FMath::Lerp(220.f, 420.f, K);
	Sim.Hold(Glow);
	for (int32 I = 0; I < N; ++I)
	{
		// Aiguilles dressées qui tournent autour d'elle : leur hauteur et leur vitesse disent la charge
		const FVector Out = Yaw(FVector(1, 0, 0), SpinDeg + 360.f * static_cast<float>(I) / static_cast<float>(FMath::Max(N, 1)));
		const FVector Base = Feet + Out * static_cast<double>(U.N(TEXT("charge.hand_side")) * CmPerM) + DemainUp * static_cast<double>(100.f - Tall * 0.5f);
		FBSVfxSpear L = Lance(Cfg, NearEye, Base, (DemainUp + Yaw(Out, 90.f) * 0.18).GetSafeNormal(), Tall, (K >= 1.f ? 0.19f : FMath::Lerp(0.06f, 0.12f, K)), 0.2f, K >= 1.f ? 1.3f : FMath::Lerp(0.5f, 1.f, K)); // pleine : le trait double, d'un coup
		L.Sweep = 0.01f;
		Sim.Hold(L);
	}
}

void FBSDemainFx::Step(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSDemainFxFrame& Frame, float Dt)
{
	using namespace BSDemainFxDetail;
	const FBSVfxSheet& U = Cfg.DemainHeld;

	Camera = Frame.Camera;
	// Ce qui reste entre l'œil et le corps s'efface ; dos à un mur, le bras de caméra raccourcit et la limite avec lui
	NearEye = FMath::Min(400.f, 0.95f * static_cast<float>((Frame.Feet + DemainUp * 105.0 - Camera).Size()));
	if (bLunge)
	{
		if (Frame.bLunging)
		{
			Last = Frame.Feet;
			Clear = Frame.ClearCm;
			// Un pilier longé : la lance se serre vite et s'écarte doucement, sans sauter
			const auto Ease = [Dt](float Now, float Goal)
			{
				const float Aim = FMath::Min(Goal, SideOpen);
				return Now + (Aim - Now) * (1.f - FMath::Exp(-Dt * (Aim < Now ? 45.f : 12.f)));
			};
			SideClear = Ease(SideClear, Frame.SideCm);
			OtherClear = Ease(OtherClear, Frame.OtherCm);
			Lances(Sim, Cfg, Last, true);
		}
		else
		{
			// Ruée coupée (dash, coup reçu, mort) : elle se dissout où elle en était, sans point d'impact
			Lances(Sim, Cfg, Last, false);
			bLunge = false;
		}
	}

	// Pendant la ruée, la lance suffit : la traîne la noierait dans le blanc
	if (!Frame.bLunging && (Frame.bDashing || TrailS > 0.f))
	{
		TrailS -= Dt;
		FeedTrails(Sim, Cfg, Frame.Feet, 0.f);
	}

	if (Frame.bCharging)
	{
		PulseS += Dt;
		SpinDeg += Dt * FMath::Lerp(90.f, 420.f, FMath::Clamp(Frame.ChargeRatio, 0.f, 1.f));
		ChargeHands(Sim, Cfg, Frame.Feet, Frame.ChargeRatio);
		const float Every = FMath::Max(U.N(TEXT("charge.every_s")), 0.05f);
		if (PulseS >= Every)
		{
			PulseS = FMath::Min(PulseS - Every, Every);
			FPulse Born;
			Born.Ratio = FMath::Clamp(Frame.ChargeRatio, 0.f, 1.f);
			Born.Turn = Pulses++;
			Alive.Add(Born);
			Sim.TimeShards(Frame.Feet + DemainUp * 105.0, 2 + FMath::FloorToInt(Born.Ratio * 4.f), 2.f + 1.5f * Born.Ratio, 0.2f, Cfg.DemainRamp.Body);
		}
	}
	else
	{
		PulseS = 0.f;
		Pulses = 0;
	}

	// Les dernières aiguilles finissent leur course même si l'Élan est relâché
	for (int32 I = Alive.Num() - 1; I >= 0; --I)
	{
		Alive[I].Age += Dt;
		if (Alive[I].Age > U.N(TEXT("charge.life_s")) + 0.06f)
		{
			Alive.RemoveAt(I);
			continue;
		}
		DrawPulse(Sim, Cfg, Frame.Feet, Alive[I]);
	}

	if (Frame.bAnchor)
	{
		if (!Sim.HasAnchor(AnchorKey))
		{
			Sim.SetAnchor(AnchorKey, Frame.AnchorAt, Cfg.DemainRamp.Body); // héros relié en cours d'ancre
		}
		Sim.SetAnchorLeft(AnchorKey, Frame.AnchorLeft);
	}
	else
	{
		FVector Gone;
		Sim.ClearAnchor(AnchorKey, Gone); // l'événement l'a déjà brisée ; ceci ne rattrape qu'un oubli
	}
}
