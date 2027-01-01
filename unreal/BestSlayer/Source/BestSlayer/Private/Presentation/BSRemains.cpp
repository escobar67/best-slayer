#include "Presentation/BSRemains.h"

#include "Vfx/BSVfxRecipes.h"

namespace BSRemainsDetail
{
	constexpr double RemainCm = 100.0;
	constexpr float RemainPi = 3.14159265f;
	/** Pas fixe : la chute ne dépend pas du nombre d'images par seconde. */
	constexpr float StepS = 1.f / 120.f;
	const FVector Sky(0, 0, 1);

	FVector Around(float Angle) { return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0); }

	FBSVfxEmit Puffs(float Count, float Speed, float Size, float Life, float Alpha = 1.f, float RadiusCm = 0.f)
	{
		FBSVfxEmit E;
		E.Count = FMath::Max(FMath::RoundToInt(Count), 1);
		E.Speed = Speed;
		E.Size = Size;
		E.Life = Life;
		E.Alpha = Alpha;
		E.Radius = RadiusCm;
		return E;
	}
}

bool FBSRemainBox::Load(const FBSFlatJson& Json, const FString& Boss, const FString& Piece)
{
	const FString Row = FBSFlatJson::Key(Boss, Piece);
	if (Json.ArrayNum(Row + TEXT(".half")) != 3)
	{
		return false;
	}
	const auto Read = [&Json, &Row](const TCHAR* Name)
	{
		const FString List = Row + TEXT(".") + Name;
		return FVector(Json.NumberOr(FBSFlatJson::Key(List, 0), 0.f), Json.NumberOr(FBSFlatJson::Key(List, 1), 0.f), Json.NumberOr(FBSFlatJson::Key(List, 2), 0.f));
	};
	Joint = Read(TEXT("joint"));
	Center = Read(TEXT("center"));
	Half = Read(TEXT("half"));
	return true;
}

double FBSRemainPiece::HalfHeight() const
{
	return FMath::Abs(Turn.Rotate(FVector(1, 0, 0)).Z) * Half.X + FMath::Abs(Turn.Rotate(FVector(0, 1, 0)).Z) * Half.Y + FMath::Abs(Turn.Rotate(FVector(0, 0, 1)).Z) * Half.Z;
}

bool FBSRemainPiece::LayFlat(double MaxRad)
{
	const FVector Thin = Half.X <= Half.Y && Half.X <= Half.Z ? FVector(1, 0, 0) : (Half.Y <= Half.Z ? FVector(0, 1, 0) : FVector(0, 0, 1));
	const FVector Now = Turn.Rotate(Thin);
	const FVector Goal(0, 0, Now.Z >= 0.0 ? 1.0 : -1.0);
	const double Left = FMath::Acos(FMath::Clamp(FVector::DotProduct(Now, Goal), -1.0, 1.0));
	if (Left < 0.004)
	{
		return true;
	}
	const FVector Hinge = FVector::CrossProduct(Now, Goal).GetSafeNormal();
	Turn = (FBSPoseQuat::AroundAxis(Hinge, FMath::Min(Left, MaxRad)) * Turn).Normalized();
	return Left <= MaxRad;
}

void FBSRemainPiece::StepOnce(float Dt, float GravityCm, double FloorZ, float Bounce, float Friction, bool& bHit)
{
	const double T = static_cast<double>(Dt);
	Velocity.Z -= static_cast<double>(GravityCm) * T;
	Center = Center + Velocity * T;
	if (Spin != 0.f)
	{
		Turn = (FBSPoseQuat::AroundAxis(Axis, static_cast<double>(Spin * Dt)) * Turn).Normalized();
	}
	bool bFlat = bBody;
	if (bLanded && !bBody)
	{
		bFlat = LayFlat(5.0 * T);
	}
	const double Rest = FloorZ + HalfHeight();
	if (Center.Z > Rest)
	{
		return;
	}
	Center.Z = Rest;
	if (Velocity.Z < 0.0)
	{
		bHit = bHit || !bLanded;
		bLanded = true;
		// Sous 0,6 m/s, plus de rebond : il glisse et se couche
		const bool bStill = Velocity.Z > -60.0 - static_cast<double>(GravityCm) * T;
		const double Keep = bStill ? FMath::Pow(static_cast<double>(Friction), T * 12.0) : static_cast<double>(Friction);
		Velocity = FVector(Velocity.X * Keep, Velocity.Y * Keep, bStill ? 0.0 : -Velocity.Z * static_cast<double>(Bounce));
		Spin = bStill ? 0.f : Spin * 0.45f;
	}
	if (bFlat && Velocity.Size() < 30.0)
	{
		Velocity = FVector::ZeroVector;
		Spin = 0.f;
		bRest = true;
	}
}

bool FBSRemainPiece::Step(float Dt, float GravityCm, double FloorZ, float Bounce, float Friction)
{
	bool bHit = false;
	float Left = FMath::Min(Dt, 0.1f);
	while (Left > 1.0e-5f && !bRest)
	{
		const float Now = FMath::Min(Left, BSRemainsDetail::StepS);
		StepOnce(Now, GravityCm, FloorZ, Bounce, Friction, bHit);
		Left -= Now;
	}
	return bHit;
}

void FBSRopeGrip::Take(const FHolder& Holder, const FVector& Link)
{
	const FVector Out = Link - Holder.At;
	Local = FVector(FVector::DotProduct(Out, Holder.X), FVector::DotProduct(Out, Holder.Y), FVector::DotProduct(Out, Holder.Z));
}

FVector FBSRopeGrip::Where(const FHolder& Holder) const
{
	return Holder.At + Holder.X * Local.X + Holder.Y * Local.Y + Holder.Z * Local.Z;
}

void FBSRemainRope::Start(const TArray<FVector>& Joints, const FBSVfxSheet& Cfg)
{
	Points = Joints;
	Before = Joints;
	Lengths.Reset();
	for (int32 I = 0; I + 1 < Points.Num(); ++I)
	{
		Lengths.Add(FMath::Max((Points[I + 1] - Points[I]).Size(), 0.1));
	}
	GravityCm = Cfg.N(TEXT("gravity"), 14.f) * 100.f;
	Drag = Cfg.N(TEXT("drag"), 0.5f);
	RadiusCm = Cfg.N(TEXT("radius"), 0.08f) * 100.f;
	Friction = FMath::Clamp(Cfg.N(TEXT("friction"), 0.6f), 0.f, 1.f);
	Iterations = FMath::Max(Cfg.I(TEXT("iterations"), 10), 1);
	MostCmS = static_cast<double>(Cfg.N(TEXT("most_mps"), 0.f)) * 100.0;
	Debt = 0.f;
}

void FBSRemainRope::StepOnce(const FVector& Hand, float Dt, double FloorZ)
{
	const double Keep = 1.0 - static_cast<double>(FMath::Clamp(Drag * Dt * 4.f, 0.f, 0.5f));
	const double Low = FloorZ + static_cast<double>(RadiusCm);
	for (int32 I = 1; I < Points.Num(); ++I)
	{
		FVector Move = (Points[I] - Before[I]) * Keep;
		if (MostCmS > 0.0)
		{
			// Le fer est lourd : la main qui s'effondre le traîne, elle ne le fouette pas en l'air
			const double Most = MostCmS * static_cast<double>(Dt);
			const FVector Flat(Move.X, Move.Y, 0.0);
			Move = Flat.GetSafeNormal() * FMath::Min(Flat.Size(), Most) + BSRemainsDetail::Sky * FMath::Min(Move.Z, Most * 0.15);
		}
		Before[I] = Points[I];
		Points[I] = Points[I] + Move - BSRemainsDetail::Sky * static_cast<double>(GravityCm * Dt * Dt);
	}
	Points[0] = Hand;
	Before[0] = Hand;
	for (int32 Pass = 0; Pass < Iterations; ++Pass)
	{
		for (int32 I = 0; I + 1 < Points.Num(); ++I)
		{
			const FVector Link = Points[I + 1] - Points[I];
			const double Long = FMath::Max(Link.Size(), 0.01);
			const FVector Fix = Link * ((Long - Lengths[I]) / Long);
			if (I == 0)
			{
				Points[I + 1] = Points[I + 1] - Fix;
			}
			else
			{
				Points[I] = Points[I] + Fix * 0.5;
				Points[I + 1] = Points[I + 1] - Fix * 0.5;
			}
		}
		for (int32 I = 1; I < Points.Num(); ++I)
		{
			if (Points[I].Z < Low)
			{
				Points[I].Z = Low;
				const double Stick = static_cast<double>(Friction);
				Before[I] = FVector(FMath::Lerp(Before[I].X, Points[I].X, Stick), FMath::Lerp(Before[I].Y, Points[I].Y, Stick), Low);
			}
		}
	}
}

void FBSRemainRope::Step(const FVector& Hand, float Dt, double FloorZ)
{
	if (!IsRunning())
	{
		return;
	}
	constexpr float RopeStep = 1.f / 60.f;
	Debt += FMath::Min(Dt, 0.1f);
	while (Debt >= RopeStep)
	{
		Debt -= RopeStep;
		StepOnce(Hand, RopeStep, FloorZ);
	}
}

namespace BSRemains
{
	using namespace BSRemainsDetail;

	FVector LaunchVelocity(const FVector& Offset, int32 Seed, const FVector2D& SpeedMS, const FVector2D& UpMS)
	{
		FVector Flat(Offset.X, Offset.Y, 0.0);
		if (Flat.Size() < 5.0)
		{
			Flat = Around(BSVfxMath::Hash(Seed, 1) * 2.f * RemainPi);
		}
		const FVector Out = FBSPoseQuat::AroundAxis(Sky, static_cast<double>((BSVfxMath::Hash(Seed, 2) - 0.5f) * 0.9f)).Rotate(Flat.GetSafeNormal());
		return Out * (FMath::Lerp(SpeedMS.X, SpeedMS.Y, static_cast<double>(BSVfxMath::Hash(Seed, 3))) * RemainCm)
			+ Sky * (FMath::Lerp(UpMS.X, UpMS.Y, static_cast<double>(BSVfxMath::Hash(Seed, 4))) * RemainCm);
	}

	float LightLevel(float U, int32 Flicker, float FlickerS, float FadeS)
	{
		if (U < 0.f)
		{
			return 1.f;
		}
		if (U < FlickerS && Flicker > 0)
		{
			const int32 Turn = static_cast<int32>(U / (FlickerS / static_cast<float>(Flicker * 2)));
			return Turn % 2 == 0 ? 0.f : FMath::Max(1.f - 0.25f * static_cast<float>(Turn / 2 + 1), 0.f);
		}
		const float Last = Flicker > 0 ? FMath::Max(1.f - 0.25f * static_cast<float>(Flicker), 0.f) : 1.f;
		return FMath::Clamp(Last * (1.f - (U - FlickerS) / FMath::Max(FadeS, 0.01f)), 0.f, 1.f);
	}

	void Puff(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Shatter, const FString& Row, const FVector& At, float K)
	{
		const float Alpha = Shatter.N(Row + TEXT(".alpha"), 0.6f) * (1.f - 0.6f * FMath::Clamp(K, 0.f, 1.f));
		Sim.Burst(Cfg.Bursts.Smoke, Puffs(Shatter.N(Row + TEXT(".count"), 2.f), Shatter.N(Row + TEXT(".speed"), 0.7f), Shatter.N(Row + TEXT(".size"), 1.f), Shatter.N(Row + TEXT(".life"), 1.6f), Alpha),
			At, Sky, BSVfxMath::HexToLinear(Shatter.Json.TextOr(Row + TEXT(".color"), TEXT("#2B2523")), FLinearColor(0.02f, 0.02f, 0.02f)));
		if (const float Embers = Shatter.Json.NumberOr(Row + TEXT(".embers"), 0.f); Embers > 0.f)
		{
			Sim.Burst(Cfg.Bursts.Embers, Puffs(Embers, 0.6f, 0.7f, 1.f), At, Sky, BSVfxMath::HexToLinear(TEXT("#FF8A2A"), FLinearColor(1.f, 0.25f, 0.02f)));
		}
	}

	void Tear(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& At, const FVector& Way)
	{
		Sim.Burst(Cfg.Bursts.Sparks, Puffs(18.f, 1.3f, 1.2f, 1.2f), At, Way, Look.Flash);
		Sim.Burst(Cfg.Bursts.Scrap, Puffs(8.f, 1.2f, 1.1f, 1.2f, 1.f, 30.f), At, Way + Sky * 0.3, Cfg.Metal);
		Sim.Burst(Cfg.Bursts.Smoke, Puffs(5.f, 1.1f, 1.2f, 1.3f, 0.7f, 30.f), At, Way * 0.6 + Sky * 0.4, Cfg.Soot);
	}

	void Thud(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& Ground, float SizeCm)
	{
		Sim.FloorZ = static_cast<float>(Ground.Z);
		const float Big = FMath::Clamp(SizeCm / 150.f, 0.4f, 2.6f);
		const int32 Spots = FMath::RoundToInt(3.f + 2.f * Big);
		for (int32 I = 0; I < Spots; ++I)
		{
			const FVector D = Around((static_cast<float>(I) + 0.8f * BSVfxMath::Hash(I, 71)) * 2.f * RemainPi / static_cast<float>(Spots));
			Sim.Burst(Cfg.Bursts.Smoke, Puffs(2.f, 0.9f * Big, 0.7f * Big, 1.1f, 0.7f), Ground + D * static_cast<double>(SizeCm * 0.3f) + Sky * 12.0, D + Sky * 0.25, Look.Dust);
			Sim.Burst(Cfg.Bursts.Debris, Puffs(2.f * Big, 0.8f, 0.9f, 1.f), Ground + D * static_cast<double>(SizeCm * 0.25f) + Sky * 8.0, D * 0.7 + Sky, Look.DebrisColor);
		}
		Sim.Burst(Cfg.Bursts.Sparks, Puffs(6.f * Big, 0.8f, 0.9f, 1.f), Ground + Sky * 10.0, Sky, Look.Flash);
	}

	void Crash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Shatter, const FVector& Ground, float LifeS)
	{
		const FBSVfxSignature& Look = Cfg.SignatureOf(TEXT("grand_recycleur"));
		const float RadiusCm = Shatter.N(TEXT("crater.radius"), 4.2f) * 100.f;
		BSVfxRecipes::BossDisc(Sim, Cfg, Look, Ground, RadiusCm, false);
		const FLinearColor Ember = Shatter.Color(TEXT("crater.ember_color"));
		FBSVfxCrater C;
		C.At = Ground;
		C.RadiusCm = RadiusCm;
		C.YawDeg = 40.f;
		C.Life = LifeS;
		C.Heat = Shatter.N(TEXT("crater.heat"), 2.5f);
		Sim.Add(C);
		// Le souffle rase le sol par bouffées de plus en plus loin : jamais un anneau
		const float Wave = Shatter.N(TEXT("crater.wave_m"), 11.f) * 100.f;
		const float WaveS = Shatter.N(TEXT("crater.wave_s"), 0.9f);
		for (int32 I = 0; I < 14; ++I)
		{
			const FVector D = Around((static_cast<float>(I) + 0.7f * BSVfxMath::Hash(I, 73)) * 2.f * RemainPi / 14.f);
			for (int32 Step = 0; Step < 3; ++Step)
			{
				const float Share = FMath::Lerp(RadiusCm / Wave, 1.f, (static_cast<float>(Step) + BSVfxMath::Hash(I * 5 + Step, 74)) / 3.f);
				FBSVfxEmit Far = Puffs(2.f, 1.6f, 1.5f, 1.1f, 0.65f * (1.2f - Share));
				Far.DelayS = WaveS * Share;
				Sim.Burst(Cfg.Bursts.Smoke, Far, Ground + D * static_cast<double>(Wave * Share) + Sky * 15.0, D + Sky * 0.15, Look.Dust);
			}
		}
		Sim.Burst(Cfg.Bursts.Embers, Puffs(26.f, 2.f, 1.2f, 1.8f, 1.f, RadiusCm * 0.6f), Ground + Sky * 30.0, Sky, Ember);
	}

	void Splash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Shatter, const FVector& Belly, const FVector& Ground, float LifeS)
	{
		Sim.FloorZ = static_cast<float>(Ground.Z);
		const FLinearColor Slime = Shatter.Color(TEXT("puddle.splash_color"));
		// Sang visqueux, sombre et mat : le vert vif reste réservé aux tirs
		const FLinearColor Stain = BSVfxMath::Mix(Shatter.Color(TEXT("puddle.color")), FLinearColor(0.f, 0.f, 0.f), 0.6f);
		const FLinearColor Mist = BSVfxMath::Mix(Slime, Stain, 0.8f);
		const float RadiusCm = Shatter.N(TEXT("puddle.radius"), 4.6f) * 100.f;
		const float Drops = Shatter.N(TEXT("puddle.splash"), 28.f);
		Sim.Burst(Cfg.Bursts.Debris, Puffs(Drops * 1.6f, 1.6f, 1.7f, 1.3f, 1.f, 90.f), Belly + Sky * 30.0, Sky, Slime);
		Sim.Burst(Cfg.Bursts.Smoke, Puffs(6.f, 1.1f, 2.2f, 1.5f, 0.3f, 140.f), Belly + Sky * 20.0, Sky, Mist);
		// Le ventre se vide : paquets jetés de tous côtés, puis coulures le long de leur chute
		for (int32 I = 0; I < 9; ++I)
		{
			const FVector D = Around((static_cast<float>(I) + 0.8f * BSVfxMath::Hash(I, 75)) * 2.f * RemainPi / 9.f);
			const double Far = static_cast<double>(RadiusCm * FMath::Lerp(0.35f, 0.95f, BSVfxMath::Hash(I, 76)));
			Sim.Burst(Cfg.Bursts.Debris, Puffs(4.f, 1.8f, 1.3f, 1.3f, 1.f, 25.f), Belly + D * 60.0, D + Sky * 0.8, Slime);
			FBSVfxEmit Late = Puffs(3.f, 0.7f, 0.9f, 0.8f, 1.f, 30.f);
			Late.DelayS = 0.25f + 0.35f * BSVfxMath::Hash(I, 77);
			Sim.Burst(Cfg.Bursts.Debris, Late, Ground + D * Far + Sky * 6.0, Sky, Stain);
		}
		// Taches mates qui se recouvrent : la flaque n'a pas de bord rond
		for (int32 I = 0; I < 4; ++I)
		{
			FBSVfxCrater C;
			const FVector D = Around(static_cast<float>(I) * 2.4f + 0.6f);
			C.At = Ground + D * static_cast<double>(I == 0 ? 0.f : RadiusCm * 0.42f);
			C.RadiusCm = RadiusCm * (I == 0 ? 0.72f : 0.34f + 0.16f * BSVfxMath::Hash(I, 78));
			C.YawDeg = 97.f * static_cast<float>(I);
			C.Life = LifeS;
			// Elle s'étale sous le ventre pendant que les gouttes retombent (boss_shatter.gd)
			C.GrowS = Shatter.N(TEXT("puddle.grow_s"), 2.2f);
			C.Alpha = 0.85f;
			C.Color = Stain;
			Sim.Add(C);
		}
	}

	void Veil(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Shatter, const FVector& Feet, int32 Index)
	{
		const double Wide = static_cast<double>(Shatter.N(TEXT("vanish.smoke_spread_m"), 4.f)) * RemainCm;
		const FVector At = Feet + FVector(static_cast<double>(BSVfxMath::Hash(Index, 25) - 0.5f) * Wide, static_cast<double>(BSVfxMath::Hash(Index, 26) - 0.5f) * Wide, 60.0);
		Sim.Burst(Cfg.Bursts.Smoke, Puffs(Shatter.N(TEXT("vanish.smoke_count"), 3.f), 0.8f, Shatter.N(TEXT("vanish.smoke_size"), 1.8f), 2.f, Shatter.N(TEXT("vanish.smoke_alpha"), 0.5f)), At, Sky, Shatter.Color(TEXT("vanish.smoke_color")));
	}
}
