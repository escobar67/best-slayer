#include "Vfx/BSAaaLaser.h"

namespace BSAaaLaserDetail
{
	constexpr float MoteLife = 0.45f;
	constexpr float FluxEvery = 0.04f;

	FBSVfxEmit Some(int32 Count, float Speed, float Size, float Life)
	{
		FBSVfxEmit E;
		E.Count = Count;
		E.Speed = Speed;
		E.Size = Size;
		E.Life = Life;
		return E;
	}
}

bool FBSAaaLaserConfig::Load(const FBSFlatJson& Bosses, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FString Root(TEXT("mere_crachat.attacks.jet."));
	const auto Num = [&](const TCHAR* Key)
	{
		float V = 0.f;
		if (!Bosses.Number(Root + Key, V))
		{
			OutErrors.Add(Root + Key);
		}
		return V;
	};
	const auto Hex = [&](const TCHAR* Key)
	{
		FString Text;
		FBSRgb C;
		if (!Bosses.Text(Root + Key, Text) || !BSVfxMath::ParseHex(Text, C))
		{
			OutErrors.Add(Root + Key);
			return FLinearColor(0.1f, 1.f, 0.02f);
		}
		return BSVfxMath::ToLinear(C);
	};
	constexpr float M = BSVfxMath::CmPerM;
	WidthCm = Num(TEXT("width")) * M;
	Color = Hex(TEXT("beam.color"));
	Core = Hex(TEXT("beam.core"));
	Halo = Hex(TEXT("beam.halo"));
	const FLinearColor Spiral = Hex(TEXT("beam.spiral"));
	Lock = BSVfxMath::Mix(Hex(TEXT("reticle.lock_color")), Color, 0.45f); // vert acide franc : le jaune tirait vers l'or des récompenses
	OpenBurst = Num(TEXT("beam.open_burst"));
	OpenTime = Num(TEXT("beam.open_time"));
	SightCm = Num(TEXT("beam.sight_width")) * M;
	MuzzleFlare = Num(TEXT("beam.muzzle_flare"));
	ImpactFlare = Num(TEXT("beam.impact_flare"));
	ChargeRadiusCm = Num(TEXT("beam.charge_radius")) * M;
	ChargeMotes = FMath::RoundToInt(Num(TEXT("beam.charge_motes")));
	ChargeLight = Num(TEXT("beam.charge_light"));
	LightEnergy = Num(TEXT("beam.light"));
	LightRangeCm = Num(TEXT("beam.light_range")) * M;
	GroundLights = FMath::RoundToInt(Num(TEXT("beam.ground_lights")));
	GroundLight = Num(TEXT("beam.ground_light"));
	GroundRangeCm = Num(TEXT("beam.ground_light_range")) * M;
	ReticleEnergy = Num(TEXT("reticle.energy"));
	Layers.Reset();
	const float Energy = Num(TEXT("beam.energy"));
	const int32 Rows = Bosses.ArrayNum(Root + TEXT("beam.layers"));
	for (int32 I = 0; I < Rows; ++I)
	{
		const FString Base = FBSFlatJson::Key(Root + TEXT("beam.layers"), I) + TEXT(".");
		FBSAaaBeamLayer L;
		L.Radius = Bosses.NumberOr(Base + TEXT("radius"), 1.f);
		const FString Tint = Bosses.TextOr(Base + TEXT("tint"), TEXT("color"));
		L.Tint = Tint == TEXT("core") ? Core : Tint == TEXT("spiral") ? Spiral : Color;
		L.Energy = Bosses.NumberOr(Base + TEXT("energy"), 1.f) * Energy;
		// Les gaines larges laissent voir l'arène derrière elles ; leur rayon, celui qui touche, ne change pas
		if (L.Radius > 0.5f) { L.Energy *= 0.36f; }
		// Cœur étroit et déjà teinté : c'est l'acide qui brûle, pas un néon blanc
		else if (Tint == TEXT("core")) { L.Radius *= 0.62f; L.Tint = BSVfxMath::Mix(Core, Color, 0.45f); L.Energy *= 0.85f; }
		L.EdgePower = Bosses.NumberOr(Base + TEXT("edge_power"), 1.f);
		L.Streaks = Bosses.NumberOr(Base + TEXT("streaks"), 0.f);
		L.Rings = Bosses.NumberOr(Base + TEXT("rings"), 0.f);
		L.Erosion = Bosses.NumberOr(Base + TEXT("erosion"), 0.f);
		L.WispStretch = Bosses.NumberOr(Base + TEXT("wisp_stretch"), 9.f);
		L.WispSpeed = Bosses.NumberOr(Base + TEXT("wisp_speed"), 18.f);
		L.Wobble = Bosses.NumberOr(Base + TEXT("wobble"), 0.1f);
		Layers.Add(L);
	}
	if (Rows == 0)
	{
		OutErrors.Add(Root + TEXT("beam.layers"));
	}
	return OutErrors.Num() == Before;
}

float FBSAaaLaser::Beat(float Hz) const
{
	return 0.5f + 0.5f * FMath::Sin(Time * 2.f * PI * (bCalm ? FMath::Min(Hz, 1.5f) : Hz));
}

void FBSAaaLaser::Plasma(const FBSAaaView& View, const FVector& At, const FVector& Lean, float SizeCm, float EnergyShare, int32 Seed, FBSVfxMesh& Glow) const
{
	using BSVfxMath::WithAlpha;
	using BSVfxMath::Hash;
	const FVector2D Sharp(0.0, -1.0);
	const auto Around = [&](float A) { return View.Right * FMath::Cos(A) + View.Up * FMath::Sin(A); };
	// Bruit continu en temps : la boule bouillonne, elle ne clignote pas
	const auto Boil = [&](int32 I, float Hz)
	{
		const float T = Time * (bCalm ? FMath::Min(Hz, 1.5f) : Hz) + 7.f * Hash(I, Seed);
		const int32 K = FMath::FloorToInt(T);
		const float F = T - static_cast<float>(K);
		return FMath::Lerp(Hash(I * 31 + K, Seed + 1), Hash(I * 31 + K + 1, Seed + 1), F * F * (3.f - 2.f * F));
	};
	// Vers le bas, la matière s'étale avant le sol : jamais une boule tranchée par la dalle
	const float Clear0 = FMath::Max(static_cast<float>(At.Z) - Pose.FloorZ, 5.f);
	const auto Room = [&](const FVector& D, float Reach) { return D.Z < -0.02 ? FMath::Min(static_cast<float>(Clear0 / (-D.Z * Reach)), 1.f) : 1.f; };
	constexpr int32 Sides = 18;
	const FLinearColor Clear = WithAlpha(Config.Color, 0.f);
	for (int32 I = 0; I < Sides; ++I)
	{
		const float A0 = 2.f * PI * static_cast<float>(I) / Sides, A1 = 2.f * PI * static_cast<float>(I + 1) / Sides;
		const auto Rim = [&](int32 K, float A) { const FVector D = Around(A); const float Reach = SizeCm * FMath::Lerp(0.42f, 0.68f, Boil(K % Sides, 4.f)); return D * (Reach * Room(D, Reach * 1.5f)); };
		const FVector R0 = Rim(I, A0), R1 = Rim(I + 1, A1);
		Glow.Tri(At, At + R0 * 0.55, At + R1 * 0.55, WithAlpha(Config.Core, 0.75f * EnergyShare), WithAlpha(Config.Color, 0.3f * EnergyShare), WithAlpha(Config.Color, 0.3f * EnergyShare), Sharp, Sharp, Sharp);
		Glow.Quad(At + R0 * 0.55, At + R1 * 0.55, At + R1 * 1.5, At + R0 * 1.5, WithAlpha(Config.Color, 0.3f * EnergyShare), WithAlpha(Config.Color, 0.3f * EnergyShare), Clear, Clear, Sharp, Sharp, Sharp, Sharp);
	}
	// Langues de matière : larges, déchirées par le bruit du matériau, plus longues du côté où la matière part
	constexpr int32 Tongues = 9;
	const FVector Pull(FVector::DotProduct(Lean, View.Right), FVector::DotProduct(Lean, View.Up), 0.0);
	for (int32 I = 0; I < Tongues; ++I)
	{
		const float A = 2.f * PI * (static_cast<float>(I) + 0.8f * Hash(I, Seed + 5)) / Tongues + 0.5f * (Boil(I + 40, 1.2f) - 0.5f);
		const FVector D = Around(A);
		const float Toward = 0.6f + 0.35f * static_cast<float>(FMath::Max(Pull.X * FMath::Cos(A) + Pull.Y * FMath::Sin(A), 0.0));
		const float Raw = SizeCm * Toward * FMath::Lerp(0.7f, 1.35f, Boil(I + 60, 3.f)), Long = Raw * Room(D, Raw * 1.1f);
		const FVector W = (View.Up * FMath::Cos(A) - View.Right * FMath::Sin(A)) * (SizeCm * FMath::Lerp(0.16f, 0.3f, Hash(I, Seed + 6)));
		const FVector Bend = W * (1.6 * (Boil(I + 80, 1.6f) - 0.5f));
		const double Cell = 10.0 * (1 + (I + Seed) % 8);
		const FVector Mid = At + D * (Long * 0.55f) + Bend * 0.4, End = At + D * Long + Bend;
		const FLinearColor Hot = WithAlpha(I % 3 == 0 ? Config.Core : Config.Color, 0.6f * EnergyShare), Warm = WithAlpha(Config.Color, 0.42f * EnergyShare);
		Glow.Quad(At - W * 0.5, At + W * 0.5, Mid + W, Mid - W, Hot, Hot, Warm, Warm, FVector2D(-1.0, Cell), FVector2D(1.0, Cell), FVector2D(1.0, Cell + 0.5), FVector2D(-1.0, Cell + 0.5));
		Glow.Quad(Mid - W, Mid + W, End + W * 0.35, End - W * 0.35, Warm, Warm, Clear, Clear, FVector2D(-1.0, Cell + 0.5), FVector2D(1.0, Cell + 0.5), FVector2D(1.0, Cell + 0.99), FVector2D(-1.0, Cell + 0.99));
	}
}

float FBSAaaLaser::Open() const
{
	return Pose.bFiring ? 1.f + Config.OpenBurst * (1.f - FMath::Clamp(FiredT / FMath::Max(Config.OpenTime, 0.01f), 0.f, 1.f)) : 1.f;
}

float FBSAaaLaser::LayerRadius(const FBSAaaBeamLayer& L) const
{
	// La gaine la plus large EST la zone qui frappe ; l'ouverture gonfle le cœur, jamais au-delà de ce bord
	const float Edge = Config.HalfWidthCm() * FMath::Lerp(0.3f, 1.f, Pose.Fire);
	return FMath::Min(L.Radius * Open(), 1.f) * Edge;
}

float FBSAaaLaser::LayerIntensity(const FBSAaaBeamLayer& L) const
{
	return Pose.bFiring ? L.Energy * Pose.Fire * FMath::Lerp(1.f, 1.4f, Open() - 1.f) : 0.f;
}

void FBSAaaLaser::Clear()
{
	Pose = FBSAaaLaserPose();
	Motes.Reset();
	bWasFiring = bWasLocked = false;
	FiredT = MoteDebt = FluxDebt = CrackleIn = 0.f;
}

void FBSAaaLaser::Step(const FBSAaaLaserPose& NewPose, float Dt, FBSVfxSim& Sim, const FBSVfxConfig& Vfx)
{
	using namespace BSAaaLaserDetail;
	Pose = NewPose;
	Time += Dt;
	if (!Pose.bShown)
	{
		Clear();
		return;
	}
	const auto Rnd = [this](int32 Channel) { return BSVfxMath::Hash(Serial, Channel); };
	const FVector Up(0, 0, 1);
	const FVector Back = -Pose.Dir;
	const FVector Hit = End();
	const FVector HitSpray = (Up * 0.6 + Back).GetSafeNormal();
	const float Load = Pose.bFiring ? 0.f : Pose.Charge;

	// Gueule qui chauffe : des gouttes de lumière aspirées vers elle, de plus en plus denses
	if (Load > 0.05f)
	{
		MoteDebt += Dt * static_cast<float>(Config.ChargeMotes) / MoteLife * FMath::Lerp(0.15f, 1.f, Load);
		while (MoteDebt >= 1.f && Motes.Num() < Config.ChargeMotes)
		{
			MoteDebt -= 1.f;
			++Serial;
			FMote M;
			const float Sin = 2.f * Rnd(1) - 1.f;
			M.Off = (BSVfxMath::Yaw(FVector(1, 0, 0), 360.f * Rnd(2)) * FMath::Sqrt(1.f - Sin * Sin) + Up * Sin) * (Config.ChargeRadiusCm * FMath::Lerp(0.55f, 1.f, Rnd(3)));
			M.Age = -0.1f * Rnd(4);
			Motes.Add(M);
		}
		MoteDebt = FMath::Min(MoteDebt, 2.f);
	}
	for (FMote& M : Motes)
	{
		M.Age += Dt;
	}
	Motes.RemoveAll([](const FMote& M) { return M.Age >= MoteLife; });
	if (Load >= 0.25f)
	{
		CrackleIn -= Dt;
		if (CrackleIn <= 0.f)
		{
			++Serial;
			CrackleIn = FMath::Lerp(0.22f, 0.05f, Load);
			Sim.Burst(Vfx.Bursts.Sparks, Some(3 + FMath::RoundToInt(6.f * Load), 0.5f, 0.8f, 0.6f), Pose.Mouth, (Pose.Dir + Up * (Rnd(5) - 0.3f)).GetSafeNormal(), Config.Color);
		}
	}
	if (Pose.bLocked && !bWasLocked && !Pose.bFiring)
	{
		// Verrou : la cible claque, une gerbe courte le dit même sans regarder le boss
		Sim.Burst(Vfx.Bursts.Sparks, Some(14, 0.7f, 1.f, 0.7f), Pose.ReticleAt, Up, Config.Lock);
		FBSVfxLight L;
		L.At = Pose.ReticleAt;
		L.Color = Config.Lock;
		L.Energy = 3.f;
		L.RangeCm = 350.f;
		L.Life = 0.22f;
		Sim.Add(L);
	}
	if (Pose.bFiring && !bWasFiring)
	{
		FiredT = 0.f;
		Sim.Burst(Vfx.Bursts.Flare, Some(2, 1.f, Config.MuzzleFlare * 1.6f, 1.2f), Pose.Mouth, Pose.Dir, Config.Core);
		Sim.Burst(Vfx.Bursts.Sparks, Some(36, 1.4f, 1.3f, 1.f), Pose.Mouth, Pose.Dir, Config.Color);
		Sim.Burst(Vfx.Bursts.Smoke, Some(6, 1.f, 1.6f, 1.f), Pose.Mouth, Up, Vfx.Soot);
		Sim.Burst(Vfx.Bursts.Flare, Some(2, 1.f, Config.ImpactFlare * 0.5f, 1.2f), Hit, HitSpray, Config.Core);
		Sim.Burst(Vfx.Bursts.Sparks, Some(28, 1.4f, 1.4f, 1.f), Hit, HitSpray, Config.Color);
		Sim.Burst(Vfx.Bursts.Rock, Some(6, 1.f, 1.2f, 1.f), Hit, HitSpray, Vfx.Stone);
		Sim.Burst(Vfx.Bursts.Smoke, Some(8, 1.f, 2.f, 1.f), Hit, HitSpray, Vfx.Soot);
		Sim.Burst(Vfx.Bursts.Embers, Some(18, 1.2f, 1.f, 1.f), Hit, HitSpray, Config.Color);
	}
	if (Pose.bFiring)
	{
		FiredT += Dt;
		FluxDebt += Dt;
		while (FluxDebt >= FluxEvery)
		{
			FluxDebt -= FluxEvery;
			++Serial;
			Sim.Burst(Vfx.Bursts.Sparks, Some(10, 1.5f, 1.2f, 0.8f), Hit, HitSpray, Serial % 3 == 0 ? Config.Core : Config.Color);
			if (Serial % 2 == 0)
			{
				Sim.Burst(Vfx.Bursts.Smoke, Some(1, 1.f, 2.f, 1.f), Hit, HitSpray, Vfx.Soot);
				Sim.Burst(Vfx.Bursts.Rock, Some(1, 1.f, 1.f, 1.f), Hit, HitSpray, Vfx.Stone);
			}
			// Gouttes arrachées tout le long du rayon et poussière soufflée au sol
			const float Along = 0.08f + 0.88f * BSVfxMath::Wrap(0.618f * static_cast<float>(Serial), 1.f);
			const FVector P = Pose.Mouth + Pose.Dir * (Pose.LengthCm * Along);
			const FVector Side = FVector(-Pose.Dir.Y, Pose.Dir.X, 0.0) * (Rnd(6) < 0.5f ? -1.0 : 1.0);
			Sim.Burst(Vfx.Bursts.Embers, Some(3, 1.4f, 1.f, 0.7f), P + Side * (Config.HalfWidthCm() * 0.7f), (Pose.Dir + Side * 0.6 + Up * 0.3).GetSafeNormal(), Config.Color);
			Sim.Burst(Vfx.Bursts.Smoke, Some(1, 1.2f, 1.2f, 0.9f), FVector(P.X, P.Y, Pose.FloorZ + 12.0) + Side * Config.HalfWidthCm(), (Side + Up * 0.35).GetSafeNormal(), Vfx.Soot);
		}
	}
	bWasFiring = Pose.bFiring;
	bWasLocked = Pose.bLocked;
}

void FBSAaaLaser::Lights(TArray<FBSVfxLight>& Out) const
{
	if (!Pose.bShown)
	{
		return;
	}
	const auto Hold = [&Out](const FVector& At, const FLinearColor& C, float Energy, float Range)
	{
		FBSVfxLight L;
		L.At = At;
		L.Color = C;
		L.Energy = Energy;
		L.RangeCm = Range;
		L.Life = 1.f;
		L.Age = 0.0001f;
		Out.Add(L);
	};
	const float Flicker = 1.f - 0.18f * Beat(FMath::Lerp(1.4f, 6.f, Pose.Charge));
	Hold(Pose.Mouth, Config.Halo, FMath::Max(Config.LightEnergy * Pose.Fire, Config.ChargeLight * Pose.Charge * Pose.Charge * Flicker), Config.LightRangeCm);
	if (Pose.bFiring)
	{
		Hold(End() - Pose.Dir * 80.0, Config.Halo, Config.LightEnergy * Pose.Fire, Config.LightRangeCm);
		for (int32 I = 0; I < Config.GroundLights; ++I)
		{
			const FVector P = Pose.Mouth + Pose.Dir * (Pose.LengthCm * (static_cast<float>(I) + 0.7f) / (static_cast<float>(Config.GroundLights) + 0.4f));
			Hold(FVector(P.X, P.Y, Pose.FloorZ + 130.0), Config.Color, Config.GroundLight * Pose.Fire * 0.25f, Config.GroundRangeCm);
		}
	}
}

void FBSAaaLaser::Build(const FBSAaaView& View, float EnergyRef, FBSVfxMesh& Glow) const
{
	if (!Pose.bShown)
	{
		return;
	}
	using BSVfxMath::WithAlpha;
	const FVector2D Sharp(0.0, -1.0);
	const auto Power = [EnergyRef](float Energy) { return FMath::Clamp(Energy / FMath::Max(EnergyRef, 0.1f), 0.f, 1.f); };
	const FVector Hit = End();
	const FVector Mid = Pose.Mouth + Pose.Dir * (Pose.LengthCm * 0.5f);
	const FVector Across = FVector::CrossProduct(Pose.Dir, (Mid - View.At).GetSafeNormal()).GetSafeNormal();
	if (!Pose.bFiring)
	{
		// Trait de visée : cœur fin et bords fondus, il s'épaissit et tremble avec la chauffe
		const float K = 0.35f + 0.65f * Pose.Charge * (0.5f + 0.5f * Beat(4.8f));
		const float Half = Config.SightCm * 0.5f * FMath::Lerp(0.6f, 1.6f, Pose.Charge);
		const FLinearColor C = WithAlpha(Pose.bLocked ? Config.Lock : Config.Color, Power(1.3f * K)), Out = WithAlpha(Config.Color, 0.f);
		const FVector S = Across * Half, Thin = Across * (Half * 0.16f);
		Glow.Quad(Pose.Mouth - Thin, Pose.Mouth + Thin, Hit + Thin, Hit - Thin, C, C, C, C, Sharp, Sharp, Sharp, Sharp);
		const FLinearColor Soft = WithAlpha(Config.Color, Power(0.4f * K));
		Glow.Quad(Pose.Mouth, Pose.Mouth + S, Hit + S, Hit, Soft, Out, Out, Soft, Sharp, Sharp, Sharp, Sharp);
		Glow.Quad(Pose.Mouth, Pose.Mouth - S, Hit - S, Hit, Soft, Out, Out, Soft, Sharp, Sharp, Sharp, Sharp);
	}
	for (const FMote& M : Motes)
	{
		if (M.Age < 0.f)
		{
			continue;
		}
		const float T = M.Age / BSAaaLaserDetail::MoteLife;
		const float Pull = 1.f - T * T;
		const FVector P = Pose.Mouth + M.Off * Pull;
		const FVector Tail = Pose.Mouth + M.Off * FMath::Min(Pull + 0.05f + 0.12f * T, 1.f);
		const FVector Side = FVector::CrossProduct(M.Off.GetSafeNormal(), View.Fwd).GetSafeNormal() * (3.0 + 2.0 * T);
		Glow.Tri(P - Side, P + Side, Tail, WithAlpha(Config.Core, Power(3.f * T)), WithAlpha(Config.Color, Power(3.f * T)), WithAlpha(Config.Color, 0.f), Sharp, Sharp, Sharp);
	}
	const float Flicker = 1.f - 0.18f * Pose.Charge * Beat(FMath::Lerp(1.4f, 6.f, Pose.Charge));
	const float MouthK = FMath::Max(Pose.Charge * Pose.Charge * Flicker, Pose.Fire * Open());
	if (MouthK > 0.01f)
	{
		Plasma(View, Pose.Mouth - View.Fwd * 40.0, Pose.bFiring ? Pose.Dir : -Pose.Dir, Config.MuzzleFlare * 100.f * FMath::Lerp(0.2f, 1.f, FMath::Min(MouthK, 1.f)) * (1.f + 0.6f * Pose.Fire), Power(1.2f + 1.6f * MouthK), 3, Glow);
	}
	if (Pose.bFiring)
	{
		Plasma(View, Hit - Pose.Dir * 30.0 - View.Fwd * 40.0, FVector(0, 0, 0.8) - Pose.Dir * 0.6, Config.ImpactFlare * 55.f * FMath::Lerp(0.5f, 1.f, Pose.Fire) * Open(), Power(2.6f * Pose.Fire), 11, Glow);
		// Trois filaments qui s'enroulent autour du cœur et filent vers l'impact, dans la gaine qui frappe
		const FVector Wide = FVector::CrossProduct(FVector(0, 0, 1), Pose.Dir).GetSafeNormal(), Tall = FVector::CrossProduct(Pose.Dir, Wide);
		constexpr int32 Strands = 3, Steps = 110;
		for (int32 S = 0; S < Strands; ++S)
		{
			const auto Spot = [&](float T)
			{
				const float Far = T * Pose.LengthCm;
				const float A = 2.f * PI * (static_cast<float>(S) / Strands + Far / (1150.f + 310.f * static_cast<float>(S)) + 0.12f * FMath::Sin(Far / 410.f - Time * 5.f + 1.7f * static_cast<float>(S))) - Time * (7.f + 2.f * static_cast<float>(S));
				const float Bulge = Config.HalfWidthCm() * Pose.Fire * (0.2f + 0.06f * FMath::Sin(Far / 320.f - Time * 9.f + 2.1f * static_cast<float>(S))) * FMath::Min(T * 6.f, 1.f);
				return Pose.Mouth + Pose.Dir * Far + (Wide * FMath::Cos(A) + Tall * FMath::Sin(A)) * Bulge;
			};
			for (int32 I = 0; I < Steps; ++I)
			{
				const float T0 = static_cast<float>(I) / Steps, T1 = static_cast<float>(I + 1) / Steps;
				const FVector P0 = Spot(T0), P1 = Spot(T1);
				const FVector N = FVector::CrossProduct((P1 - P0).GetSafeNormal(), (P0 - View.At).GetSafeNormal()).GetSafeNormal() * ((S == 0 ? 7.0 : 4.5) * FMath::Clamp((P0 - View.At).Size() / 900.0, 0.3, 1.0)); // fin près de l'œil : le héros reste lisible
				const float K = FMath::Min(1.f, 8.f * (1.f - T1) + 0.15f) * Power(1.5f * Pose.Fire) * BSVfxMath::SmoothStep(420.f, 1100.f, static_cast<float>((P0 - View.At).Size()));
				const FLinearColor C = WithAlpha(Config.Color, K);
				const double Cell = 10.0 * (1 + S);
				const double V0 = BSVfxMath::Wrap(T0 * 8.f, 1.f), V1 = FMath::Min(V0 + 8.0 / Steps, 0.99);
				Glow.Quad(P0 - N, P0 + N, P1 + N, P1 - N, C, C, C, C, FVector2D(-1.0, Cell + V0), FVector2D(1.0, Cell + V0), FVector2D(1.0, Cell + V1), FVector2D(-1.0, Cell + V1));
			}
		}
		return;
	}
	// Cible verticale face à la caméra, sur le héros visé : quatre arcs qui se resserrent, puis claquent au verrou
	const FVector C = Pose.ReticleAt - View.Fwd * 60.0;
	const float Throb = Pose.bLocked ? 0.4f + 0.6f * Beat(4.5f) : 0.8f;
	const FLinearColor Tint = WithAlpha(Pose.bLocked ? Config.Lock : Config.Color, Power(Config.ReticleEnergy * 0.8f * Throb));
	const float Spin = Pose.bLocked ? PI * 0.25f : Time * 1.6f;
	const auto Around = [&](float A, float R) { return C + (View.Right * FMath::Cos(A) + View.Up * FMath::Sin(A)) * R; };
	const auto Arc = [&](float A0, float A1, float R, float Thick)
	{
		constexpr int32 Steps = 7;
		for (int32 I = 0; I < Steps; ++I)
		{
			const float T0 = FMath::Lerp(A0, A1, static_cast<float>(I) / Steps), T1 = FMath::Lerp(A0, A1, static_cast<float>(I + 1) / Steps);
			Glow.Quad(Around(T0, R - Thick), Around(T1, R - Thick), Around(T1, R + Thick), Around(T0, R + Thick), Tint, Tint, Tint, Tint, Sharp, Sharp, Sharp, Sharp);
		}
	};
	const float R = Pose.ReticleCm;
	for (int32 Q = 0; Q < 4; ++Q)
	{
		const float A = Spin + PI * 0.5f * static_cast<float>(Q);
		const float Gap = Pose.bLocked ? 0.1f : 0.3f;
		Arc(A + Gap, A + PI * 0.5f - Gap, R * 0.9f, FMath::Max(R * 0.028f, 1.6f));
		// Crans vers le centre : ils pointent le buste, plus longs une fois verrouillés
		const FVector In = Around(A, R * (Pose.bLocked ? 0.42f : 0.62f)), Tip = Around(A, R * 1.02f);
		const FVector W = FVector::CrossProduct((Tip - In).GetSafeNormal(), View.Fwd) * FMath::Max(R * 0.035, 2.0);
		Glow.Tri(Tip - W, Tip + W, In, Tint, Tint, Tint, Sharp, Sharp, Sharp);
	}
}
