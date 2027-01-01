#include "Vfx/BSDemainFx.h"

namespace BSDemainFxDetail
{
	using namespace BSVfxMath;

	const FVector DemainUp(0.0, 0.0, 1.0);
	/** Départ de la lance maîtresse : à hauteur d'épaule (cm). */
	constexpr double LanceHeight = 128.0;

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

	/** Même dégradé, tiré vers le mauve : le passé, plus pâle que le présent. */
	FBSVfxRamp Faded(const FBSVfxRamp& Ramp, float Part)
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
		FBSVfxSpear L = Lance(Cfg, NearEye, Start, F, Long, U.N(TEXT("dash.lance_width")) * Cfg.DemainHeavy.Girth, U.N(TEXT("dash.lance_life_s")), 1.1f);
		L.Sweep = 0.3f;
		L.Ramp = Cfg.DemainAt(I);
		Sim.Add(L);
	}
	Sim.TimeShards(Feet + DemainUp * 90.0, S.I(TEXT("aaa.kick.shards")), 3.f, 0.2f, Cfg.DemainRamp.Body, &Cfg.DemainSilk);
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
	// Mauve, jamais blanc plein : le corps se lit au travers, vu de derrière
	const FBSVfxRamp Veil = Faded(Cfg.DemainRamp, 0.35f);
	// Vue de dos, la traîne centrale ferait une tache sur le corps : elle s'efface et les filets s'écartent
	const float InLine = FMath::Abs(static_cast<float>(FVector::DotProduct(Way, Flat(Feet - Camera))));
	const float Back = FMath::Clamp((InLine - 0.6f) / 0.35f, 0.f, 1.f);
	Sim.FeedTrail(TrailKey, Chest, Radius, Life, Energy * FMath::Lerp(1.f, 0.3f, Back), Veil, Worn * Life, NearEye);
	// Deux filets plus vifs de part et d'autre des épaules : ils bordent la silhouette sans la couvrir
	const FVector Side = Yaw(Way, 90.f);
	const double Wide = static_cast<double>(U.N(TEXT("dash.strand_side")) * CmPerM * FMath::Lerp(1.f, 1.7f, Back));
	const float Thin = FMath::Lerp(0.35f, 0.24f, Back);
	Sim.FeedTrail(TrailKey + 1, Chest + Side * Wide + DemainUp * 34.0, Radius * Thin, Life * 1.15f, Energy * 1.7f, Cfg.DemainAt(1), Worn * Life, NearEye);
	Sim.FeedTrail(TrailKey + 2, Chest - Side * Wide - DemainUp * 30.0, Radius * Thin, Life * 1.15f, Energy * 1.7f, Cfg.DemainAt(2), Worn * Life, NearEye);
}

void FBSDemainFx::LungeStart(const FVector& InFrom, const FVector& InDir, bool bHeavy, float RadiusCm, bool bLeft, float RightCm, float LeftCm)
{
	From = InFrom;
	Last = InFrom;
	Clear = 100000.f;
	SideClear = FMath::Min(bLeft ? LeftCm : RightCm, SideOpen);
	OtherClear = FMath::Min(bLeft ? RightCm : LeftCm, SideOpen);
	Hand = bLeft ? -1.f : 1.f;
	TrailS = 0.f;
	Dir = BSVfxMath::Flat(InDir);
	Way = Dir;
	bLunge = true;
	bHeavyLunge = bHeavy;
	HitRadius = RadiusCm;
}

FVector FBSDemainFx::Axis(const FVector& Feet) const
{
	// Pente, marche ou glissade sur un mur : la lance va où va le corps
	const FVector Run = Feet - From;
	return Run.Size() > 60.0 ? Run.GetSafeNormal() : Dir;
}

bool FBSDemainFx::PassLeft(const FVector& Feet, const FVector& Along, const FVector& Eye, float RadiusCm, float RightCm, float LeftCm)
{
	const FVector F = BSVfxMath::Flat(Along);
	const FVector Seen = Feet - Eye;
	const bool bEyeRight = FVector::DotProduct(Seen, BSVfxMath::Yaw(F, 90.f)) <= 0.0;
	// Vue de dos, la lance qui rejoint l'axe longe le corps du côté de la caméra d'épaule ; de profil, elle passe derrière lui
	const bool bBehind = FMath::Abs(static_cast<float>(FVector::DotProduct(F, BSVfxMath::Flat(Seen)))) > 0.7f;
	const bool bLeft = bBehind ? !bEyeRight : bEyeRight;
	const float Wanted = bLeft ? LeftCm : RightCm;
	const float Other = bLeft ? RightCm : LeftCm;
	return Wanted < RadiusCm + 10.f && Other > Wanted ? !bLeft : bLeft;
}

FVector FBSDemainFx::Beside(const FVector& Feet) const
{
	return BSVfxMath::Yaw(BSVfxMath::Flat(Axis(Feet)), 90.f * Hand);
}

float FBSDemainFx::Edge(float FreeCm, float WidthCm) const
{
	return FMath::Max(FMath::Clamp(FreeCm - 8.f, 0.f, HitRadius) - WidthCm * 0.5f, 0.f);
}

FVector FBSDemainFx::Foot(const FBSVfxConfig& Cfg, const FVector& Feet) const
{
	const FBSVfxSheet& U = Cfg.DemainHeld;
	return Feet + FVector(0, 0, U.N(TEXT("lunge.foot_height")) * BSVfxMath::CmPerM)
		+ Beside(Feet) * static_cast<double>(FMath::Min(U.N(TEXT("lunge.foot_side")) * BSVfxMath::CmPerM, Edge(SideClear, 0.f)));
}

void FBSDemainFx::Lances(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, bool bHold, float Fade) const
{
	using namespace BSDemainFxDetail;
	const FBSVfxSheet& S = Cfg.Demain9;
	const FBSVfxSheet& U = Cfg.DemainHeld;
	const FVector Along = Axis(Feet);
	const FVector Side = Beside(Feet);
	const float Gone = static_cast<float>((Feet - From).Size());
	const float Lead = FMath::Min(HitRadius + U.N(TEXT("lunge.lead")) * CmPerM, Clear);
	const float Width = S.N(TEXT("aaa.thrust.width")) * (bHeavyLunge ? U.N(TEXT("lunge.heavy_width")) : 1.f);
	const float Life = S.N(TEXT("aaa.thrust.life_s"));
	const float Lag = U.N(TEXT("lunge.echo_lag")) * CmPerM;
	const float Pale = U.N(TEXT("lunge.echo_fade"));
	// La lance de l'Élan est large : elle s'effile sur sa fin, pour que le corps visé se lise au contact
	const float TipCm = bHeavyLunge ? U.N(TEXT("lunge.tip")) * CmPerM : 0.f;
	const float TipThin = U.N(TEXT("lunge.tip_thin"));
	const auto Put = [&](const FVector& Start, const FVector& End, float WidthM, float Energy, float Blue)
	{
		const FVector Way3 = End - Start;
		const float Length = static_cast<float>(Way3.Size());
		if (Length < WidthM * CmPerM * 3.f || FVector::DotProduct(Way3, Along) <= 0.0)
		{
			return; // trop courte pour se lire comme une lance : une tache
		}
		FBSVfxSpear L = Lance(Cfg, NearEye, Start, Way3 / static_cast<double>(Length), Length, WidthM, Life, Energy * Fade);
		if (Blue > 0.f)
		{
			L.Ramp = Faded(Cfg.DemainRamp, Blue);
		}
		L.Sweep = 0.001f; // déjà déployée : c'est la ruée qui l'étire
		L.TipCm = TipCm;
		L.TipThin = TipThin;
		if (bHold)
		{
			Sim.Hold(L);
		}
		else
		{
			Sim.Add(L);
		}
	};
	const float ThinWidth = Width * 0.4f;
	const float Near = Edge(SideClear, ThinWidth * CmPerM);
	const float Far = Edge(OtherClear, ThinWidth * CmPerM);
	// Lance maîtresse : elle part de côté, à l'épaule, et finit au bout du pied tendu, dans l'axe du coup
	const FVector Tip = Foot(Cfg, Feet) + Along * static_cast<double>(Lead);
	const FVector Start = From + DemainUp * LanceHeight + Side * static_cast<double>(Edge(SideClear, Width * CmPerM) * FMath::Min(Gone / 300.f, 1.f));
	Put(Start, Tip, Width, 1.f, 0.f);
	// Son écho, en retard et plus bleu : le passé suit
	const FVector Back = (Tip - Start).GetSafeNormal() * static_cast<double>(Lag * 1.6f);
	Put(Start - DemainUp * 34.0, Tip - Back - DemainUp * 34.0, Width * 0.6f, Pale, 0.8f);
	// Deux lances fines aux bords de la zone frappée : plus écartées pour l'Élan que pour la percée
	Put(From + DemainUp * 92.0 + Side * static_cast<double>(Near), Feet + DemainUp * 92.0 + Side * static_cast<double>(Near), ThinWidth, 0.42f, 0.5f);
	Put(From + DemainUp * 84.0 - Side * static_cast<double>(Far), Feet + DemainUp * 84.0 - Side * static_cast<double>(Far), ThinWidth, 0.42f, 0.5f);
}

void FBSDemainFx::Echo(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& InFrom, const FVector& To, float RadiusCm, float ClearCm, float RightCm, float LeftCm) const
{
	if (!((To - InFrom).Size() > 1.0))
	{
		return;
	}
	// La même lance, du même côté, plus pâle : le passé rejoue le coup
	FBSDemainFx Ghost;
	Ghost.LungeStart(InFrom, To - InFrom, true, RadiusCm, HeavyHand < 0.f, RightCm, LeftCm);
	Ghost.NearEye = NearEye;
	Ghost.Clear = ClearCm;
	Ghost.Lances(Sim, Cfg, To, false, Cfg.DemainHeld.N(TEXT("lunge.ghost")));
}

FVector FBSDemainFx::Contact(const FBSVfxConfig& Cfg, const FVector& Feet, const FBSDemainTarget& Target, const FVector& Eye) const
{
	using namespace BSDemainFxDetail;
	const FBSVfxSheet& U = Cfg.DemainHeld;
	const FVector Along = Flat(Axis(Feet));
	// Le trait de la lance, un peu plus à côté que sa pointe, vers l'œil : ni l'héroïne de dos ni la cible de profil ne le cachent
	const FVector Hands = Beside(Feet);
	const bool bNear = FVector::DotProduct(Hands, Eye - Feet) >= 0.0;
	const float Wide = U.N(TEXT("lunge.star_side")) * CmPerM * (bNear ? 1.f : -0.5f); // lance passée derrière le corps : l'étoile reste devant
	const FVector Line = Feet + Hands * static_cast<double>(Wide);
	const double Radius = static_cast<double>(Target.RadiusCm);
	const FVector Gap(Target.Feet.X - Line.X, Target.Feet.Y - Line.Y, 0.0);
	const double Ahead = FVector::DotProduct(Gap, Along);
	const double Miss = (Gap - Along * Ahead).Size();
	const double Enter = Miss < Radius ? Ahead - FMath::Sqrt(Radius * Radius - Miss * Miss) : Ahead;
	const double Lead = static_cast<double>(FMath::Min(HitRadius + U.N(TEXT("lunge.lead")) * CmPerM, Clear));
	// Ramené sur la peau du corps : la lance peut passer à côté d'une cible mince, ou déjà être dedans
	const FVector Seen = Line + Along * FMath::Clamp(Enter, 0.0, Lead);
	const FVector Out(Seen.X - Target.Feet.X, Seen.Y - Target.Feet.Y, 0.0);
	FVector At = Target.Feet + (Out.IsNearlyZero() ? Along * -1.0 : Out.GetSafeNormal()) * Radius;
	At += Flat(Eye - At) * FMath::Min(Radius, 25.0); // devant la peau : le corps ne coupe pas l'étoile
	// À hauteur du pied, même sur un boss de six mètres ; jamais sous une petite cible ni au-dessus d'elle
	const double Tall = static_cast<double>(Target.HeightCm);
	At.Z = FMath::Clamp(Feet.Z + static_cast<double>(U.N(TEXT("lunge.foot_height")) * CmPerM), Target.Feet.Z + FMath::Min(Tall * 0.2, 30.0), Target.Feet.Z + Tall * 0.9);
	return At;
}

void FBSDemainFx::LungeHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& HitDir, const FBSDemainTarget& Target, const FVector& Eye, float RadiusCm, bool bHeavy, bool bCrit)
{
	using namespace BSDemainFxDetail;
	const FBSVfxSheet& U = Cfg.DemainHeld;
	FVector At;
	if (bLunge)
	{
		At = Contact(Cfg, Feet, Target, Eye);
	}
	else
	{
		// Touche dès la première image : le coup arrive avant l'annonce de la ruée
		FBSDemainFx Early;
		Early.LungeStart(Feet, HitDir, bHeavy, RadiusCm, PassLeft(Feet, HitDir, Eye, RadiusCm, SideOpen, SideOpen));
		At = Early.Contact(Cfg, Feet, Target, Eye);
	}
	const float Power = (bHeavy ? 1.25f : 1.f) * (bCrit ? U.N(TEXT("lunge.crit")) : 1.f);
	const int32 Shards = FMath::RoundToInt(U.N(TEXT("lunge.shards")) * Power);
	if (bStruck)
	{
		// Les suivantes : chacune sa touche, plus petite, sans second éclair
		Star(Sim, Cfg, At, U.N(TEXT("lunge.star")) * U.N(TEXT("lunge.star_next")) * Power);
		Sim.TimeShards(At, Shards / 2, 3.5f, 0.2f, Cfg.DemainRamp.Body, &Cfg.DemainSilk);
		return;
	}
	bStruck = true;
	Star(Sim, Cfg, At, U.N(TEXT("lunge.star")) * Power);
	Sim.TimeShards(At, Shards, 4.5f, 0.2f, Cfg.DemainRamp.Body, &Cfg.DemainSilk);
	Glint(Sim, Cfg, At, U.N(TEXT("lunge.light")) * Power, 400.f, 0.14f);
}

void FBSDemainFx::EchoHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& HitDir, const FBSDemainTarget& Target, const FVector& Eye)
{
	using namespace BSDemainFxDetail;
	// Un écho peut frapper face à la caméra (Élan inversé) : les éclats sortent toujours de la face visible
	const FVector Hit = Flat(HitDir);
	const FVector Along = FVector::DotProduct(Hit, Target.Feet - Eye) >= 0.0 ? Hit : Hit * -1.0;
	const FVector Body = Target.Feet - Along * static_cast<double>(Target.RadiusCm + 60.f);
	FBSDemainFx Ghost;
	Ghost.LungeStart(Body, Along, true, 90.f, FVector::DotProduct(Yaw(Along, 90.f), Eye - Body) < 0.0);
	Sim.TimeShards(Ghost.Contact(Cfg, Body, Target, Eye), Cfg.DemainHeld.I(TEXT("lunge.echo_shards")), 4.f, 0.24f, Cfg.DemainRamp.Core, &Cfg.DemainSilk);
}

void FBSDemainFx::LungeEnd(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& To, float ClearCm)
{
	if (!bLunge)
	{
		return;
	}
	Clear = ClearCm;
	Lances(Sim, Cfg, To, false);
	bLunge = false;
	bStruck = false;
	TrailS = 0.f;
	if (bHeavyLunge)
	{
		HeavyHand = Hand;
	}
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
		FBSVfxSpear L = Lance(Cfg, NearEye, Chest + Out * static_cast<double>(Reach + Long), Out * -1.0, Long, FMath::Lerp(0.035f, 0.055f, K) * Cfg.DemainHeavy.Girth, U.N(TEXT("charge.life_s")), FMath::Lerp(0.8f, 1.5f, K));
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
		FBSVfxSpear L = Lance(Cfg, NearEye, Base, (DemainUp + Yaw(Out, 90.f) * 0.18).GetSafeNormal(), Tall, (K >= 1.f ? 0.08f : FMath::Lerp(0.04f, 0.06f, K)) * Cfg.DemainHeavy.Girth, 0.2f, K >= 1.f ? 1.3f : FMath::Lerp(0.5f, 1.f, K)); // pleine : le trait double, d'un coup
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
			bStruck = false;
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
			Sim.TimeShards(Frame.Feet + DemainUp * 105.0, 2 + FMath::FloorToInt(Born.Ratio * 4.f), 2.f + 1.5f * Born.Ratio, 0.2f, Cfg.DemainRamp.Body, &Cfg.DemainSilk);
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
