#include "Vfx/BSAaaExtra.h"

#include "Vfx/BSAaaZone.h"

namespace BSAaaExtraDetail
{
	const FVector Up(0, 0, 1);

	FBSVfxEmit Some(int32 Count, float Speed = 1.f, float Size = 1.f, float Life = 1.f, float RadiusCm = 0.f, float Alpha = 1.f)
	{
		FBSVfxEmit E;
		E.Count = Count;
		E.Speed = Speed;
		E.Size = Size;
		E.Life = Life;
		E.Radius = RadiusCm;
		E.Alpha = Alpha;
		return E;
	}

	void Flash(FBSVfxSim& Sim, const FVector& At, const FLinearColor& C, float Energy, float RangeCm, float Life)
	{
		FBSVfxLight L;
		L.At = At;
		L.Color = C;
		L.Energy = Energy;
		L.RangeCm = RangeCm;
		L.Life = Life;
		Sim.Add(L);
	}

	/** Prisme fermé entre deux bouts, section carrée de demi-côté H. */
	void Bar(FBSVfxMesh& Solid, const FVector& A, const FVector& B, float H, float TipScale, const FLinearColor& Ca, const FLinearColor& Cb)
	{
		const FVector D = (B - A).GetSafeNormal();
		if (D.IsNearlyZero())
		{
			return;
		}
		FVector U, V;
		BSVfxMath::Basis(D, U, V);
		const FVector2D N(0.0, 0.0);
		FVector P[4], Q[4];
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector O = U * (I == 0 || I == 3 ? -H : H) + V * (I < 2 ? -H : H);
			P[I] = A + O;
			Q[I] = B + O * TipScale;
		}
		for (int32 I = 0; I < 4; ++I)
		{
			const int32 J = (I + 1) % 4;
			Solid.Quad(P[I], P[J], Q[J], Q[I], Ca, Ca, Cb, Cb, N, N, N, N);
		}
		Solid.Quad(P[0], P[1], P[2], P[3], Ca, Ca, Ca, Ca, N, N, N, N);
		Solid.Quad(Q[0], Q[1], Q[2], Q[3], Cb, Cb, Cb, Cb, N, N, N, N);
	}
}

FBSVfxRamp BSAaaRecipes::AcidRamp(const FBSVfxConfig& Cfg)
{
	FBSVfxRamp R;
	R.Core = BSVfxMath::Mix(Cfg.Acid.Hot, FLinearColor(1.f, 1.f, 1.f), 0.25f);
	R.Body = Cfg.Acid.Color;
	R.Deep = FLinearColor(Cfg.Acid.Color.R * 0.3f, Cfg.Acid.Color.G * 0.42f, Cfg.Acid.Color.B * 0.2f);
	R.Dust = Cfg.Soot;
	return R;
}

void BSAaaRecipes::AcidFlight(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& At, bool bDrip)
{
	using namespace BSAaaExtraDetail;
	const FBSVfxRamp Ramp = AcidRamp(Cfg);
	Sim.FeedTrail(Key, At, 26.f, 0.09f, 1.5f, Ramp);
	if (!bDrip) { return; }
	Sim.Burst(Cfg.Bursts.Embers, Some(1, 0.5f, 1.5f, 0.8f, 14.f), At, Up, Ramp.Body);
	Sim.Burst(Cfg.Bursts.Debris, Some(1, 0.4f, 0.6f, 0.7f, 10.f), At, Up, Ramp.Body);
}

void BSAaaRecipes::AcidSplash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, bool bFirst)
{
	const FBSVfxFoeStones Foe(Sim);
	using namespace BSAaaExtraDetail;
	const FBSVfxRamp Ramp = AcidRamp(Cfg);
	const int32 Salt = 17 + FMath::Abs(FMath::RoundToInt(static_cast<float>(Center.X + Center.Y * 3.0)));
	// Lambeaux de liquide : ils partent du cœur, s'arquent et retombent dans la zone, les plus longs sur son bord exact
	const int32 Ropes = bFirst ? 16 : 11;
	for (int32 I = 0; I < Ropes; ++I)
	{
		const float K = BSVfxMath::Hash(I, Salt), Far = I % 3 == 0 ? 0.94f : FMath::Lerp(0.35f, 0.85f, K);
		const FVector D = BSVfxMath::Yaw(FVector(1, 0, 0), 137.5f * static_cast<float>(I) + 50.f * K);
		FBSVfxWisp W;
		W.From = Center + D * (RadiusCm * 0.1f) + Up * 8.0;
		W.To = Center + D * (RadiusCm * Far) + Up * 3.0;
		W.Lift = D * (RadiusCm * Far * 0.45f) + Up * (RadiusCm * FMath::Lerp(0.7f, 1.7f, BSVfxMath::Hash(I, Salt + 1)));
		W.Life = FMath::Lerp(0.34f, 0.58f, K);
		W.Tail = 0.42f;
		W.RadiusCm = FMath::Clamp(RadiusCm * FMath::Lerp(0.025f, 0.05f, K), 4.f, 11.f);
		W.Energy = 1.35f;
		W.DelayS = 0.05f * BSVfxMath::Hash(I, Salt + 2);
		W.bFree = true;
		W.Ramp = Ramp;
		if (I % 3 != 0) { W.Ramp.Core = Ramp.Body; }
		Sim.Add(W);
	}
	// Couronne : des gouttes étirées, inégales, couchées vers l'extérieur et ouvertes à la pointe
	for (int32 I = 0; I < 11; ++I)
	{
		const float K = BSVfxMath::Hash(I, Salt + 3);
		const FVector D = BSVfxMath::Yaw(FVector(1, 0, 0), 32.7f * (static_cast<float>(I) + 0.8f * (BSVfxMath::Hash(I, Salt + 4) - 0.5f)));
		FBSVfxWisp Drop;
		Drop.From = Center + D * static_cast<double>(RadiusCm * 0.16f) + Up * 8.0;
		Drop.To = Center + D * static_cast<double>(RadiusCm * FMath::Lerp(0.55f, 0.93f, K)) + Up * static_cast<double>(RadiusCm * 0.12f * BSVfxMath::Hash(I, Salt + 5));
		Drop.Lift = Up * static_cast<double>(RadiusCm * FMath::Lerp(0.18f, 0.5f, BSVfxMath::Hash(I, Salt + 6)));
		Drop.Life = FMath::Lerp(0.26f, 0.44f, K);
		Drop.Tail = 0.55f;
		Drop.RadiusCm = FMath::Clamp(RadiusCm * FMath::Lerp(0.02f, 0.06f, K), 3.5f, 13.f);
		Drop.Energy = 1.05f;
		Drop.bFree = true;
		Drop.Ramp = Ramp;
		Drop.Ramp.Core = Ramp.Body;
		Sim.Add(Drop);
	}
	// Gouttes lourdes qui retombent, embruns, vapeur basse
	Sim.Burst(Cfg.Bursts.Debris, Some(16, 0.9f, 0.6f, 1.f, RadiusCm * 0.35f), Center + Up * 10.0, Up, Ramp.Body);
	Sim.Burst(Cfg.Bursts.Debris, Some(10, 1.1f, 0.9f, 1.f, RadiusCm * 0.25f), Center + Up * 10.0, Up, Ramp.Deep);
	Sim.Burst(Cfg.Bursts.Sparks, Some(18, 0.8f, 1.1f, 1.f, RadiusCm * 0.3f), Center + Up * 15.0, Up, Ramp.Body);
	Sim.Burst(Cfg.Bursts.Embers, Some(12, 0.9f, 1.2f, 1.1f, RadiusCm * 0.7f), Center + Up * 10.0, Up, Ramp.Body);
	Sim.Burst(Cfg.Bursts.Smoke, Some(6, 0.8f, 1.5f, 1.1f, RadiusCm * 0.6f, 0.7f), Center + Up * 20.0, Up, BSVfxMath::Mix(Cfg.Soot, Ramp.Deep, 0.35f));
	FBSVfxCrater C;
	C.At = Center;
	C.RadiusCm = RadiusCm * 0.95f;
	C.YawDeg = 137.f * static_cast<float>(FMath::RoundToInt(static_cast<float>(Center.Y)) % 7);
	C.Life = 3.f;
	C.Alpha = 0.55f;
	C.Color = FLinearColor(0.012f, 0.03f, 0.008f);
	Sim.Add(C);
	if (bFirst)
	{
		Flash(Sim, Center + Up * 90.0, Ramp.Body, 4.f, RadiusCm * 2.2f, 0.28f);
	}
}

void BSAaaRecipes::AcidPuddle(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, float Age01, float Dt, float& Debt, int32& Serial)
{
	using namespace BSAaaExtraDetail;
	const float Wet = 1.f - BSVfxMath::SmoothStep(0.7f, 1.f, Age01);
	Debt += Dt * 9.f * Wet;
	while (Debt >= 1.f)
	{
		Debt -= 1.f;
		++Serial;
		const FVector At = Center + BSVfxMath::Yaw(FVector(1, 0, 0), 360.f * BSVfxMath::Hash(Serial, 1)) * (RadiusCm * 0.92f * FMath::Sqrt(BSVfxMath::Hash(Serial, 2)));
		// Bulle qui crève : petit dôme vif puis une goutte projetée
		FBSVfxTongue T;
		T.Base = At;
		T.HeightCm = FMath::Lerp(8.f, 20.f, BSVfxMath::Hash(Serial, 3));
		T.RadiusCm = T.HeightCm * 1.1f;
		T.Life = 0.26f;
		T.Energy = 0.9f;
		T.Ramp = AcidRamp(Cfg);
		Sim.Add(T);
		if (Serial % 2 == 0)
		{
			Sim.Burst(Cfg.Bursts.Embers, Some(2, 0.6f, 0.9f, 0.8f), At + Up * 12.0, Up, Cfg.Acid.Color);
		}
		if (Serial % 6 == 0)
		{
			Sim.Burst(Cfg.Bursts.Smoke, Some(1, 0.4f, 1.3f, 1.4f, 0.f, 0.4f), At + Up * 20.0, Up, BSVfxMath::Mix(Cfg.Soot, Cfg.Acid.Color, 0.12f));
		}
	}
}

void BSAaaRecipes::GulpFlow(FBSVfxMesh& Glow, const FBSVfxConfig& Cfg, const FBSAaaView& View, const FVector& Mouth, const FVector& Feet, float RadiusCm, float TimeS, float K)
{
	if (K <= 0.01f)
	{
		return;
	}
	const FBSVfxRamp Ramp = AcidRamp(Cfg);
	const FVector2D Sharp(0.0, -1.0);
	// Portée exacte de l'aspiration : un bord cassé, bas, sans remplissage (elle tire, elle ne blesse pas)
	FBSGroundShape Reach;
	Reach.Center = Feet;
	Reach.Along = RadiusCm;
	FBSGroundLook Pull;
	Pull.Color = Ramp.Body;
	Pull.Progress = 0.5f;
	Pull.TimeS = TimeS;
	Pull.Share = K;
	Pull.Height = 0.55f;
	Pull.bPersistent = Pull.bEdgeOnly = true;
	BSBrokenGround::Build(Reach, Pull, {}, View.At, Cfg.Budget.EnergyRef, Glow);
	constexpr int32 Streams = 52;
	constexpr int32 Steps = 9;
	for (int32 I = 0; I < Streams; ++I)
	{
		// Chaque filet naît au bord de l'aspiration, rase le sol, puis s'enroule et monte dans la gueule
		const float Speed = FMath::Lerp(0.75f, 1.25f, BSVfxMath::Hash(I, 1));
		const float Run = TimeS * Speed + BSVfxMath::Hash(I, 2);
		const int32 Turn = FMath::FloorToInt(Run);
		const float T = Run - static_cast<float>(Turn);
		const float Start = 360.f * BSVfxMath::Hash(I * 7 + Turn, 3);
		const float Born = RadiusCm * FMath::Lerp(0.55f, 1.f, BSVfxMath::Hash(I * 7 + Turn, 4));
		const float Lift = FMath::Lerp(12.f, 130.f, BSVfxMath::Hash(I * 7 + Turn, 5));
		const auto At = [&](float S)
		{
			const float U = FMath::Clamp(S, 0.f, 1.f);
			const float In = U * U;
			const FVector Ground = Feet + BSVfxMath::Yaw(FVector(1, 0, 0), Start + 55.f * In) * (Born * (1.f - In)) + FVector(0, 0, Lift);
			return Ground + (Mouth - Ground) * BSVfxMath::SmoothStep(0.55f, 1.f, U);
		};
		// Tête large et vive côté gueule, queue qui s'effile côté bord : le sens se lit même sur une image arrêtée
		const float Len = 0.24f;
		const float Fade = FMath::Clamp(T / 0.15f, 0.f, 1.f) * FMath::Clamp((1.f - T) / 0.1f, 0.f, 1.f) * K;
		for (int32 S = 0; S < Steps; ++S)
		{
			const float S0 = static_cast<float>(S) / Steps, S1 = static_cast<float>(S + 1) / Steps;
			const FVector P0 = At(T - Len * (1.f - S0)), P1 = At(T - Len * (1.f - S1));
			const FVector Side = FVector::CrossProduct((P1 - P0).GetSafeNormal(), View.Fwd).GetSafeNormal() * FMath::Lerp(4.f, 10.f, BSVfxMath::Hash(I, 6));
			const FLinearColor C0 = BSVfxMath::WithAlpha(I % 4 == 0 ? Ramp.Core : Ramp.Body, 0.42f * Fade * S0 * S0), C1 = BSVfxMath::WithAlpha(I % 4 == 0 ? Ramp.Core : Ramp.Body, 0.42f * Fade * S1 * S1);
			const double Cell = 10.0 * (1 + I % 8);
			Glow.Quad(P0 - Side * S0, P0 + Side * S0, P1 + Side * S1, P1 - Side * S1, C0, C0, C1, C1, FVector2D(-1.0, Cell + 0.99 * S0), FVector2D(1.0, Cell + 0.99 * S0), FVector2D(1.0, Cell + 0.99 * S1), FVector2D(-1.0, Cell + 0.99 * S1));
			if (S + 1 == Steps)
			{
				const FVector Nose = P1 + (P1 - P0).GetSafeNormal() * (Side.Size() * 1.8);
				Glow.Tri(P1 - Side, P1 + Side, Nose, C1, C1, BSVfxMath::WithAlpha(Ramp.Core, 0.6f * Fade), Sharp, Sharp, Sharp);
			}
		}
	}
}

void BSAaaRecipes::GulpMaw(FBSVfxMesh& Glow, const FBSVfxConfig& Cfg, const FBSAaaView& View, const FVector& Mouth, float TimeS, float K, bool bCalm)
{
	if (K <= 0.01f)
	{
		return;
	}
	// Gorge à vif : un tourbillon de bile qui s'enroule vers un fond sombre ; l'endroit où frapper se lit sans texte
	const FBSVfxRamp Ramp = AcidRamp(Cfg);
	const float Beat = 0.75f + 0.25f * FMath::Sin(TimeS * 2.f * PI * (bCalm ? 0.7f : 1.8f));
	const FVector At = Mouth - View.Fwd * 35.0;
	constexpr int32 Arms = 5, Steps = 12;
	for (int32 I = 0; I < Arms; ++I)
	{
		const float Turn = 2.f * PI * (static_cast<float>(I) + 0.5f * BSVfxMath::Hash(I, 9)) / Arms - TimeS * 2.6f;
		const float Wide = FMath::Lerp(105.f, 135.f, BSVfxMath::Hash(I, 21));
		const auto Spot = [&](float T, float Off)
		{
			const float A = Turn - 3.4f * T, R = (Wide * FMath::Pow(1.f - T, 1.3f) + 24.f) + Off;
			return At + (View.Right * FMath::Cos(A) + View.Up * (0.8f * FMath::Sin(A))) * R;
		};
		const double Cell = 10.0 * (1 + I);
		for (int32 S = 0; S < Steps; ++S)
		{
			const float T0 = static_cast<float>(S) / Steps, T1 = static_cast<float>(S + 1) / Steps;
			const float H0 = 22.f * FMath::Sin(PI * FMath::Min(T0 + 0.08f, 1.f)), H1 = 22.f * FMath::Sin(PI * FMath::Min(T1 + 0.08f, 1.f));
			const FLinearColor C0 = BSVfxMath::WithAlpha(BSVfxMath::Mix(Ramp.Body, Ramp.Core, T0 * T0), 0.6f * Beat * K * FMath::Min(T0 * 4.f, 1.f));
			const FLinearColor C1 = BSVfxMath::WithAlpha(BSVfxMath::Mix(Ramp.Body, Ramp.Core, T1 * T1), 0.6f * Beat * K * FMath::Min(T1 * 4.f, 1.f));
			Glow.Quad(Spot(T0, -H0), Spot(T0, H0), Spot(T1, H1), Spot(T1, -H1), C0, C0, C1, C1, FVector2D(-1.0, Cell + 0.99 * T0), FVector2D(1.0, Cell + 0.99 * T0), FVector2D(1.0, Cell + 0.99 * T1), FVector2D(-1.0, Cell + 0.99 * T1));
		}
	}
}

void BSAaaRecipes::GulpSpit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Mouth, const FVector& Dir)
{
	const FBSVfxFoeStones Foe(Sim);
	using namespace BSAaaExtraDetail;
	const FBSVfxRamp Ramp = AcidRamp(Cfg);
	Sim.Burst(Cfg.Bursts.Flare, Some(2, 1.f, 1.8f), Mouth, Dir, Ramp.Core);
	Sim.Burst(Cfg.Bursts.Sparks, Some(30, 1.4f, 1.3f), Mouth, Dir, Ramp.Body);
	Sim.Burst(Cfg.Bursts.Debris, Some(14, 1.3f, 0.8f), Mouth, Dir, Ramp.Deep);
	Sim.Burst(Cfg.Bursts.Smoke, Some(8, 1.2f, 1.9f), Mouth, Dir, BSVfxMath::Mix(Cfg.Soot, Ramp.Deep, 0.4f));
	Flash(Sim, Mouth + Dir * 60.0, Ramp.Body, 5.f, 800.f, 0.3f);
}

void BSAaaRecipes::HopLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float BodyCm)
{
	const FBSVfxFoeStones Foe(Sim);
	using namespace BSAaaExtraDetail;
	for (int32 I = 0; I < 10; ++I)
	{
		const FVector D = BSVfxMath::Yaw(FVector(1, 0, 0), 36.f * static_cast<float>(I) + 25.f * BSVfxMath::Hash(I, 5));
		Sim.Burst(Cfg.Bursts.Smoke, Some(2, 1.6f, 2.f, 1.3f), Feet + D * BodyCm + Up * 15.0, (D + Up * 0.25).GetSafeNormal(), BSVfxMath::Mix(Cfg.Stone, FLinearColor(0.2f, 0.2f, 0.2f), 0.5f));
		if (I % 2 == 0)
		{
			Sim.Burst(Cfg.Bursts.Rock, Some(3, 1.f, 1.3f), Feet + D * BodyCm + Up * 8.0, (D * 0.6 + Up).GetSafeNormal(), Cfg.Stone);
			Sim.Burst(Cfg.Bursts.Embers, Some(3, 1.2f, 1.1f), Feet + D * BodyCm + Up * 10.0, (D + Up).GetSafeNormal(), Cfg.Acid.Color);
		}
	}
	FBSVfxCrater C;
	C.At = Feet;
	C.RadiusCm = BodyCm * 1.5f;
	C.Life = 5.f;
	C.Alpha = 0.6f;
	Sim.Add(C);
}

void BSAaaRecipes::EggBreak(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet)
{
	using namespace BSAaaExtraDetail;
	AcidSplash(Sim, Cfg, Feet, 110.f, true);
	// Coquille : éclats pâles, pas verts, pour dire « brisé » et non « encore dangereux »
	Sim.Burst(Cfg.Bursts.Debris, Some(16, 1.2f, 1.1f, 1.f, 25.f), Feet + Up * 50.0, Up, FLinearColor(0.32f, 0.34f, 0.24f));
}

void BSAaaRecipes::Chain(FBSVfxMesh& Solid, const FVector& From, const FVector& To, float SagCm, float LinkCm)
{
	using namespace BSAaaExtraDetail;
	const float Len = static_cast<float>((To - From).Size());
	const int32 Links = FMath::Clamp(FMath::RoundToInt(Len / FMath::Max(LinkCm, 5.f)), 1, 90);
	const auto At = [&](float T) { return From + (To - From) * T - Up * (SagCm * 4.f * T * (1.f - T)); };
	const FLinearColor Steel(0.17f, 0.17f, 0.18f), Worn(0.10f, 0.075f, 0.06f);
	for (int32 I = 0; I < Links; ++I)
	{
		const FVector A = At(static_cast<float>(I) / static_cast<float>(Links)), B = At(static_cast<float>(I + 1) / static_cast<float>(Links));
		const FVector D = (B - A).GetSafeNormal();
		FVector U, V;
		BSVfxMath::Basis(D, U, V);
		const FVector W = (I % 2 == 0 ? U : V) * (LinkCm * 0.34f);
		const FVector Lap = D * (LinkCm * 0.12f);
		// Maillon : quatre barres, un sur deux tourné d'un quart de tour
		const FVector P[4] = {A - Lap - W * 0.55, A - Lap + W * 0.55, B + Lap + W * 0.55, B + Lap - W * 0.55};
		for (int32 S = 0; S < 4; ++S)
		{
			Bar(Solid, P[S], P[(S + 1) % 4], LinkCm * 0.12f, 1.f, S % 2 == 0 ? Worn : Steel, Steel);
		}
	}
}

void BSAaaRecipes::ChainHeat(FBSVfxMesh& Glow, const FBSAaaView& View, const FVector& From, const FVector& To, float SagCm, float TimeS, float Heat, float EnergyRef, bool bCalm)
{
	using namespace BSAaaExtraDetail;
	const int32 Steps = FMath::Clamp(FMath::RoundToInt(static_cast<float>((To - From).Size()) / 40.f), 2, 60);
	TArray<FVector> Path;
	for (int32 I = 0; I <= Steps; ++I)
	{
		const float T = static_cast<float>(I) / static_cast<float>(Steps);
		Path.Add(From + (To - From) * T - Up * (SagCm * 4.f * T * (1.f - T)));
	}
	PathHeat(Glow, View, Path, TimeS, Heat, EnergyRef, bCalm);
}

void BSAaaRecipes::PathHeat(FBSVfxMesh& Glow, const FBSAaaView& View, const TArray<FVector>& Path, float TimeS, float Heat, float EnergyRef, bool bCalm)
{
	// Rouge du corps à corps, plus vif vers la tête : le bout qui frappe est le plus clair, sans virer à l'orange du feu
	const FLinearColor Red(1.f, 0.16f, 0.05f), White(1.f, 0.26f, 0.13f);
	const FVector2D Sharp(0.0, -1.0);
	if (Path.Num() < 2)
	{
		return;
	}
	const float Len = static_cast<float>((Path.Last() - Path[0]).Size());
	const int32 Steps = Path.Num() - 1;
	const auto Lit = [&](float T)
	{
		const float Run = bCalm ? 0.72f : 0.45f + 0.55f * BSVfxMath::Hash(FMath::FloorToInt(T * Len / 55.f - TimeS * 9.f), 4);
		return BSVfxMath::WithAlpha(BSVfxMath::Mix(Red, White, T * T * T), FMath::Clamp(Heat * (0.45f + 3.f * T * T) * Run * (1.f - BSVfxMath::SmoothStep(0.86f, 1.f, T)) / EnergyRef, 0.f, 1.f));
	};
	for (int32 I = 0; I < Steps; ++I)
	{
		const float T0 = static_cast<float>(I) / static_cast<float>(Steps), T1 = static_cast<float>(I + 1) / static_cast<float>(Steps);
		const FVector A = Path[I], B = Path[I + 1];
		const FVector Side = FVector::CrossProduct((B - A).GetSafeNormal(), View.Fwd).GetSafeNormal();
		// Une lueur autour des maillons, vive au cœur et nulle au bord ; elle s'éteint avant le crochet, sans bout coupé
		const FLinearColor C0 = Lit(T0), C1 = Lit(T1), Off0 = BSVfxMath::WithAlpha(C0, 0.f), Off1 = BSVfxMath::WithAlpha(C1, 0.f);
		for (const double Way : {-1.0, 1.0})
		{
			const FVector S0 = Side * (Way * FMath::Lerp(9.f, 24.f, T0)), S1 = Side * (Way * FMath::Lerp(9.f, 24.f, T1));
			Glow.Quad(A, A + S0, B + S1, B, C0, Off0, Off1, C1, Sharp, Sharp, Sharp, Sharp);
		}
	}
}

void BSAaaRecipes::EdgeHeat(FBSVfxMesh& Glow, const FBSAaaView& View, const TArray<FVector>& Edge, float WideCm, float Heat, float EnergyRef)
{
	const FLinearColor Red(1.f, 0.10f, 0.03f), Tip(1.f, 0.24f, 0.10f);
	const FVector2D Sharp(0.0, -1.0);
	const float Last = static_cast<float>(FMath::Max(Edge.Num() - 1, 1));
	const auto Side = [&](int32 I)
	{
		const FVector Way = Edge[FMath::Min(I + 1, Edge.Num() - 1)] - Edge[FMath::Max(I - 1, 0)];
		return FVector::CrossProduct(Way.GetSafeNormal(), View.Fwd).GetSafeNormal();
	};
	for (int32 Layer = 0; Heat > 0.f && Layer < 2; ++Layer)
	{
		// Un trait large et sombre dessous, un fil clair dessus, tous deux affinés vers la pointe
		const auto Lit = [&](float K) { return BSVfxMath::WithAlpha(Layer == 0 ? Red : Tip, FMath::Clamp(Heat * (1.f - K) * (Layer == 0 ? 1.1f : 2.6f) / EnergyRef, 0.f, 1.f)); };
		const auto Half = [&](float K) { return static_cast<double>(WideCm * (Layer == 0 ? 1.f : 0.3f) * FMath::Lerp(0.35f, 1.f, FMath::Min(K * 2.5f, 1.f))); };
		for (int32 I = 0; I + 1 < Edge.Num(); ++I)
		{
			const float K0 = static_cast<float>(I) / Last, K1 = static_cast<float>(I + 1) / Last;
			const FVector S0 = Side(I) * Half(K0), S1 = Side(I + 1) * Half(K1);
			Glow.Quad(Edge[I] - S0, Edge[I] + S0, Edge[I + 1] + S1, Edge[I + 1] - S1, Lit(K0), Lit(K0), Lit(K1), Lit(K1), Sharp, Sharp, Sharp, Sharp);
		}
	}
}

void BSAaaRecipes::HeadHeat(FBSVfxMesh& Glow, const FBSAaaView& View, const FVector& At, const FVector& Dir, float SizeCm, float SpinDeg, float Heat, float EnergyRef)
{
	if (Heat <= 0.f)
	{
		return;
	}
	using namespace BSAaaExtraDetail;
	const FLinearColor Red(1.f, 0.10f, 0.03f), Tip(1.f, 0.24f, 0.10f);
	const FVector2D Sharp(0.0, -1.0);
	const auto Edge = [&](const FVector& A, const FVector& B, float Wide, float K)
	{
		// Un trait large et sombre dessous, un fil clair dessus : l'arête rougeoie, elle ne s'aplatit pas
		const FVector Side = FVector::CrossProduct((B - A).GetSafeNormal(), View.Fwd).GetSafeNormal();
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector S = Side * static_cast<double>(Wide * (I == 0 ? 1.f : 0.3f));
			const FLinearColor Ca = BSVfxMath::WithAlpha(Red, FMath::Clamp(Heat * K * (I == 0 ? 0.35f : 0.7f) / EnergyRef, 0.f, 1.f));
			const FLinearColor Cb = BSVfxMath::WithAlpha(I == 0 ? Red : Tip, FMath::Clamp(Heat * K * (I == 0 ? 1.1f : 2.6f) / EnergyRef, 0.f, 1.f));
			Glow.Quad(A - S * 1.4, A + S * 1.4, B + S * 0.35, B - S * 0.35, Ca, Ca, Cb, Cb, Sharp, Sharp, Sharp, Sharp);
		}
	};
	if (Dir.IsNearlyZero())
	{
		const FVector X = BSVfxMath::Yaw(FVector(1, 0, 0), SpinDeg);
		for (int32 I = 0; I < 6; ++I)
		{
			const FVector D = I < 4 ? BSVfxMath::Yaw(X, 45.f + 90.f * static_cast<float>(I)) : Up * (I == 4 ? 1.0 : -1.0);
			Edge(At + D * (SizeCm * 0.3f), At + D * (SizeCm * 1.05f), SizeCm * 0.24f, 1.f);
		}
		return;
	}
	FVector U, V;
	BSVfxMath::Basis(Dir, U, V);
	for (int32 I = 0; I < 3; ++I)
	{
		const float A = 2.f * PI * static_cast<float>(I) / 3.f + 0.5f;
		const FVector Side = U * FMath::Cos(A) + V * FMath::Sin(A);
		const FVector Elbow = At + Dir * (SizeCm * 0.15f) + Side * (SizeCm * 0.55f);
		Edge(At, Elbow, SizeCm * 0.16f, 0.55f);
		Edge(Elbow, Elbow - Dir * (SizeCm * 0.66f) + Side * (SizeCm * 0.12f), SizeCm * 0.17f, 1.f);
	}
}

void BSAaaRecipes::Hook(FBSVfxMesh& Solid, const FVector& At, const FVector& Dir, float SizeCm)
{
	using namespace BSAaaExtraDetail;
	const FLinearColor Steel(0.17f, 0.09f, 0.07f), Hot(0.95f, 0.22f, 0.07f);
	FVector U, V;
	BSVfxMath::Basis(Dir, U, V);
	const FVector Root = At - Dir * (SizeCm * 0.9f);
	Bar(Solid, Root, At, SizeCm * 0.13f, 1.f, Steel, Steel);
	for (int32 I = 0; I < 3; ++I)
	{
		const float A = 2.f * PI * static_cast<float>(I) / 3.f + 0.5f;
		const FVector Side = U * FMath::Cos(A) + V * FMath::Sin(A);
		const FVector Elbow = At + Dir * (SizeCm * 0.15f) + Side * (SizeCm * 0.55f);
		const FVector Tip = Elbow - Dir * (SizeCm * 0.6f) + Side * (SizeCm * 0.12f);
		Bar(Solid, At, Elbow, SizeCm * 0.12f, 0.9f, Steel, Steel);
		Bar(Solid, Elbow, Tip, SizeCm * 0.108f, 0.1f, Steel, Hot);
	}
}

void BSAaaRecipes::Weight(FBSVfxMesh& Solid, const FVector& At, float SizeCm, float SpinDeg)
{
	using namespace BSAaaExtraDetail;
	const FLinearColor Steel(0.15f, 0.07f, 0.055f), Hot(0.95f, 0.22f, 0.07f);
	const FVector X = BSVfxMath::Yaw(FVector(1, 0, 0), SpinDeg);
	Bar(Solid, At - Up * (SizeCm * 0.5f), At + Up * (SizeCm * 0.5f), SizeCm * 0.45f, 1.f, Steel, Steel);
	for (int32 I = 0; I < 6; ++I)
	{
		const FVector D = I < 4 ? BSVfxMath::Yaw(X, 45.f + 90.f * static_cast<float>(I)) : Up * (I == 4 ? 1.0 : -1.0);
		Bar(Solid, At + D * (SizeCm * 0.4f), At + D * (SizeCm * 0.98f), SizeCm * 0.16f, 0.08f, Steel, Hot);
	}
}

void BSAaaRecipes::ScrapBreak(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float SizeCm)
{
	using namespace BSAaaExtraDetail;
	const float K = FMath::Clamp(SizeCm / 150.f, 0.6f, 1.6f);
	Sim.Burst(Cfg.Bursts.Scrap, Some(FMath::RoundToInt(16.f * K), 1.1f, 2.f * K, 1.3f, SizeCm * 0.35f), At, Up, Cfg.Metal);
	Sim.Burst(Cfg.Bursts.Debris, Some(FMath::RoundToInt(18.f * K), 1.2f, 1.1f, 1.f, SizeCm * 0.4f), At, Up, FLinearColor(0.11f, 0.055f, 0.03f));
	Sim.Burst(Cfg.Bursts.Sparks, Some(FMath::RoundToInt(20.f * K), 1.f, 1.f, 0.8f), At, Up, FLinearColor(1.f, 0.66f, 0.32f));
	Sim.Burst(Cfg.Bursts.Smoke, Some(5, 1.2f, 1.1f * K, 1.f, SizeCm * 0.3f), At, Up, Cfg.Stone);
}

void BSAaaRecipes::MagnetLines(FBSVfxMesh& Glow, FBSVfxMesh& Solid, const FBSAaaView& View, const FVector& Core, const FVector& Cube, float TimeS, float EnergyRef)
{
	// Limaille : copeaux d'acier sombre orientés sur le champ, qui filent vers le noyau ; seule leur tranche rougeoie en arrivant. Aucun ruban lisse
	const FLinearColor Steel(0.018f, 0.019f, 0.021f), Lit(0.055f, 0.058f, 0.064f), Red(1.f, 0.03f, 0.01f);
	const FVector2D Sharp(0.0, -1.0);
	const FVector Way = Core - Cube;
	const FVector D = Way.GetSafeNormal();
	FVector U, V;
	BSVfxMath::Basis(D, U, V);
	const float Len = static_cast<float>(Way.Size());
	const int32 Chips = FMath::Clamp(FMath::RoundToInt(Len / 13.f), 24, 72);
	for (int32 I = 0; I < Chips; ++I)
	{
		const float A = 2.f * PI * (static_cast<float>(I % 5) + 0.55f * BSVfxMath::Hash(I, 3)) / 5.f;
		const FVector Out = U * FMath::Cos(A) + V * FMath::Sin(A);
		const float Belly = FMath::Min(Len * 0.09f, 70.f) * FMath::Lerp(0.15f, 1.f, BSVfxMath::Hash(I, 4));
		const auto At = [&](float T) { return Cube + Way * T + Out * (Belly * 4.f * T * (1.f - T)); };
		const float Run = BSVfxMath::Wrap(TimeS * FMath::Lerp(0.8f, 1.5f, BSVfxMath::Hash(I, 5)) + BSVfxMath::Hash(I, 7), 1.f);
		const float T = Run * Run * (1.6f - 0.6f * Run); // aspiré : il accélère
		const FVector P = At(T), Axis = (At(FMath::Min(T + 0.02f, 1.f)) - At(FMath::Max(T - 0.02f, 0.f))).GetSafeNormal();
		const float Size = FMath::Lerp(20.f, 66.f, BSVfxMath::Hash(I, 6) * BSVfxMath::Hash(I, 8)) * FMath::Lerp(1.f, 1.7f, T) * FMath::Clamp(FMath::Min(Run * 8.f, (1.f - Run) * 8.f), 0.05f, 1.f);
		const FVector Side = FVector::CrossProduct(Axis, View.Fwd).GetSafeNormal() * static_cast<double>(Size * 0.28f);
		const float Shown = FMath::Min(FMath::Min(Run * 8.f, (1.f - Run) * 8.f), 1.f);
		const auto Ink = [&](const FLinearColor& C, float Energy) { return BSVfxMath::WithAlpha(C, FMath::Clamp(Energy * Shown / EnergyRef, 0.f, 1.f)); };
		const FVector Nose = P + Axis * static_cast<double>(Size), Tail = P - Axis * static_cast<double>(Size * 1.3f), Rim = P + Side, Dull = P - Side * 0.7;
		// Le copeau est de l'acier opaque : additif, il rosissait sur le sol gris
		Solid.Tri(Nose, Rim, Tail, Lit, Lit, Steel, Sharp, Sharp, Sharp);
		Solid.Tri(Nose, Tail, Dull, Steel, Steel, Steel, Sharp, Sharp, Sharp);
		const float Hot = BSVfxMath::SmoothStep(0.8f, 1.f, T); // le dernier cinquième de la course, près du noyau
		if (Hot > 0.02f)
		{
			const FLinearColor Edge = Ink(Red, 2.2f * Hot), Out0 = Ink(Red, 0.f);
			Glow.Tri(Nose, Rim, Tail, Edge, Edge, Out0, Sharp, Sharp, Sharp);
		}
	}
}

void BSAaaRecipes::MeltHeat(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Core, const FVector& Facing, float BodyCm)
{
	using namespace BSAaaExtraDetail;
	Sim.Burst(Cfg.Bursts.Embers, Some(5, 1.4f, 1.2f, 1.1f, BodyCm * 0.4f), Core, (Up + Facing * 0.4).GetSafeNormal(), Cfg.Fire.Color);
	Sim.Burst(Cfg.Bursts.Smoke, Some(1, 1.2f, 1.6f, 1.2f, BodyCm * 0.3f), Core + Up * 60.0, Up, FLinearColor(0.045f, 0.04f, 0.038f));
}

void BSAaaRecipes::VentSteam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Core, const FVector& Facing, float BodyCm)
{
	using namespace BSAaaExtraDetail;
	const FVector Side(-Facing.Y, Facing.X, 0.0);
	for (int32 S = -1; S <= 1; S += 2)
	{
		// Vapeur sous pression : étroite et vive au sortir de la grille, elle s'ouvre en montant
		const FVector D = (Side * static_cast<float>(S) + Up * 0.55).GetSafeNormal();
		Sim.Burst(Cfg.Bursts.Smoke, Some(2, 2.6f, 0.75f, 0.9f), Core + D * (BodyCm * 0.55f), D, FLinearColor(0.42f, 0.43f, 0.44f));
	}
	Sim.Burst(Cfg.Bursts.Embers, Some(2, 0.7f, 0.9f), Core + Facing * (BodyCm * 0.6f), (Facing + Up).GetSafeNormal(), Cfg.Fire.Color);
}

void BSAaaRecipes::OpenCore(FBSVfxMesh& Glow, const FBSVfxConfig& Cfg, const FBSAaaView& View, const FVector& Core, float ClockS, float K, bool bCalm)
{
	if (K <= 0.01f)
	{
		return;
	}
	const FVector2D Sharp(0.0, -1.0);
	const float TimeS = bCalm ? ClockS * 0.4f : ClockS; // photosensible : moins d'un battement par seconde
	const float Beat = (0.7f + 0.3f * FMath::Sin(TimeS * 8.f)) * K;
	const FVector C = Core - View.Fwd * 30.0;
	// Volets ouverts sur le four : des fentes de fonte superposées, inégales, qui vacillent chacune à son rythme
	constexpr int32 Slots = 6;
	for (int32 I = 0; I < Slots; ++I)
	{
		const float T = (static_cast<float>(I) + 0.5f) / Slots * 2.f - 1.f;
		const float Half = 62.f * FMath::Sqrt(FMath::Max(1.f - T * T, 0.1f)) * FMath::Lerp(0.75f, 1.05f, BSVfxMath::Hash(I, 61));
		const float Heat = Beat * (0.7f + 0.3f * FMath::Sin(TimeS * (9.f + 5.f * BSVfxMath::Hash(I, 63)) + 6.f * BSVfxMath::Hash(I, 64)));
		const FVector Mid = C + View.Up * (T * 58.0);
		const FVector Tip = View.Right * Half, High = View.Up * 5.5;
		const FLinearColor Hot = BSVfxMath::WithAlpha(BSVfxMath::Mix(Cfg.Fire.Color, Cfg.Fire.Hot, 0.6f), 0.75f * Heat), Rim = BSVfxMath::WithAlpha(Cfg.Fire.Color, 0.25f * Heat);
		for (int32 S = -1; S <= 1; S += 2)
		{
			const FVector End = Mid + Tip * static_cast<double>(S);
			Glow.Tri(Mid + High, End, Mid, Rim, Rim, Hot, Sharp, Sharp, Sharp);
			Glow.Tri(Mid - High, Mid, End, Rim, Hot, Rim, Sharp, Sharp, Sharp);
		}
	}
}

void BSAaaRecipes::SwordArc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Chest, const FVector& Dir, float ReachCm, float HalfDeg, float Side, float TiltDeg, bool bFinisher, const FLinearColor& Color, float Weight, float CarryCm, float CarryS)
{
	using namespace BSAaaExtraDetail;
	const FLinearColor White(1.f, 1.f, 1.f), Black(0.f, 0.f, 0.f);
	FBSVfxBlade B;
	B.Center = Chest;
	B.Dir = Dir;
	B.HalfDeg = HalfDeg;
	B.TiltDeg = TiltDeg;
	B.Side = Side;
	// Danger annoncé sous la mêlée : la lame garde sa force et sa couleur, son cœur blanchit moins (V69)
	B.Ramp.Core = BSVfxMath::Mix(Color, White, 0.75f - 0.4f * Sim.GetBladeCalm());
	B.Ramp.Body = Color;
	B.Ramp.Deep = BSVfxMath::Mix(Color, Black, 0.6f);
	B.Sweep = 0.38f;
	float LateS = 0.f;
	if (CarryCm > 0.f)
	{
		// Coup donné en fonçant : l'entaille part avec le héros ; restée sur place, elle barrerait l'image devant la caméra
		// Elle naît quand la lame arrive devant, là où le héros se trouve déjà, à hauteur de lame
		const float Late = FMath::Min(0.04f, CarryS * 0.5f);
		LateS = Late;
		B.Center = Chest + Dir * static_cast<double>(CarryCm * Late / FMath::Max(CarryS, 0.01f)) - FVector(0, 0, 12);
		B.TravelCm = CarryCm * (1.f - Late / FMath::Max(CarryS, 0.01f));
		B.TravelS = CarryS - Late;
		B.NearCm = 280.f;
	}
	// Le tranchant d'abord ; puis des filets de plus en plus maigres et tardifs : la queue se déchire au lieu de pâlir d'un bloc
	// Un tour complet reste ouvert et n'a qu'un tranchant : ses filets courts suivent la pointe, jamais des cercles emboîtés
	const bool bTurn = HalfDeg > 120.f;
	const int32 Strands = bTurn ? 3 : 4;
	const float Wide = bTurn ? 95.f : HalfDeg; // demi-angle : presque la moitié du tour reste ouverte
	for (int32 I = 0; I < Strands; ++I)
	{
		const float K = static_cast<float>(I) / static_cast<float>(Strands - 1);
		B.R0 = B.R1 = ReachCm * (1.f - 0.27f * K);
		B.WidthCm = FMath::Lerp(bFinisher ? 44.f : 30.f, 7.f, FMath::Sqrt(K)) * Weight;
		B.ThickCm = FMath::Lerp(9.f, 3.f, K);
		B.Life = ((bFinisher ? 0.34f : 0.25f) + 0.05f * K) * Weight;
		B.DelayS = LateS + 0.016f * static_cast<float>(I);
		B.Energy = FMath::Lerp(bFinisher ? 3.2f : 2.6f, 0.9f, K);
		B.HalfDeg = Wide * (bTurn ? (I == 0 ? 1.f : 0.34f - 0.1f * K) : 1.f - 0.18f * K);
		if (bTurn && I > 0)
		{
			B.Dir = BSVfxMath::Yaw(Dir, (I == 1 ? 55.f : -70.f) * Side);
			B.DelayS += I == 1 ? 0.07f : 0.03f;
		}
		B.Seed = I + 1;
		Sim.Add(B);
	}
	const FVector Exit = BSVfxMath::Yaw(Dir, HalfDeg * 0.8f * Side);
	FBSVfxEmit Bits = Some(bFinisher ? 9 : 4, 0.6f, 0.7f, 0.7f);
	Bits.DelayS = (bFinisher ? 0.34f : 0.25f) * B.Sweep * 0.9f; // à l'arrivée du tranchant, pas avant
	Sim.Burst(Cfg.Bursts.Sparks, Bits, Chest + Exit * (ReachCm * 0.92f), BSVfxMath::Yaw(Exit, 80.f * Side), BSVfxMath::Mix(Color, White, 0.3f));
}

FLinearColor BSAaaRecipes::Filings(const FLinearColor& Hero) { return BSVfxMath::Mix(FLinearColor(1.f, 0.86f, 0.66f), Hero, 0.3f); }

void BSAaaRecipes::Struck(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, EMatter Matter, EWeight Weight, const FVector& At, const FVector& Along, const FLinearColor& Color, int32 Serial, bool bCrit, const FBSVfxRemains* Of, EBSVfxHitRole Role)
{
	using namespace BSAaaExtraDetail;
	const FVector F = BSVfxMath::Flat(Along);
	const FVector Side = BSVfxMath::Yaw(F, 90.f);
	const int32 W = static_cast<int32>(Weight);
	const bool bBig = Weight != EWeight::Light;
	FBSVfxRamp R;
	R.Core = BSVfxMath::Mix(Color, FLinearColor(1.f, 1.f, 1.f), 0.7f - 0.35f * Sim.GetBladeCalm());
	R.Body = Color;
	R.Deep = BSVfxMath::Mix(Color, FLinearColor(0.f, 0.f, 0.f), 0.7f);
	R.Dust = R.Deep;
	if (Role != EBSVfxHitRole::Full)
	{
		// Un voisin touché du même geste : un trait bref sans lueur ni gerbe, et le corps perd quelques morceaux. L'œil reste sur la cible
		if (Of) { Sim.Shed(*Of, At, F, Role == EBSVfxHitRole::Echo ? 0.12f : 0.06f, 14.f, 3.f); }
		if (Role == EBSVfxHitRole::Echo)
		{
			FBSVfxSpear Mark;
			Mark.Dir = (Side * (Serial % 2 == 0 ? 1.0 : -1.0) + Up * 0.4).GetSafeNormal();
			Mark.LengthCm = bBig ? 105.f : 70.f;
			Mark.From = At - Mark.Dir * static_cast<double>(Mark.LengthCm * 0.5f) - F * 12.0;
			Mark.WidthCm = 5.f;
			Mark.Life = 0.11f;
			Mark.Energy = 1.1f * (1.f - 0.5f * Sim.GetBladeCalm());
			Mark.Ramp = R;
			Sim.Add(Mark);
		}
		return;
	}
	const bool bFinal = Weight == EWeight::Finisher;
	// L'entaille dit le poids : 1,3 m pour un petit coup, 3,2 m et large pour un coup lourd, deux traits croisés pour un critique, 3,8 m pour un final
	const float Lengths[4] = {128.f, 320.f, 255.f, 380.f};
	// En foule, une seule entaille pleine par balayage ; et près d'un danger annoncé, toutes s'effacent un peu
	float Loud = 1.f - 0.68f * Sim.GetBladeCalm();
	for (const FBSVfxSpear& Same : Sim.GetSpears())
	{
		if (Same.Age < 0.03f && FMath::Abs(Same.Ramp.Body.R - Color.R) + FMath::Abs(Same.Ramp.Body.G - Color.G) + FMath::Abs(Same.Ramp.Body.B - Color.B) < 0.01f)
		{
			Loud *= 0.5f;
			break;
		}
	}
	// Plusieurs corps touchés d'un même coup se partagent la lumière : le premier est entier
	const float Share = Sim.TakeShare(At);
	Loud *= FMath::Lerp(0.5f, 1.f, Share);
	const float Tilt = FMath::DegreesToRadians(18.f + 34.f * BSVfxMath::Hash(Serial, 90));
	for (int32 I = 0; I < (Weight == EWeight::Crit || (bBig && bCrit) ? 2 : 1); ++I)
	{
		const double Way = (Serial + I) % 2 == 0 ? 1.0 : -1.0;
		FBSVfxSpear S;
		S.Dir = (Side * (Way * FMath::Cos(Tilt)) + Up * static_cast<double>(FMath::Sin(Tilt))).GetSafeNormal();
		// Le coup lourd enfonce : sa plaie file dans le sens du coup, courte devant la cible et longue derrière elle
		const bool bDrives = Weight == EWeight::Heavy;
		if (bDrives) { S.Dir = (F * 0.3 + Side * (Way * 0.9) + Up * static_cast<double>(0.15f + 0.3f * FMath::Sin(Tilt))).GetSafeNormal(); }
		S.LengthCm = Lengths[W] * FMath::Lerp(0.45f, 1.f, Loud);
		S.From = At - S.Dir * static_cast<double>(S.LengthCm * (bDrives ? 0.42f : 0.5f)) - F * (bDrives ? 45.0 : 12.0);
		S.WidthCm = bDrives ? 20.f : 7.f + 3.4f * static_cast<float>(W);
		S.Life = 0.17f + 0.025f * static_cast<float>(W);
		S.Sweep = 0.3f;
		S.Energy = (bBig ? 2.2f : 1.7f) * Loud;
		S.DelayS = 0.03f * static_cast<float>(I);
		S.Ramp = R;
		Sim.Add(S);
	}
	const FVector Spray = (F + Up * 0.45).GetSafeNormal();
	const float Push = bBig ? 1.25f : 0.8f;
	if (!bBig && Share > 0.9f)
	{
		// Le petit coup claque une image sur le premier corps touché ; les autres gardent l'entaille et leurs morceaux
		Sim.Burst(Cfg.Bursts.Flare, Some(1, 0.6f, 0.55f * Loud), At, F, R.Core);
	}
	if (Of)
	{
		const float Shares[4] = {0.17f, 0.4f, 0.45f, 0.95f};
		Sim.Shed(*Of, At, F, Shares[W] * FMath::Lerp(0.6f, 1.f, Share), 18.f, bFinal ? 8.5f : bBig ? 5.5f : 3.6f);
	}
	switch (Matter)
	{
	case EMatter::Metal:
	{
		// La lame ripe : limaille brûlante qui revient vers le héros en éventail serré, et des copeaux sur un gros coup
		const FVector Back = (Up * 0.8 - F).GetSafeNormal();
		// Blanc chaud tiré vers la couleur du héros : l'orange dit le feu, un critique n'en est pas un
		Sim.Burst(Cfg.Bursts.Sparks, Some(FMath::Max(FMath::RoundToInt((bFinal ? 20.f : bBig ? 15.f : 5.f) * Share), 3), Push * 1.1f, bBig ? 0.95f : 0.7f, 1.f, 0.f, 0.42f), At, Back, Filings(Color));
		// Et quelques copeaux sombres, qui se détachent sur le clair là où une lumière ne peut pas
		if (!bBig && Share > 0.5f) { Sim.Burst(Cfg.Bursts.Scrap, Some(3, 0.6f, 0.9f, 0.8f), At, Back, FLinearColor(0.035f, 0.03f, 0.028f)); }
		if (bBig && !Of) { Sim.Burst(Cfg.Bursts.Scrap, Some(3 + W, 0.7f, 0.5f, 0.7f), At, Spray, Cfg.Metal); }
		break;
	}
	case EMatter::Stone:
		// La pierre s'écaille : peu de morceaux mais gros, et une bouffée pâle qui reste
		Sim.Burst(Cfg.Bursts.Rock, Some(bBig ? 5 + 2 * W : 3, Push, bBig ? 1.5f : 0.8f, 0.9f), At, Spray, Cfg.Stone);
		Sim.Burst(Cfg.Bursts.Debris, Some(bBig ? 10 : 4, Push * 1.2f, 0.6f, 0.7f), At, Spray, Cfg.Stone);
		if (Sim.GetBladeCalm() <= 0.5f) { Sim.Burst(Cfg.Bursts.Smoke, Some(bBig ? 4 : 2, 0.8f, bBig ? 0.75f : 0.4f, 0.8f, 12.f, 0.55f), At, Spray, BSVfxMath::Mix(Cfg.Stone, FLinearColor(1.f, 1.f, 1.f), 0.2f)); }
		break;
	default:
		// La chair gicle dans le sens du coup : brume sombre étirée et lambeaux qui retombent, aucun débris anguleux
		if (bBig && !Of)
		{
			Sim.Burst(Cfg.Bursts.Rock, Some(3, 1.5f, 1.1f, 0.9f, 8.f), At + F * 30.0, Spray, FLinearColor(0.085f, 0.014f, 0.013f));
			Sim.Burst(Cfg.Bursts.Debris, Some(9, 1.8f, 0.9f, 0.8f, 10.f), At + F * 30.0, Spray, FLinearColor(0.12f, 0.016f, 0.014f));
		}
		for (int32 I = 0; I < (bBig ? 8 : 2); ++I)
		{
			const float H = BSVfxMath::Hash(Serial + I, 91);
			const FVector D = (BSVfxMath::Yaw(F, 70.f * (H - 0.5f)) + Up * static_cast<double>(0.2f + 0.5f * BSVfxMath::Hash(Serial + I, 92))).GetSafeNormal();
			FBSVfxEmit Mist = Some(1, bBig ? 4.2f : 2.f, bBig ? 0.32f : 0.3f, 0.6f, 6.f, 1.1f);
			Mist.DelayS = 0.012f * static_cast<float>(I);
			Sim.Burst(Cfg.Bursts.Smoke, Mist, At + D * 35.0, D, Of ? Of->Spill : FLinearColor(0.13f, 0.014f, 0.013f));
			FBSVfxWisp Drop;
			Drop.From = At + F * (bBig ? 22.0 : 0.0);
			Drop.To = At + D * static_cast<double>((bBig ? 235.f : 80.f) * (0.6f + 0.6f * H)) - Up * 45.0;
			Drop.Lift = D * 30.0 + Up * static_cast<double>(20.f + 40.f * H);
			Drop.Life = 0.3f + 0.14f * H;
			Drop.Tail = 0.45f;
			Drop.RadiusCm = bBig ? 11.f : 4.5f;
			Drop.Energy = 0.95f;
			Drop.bFree = true;
			Drop.Ramp.Core = FLinearColor(0.55f, 0.025f, 0.018f); // la chair saigne rouge sombre, pas à la couleur du héros
			Drop.Ramp.Body = FLinearColor(0.28f, 0.014f, 0.011f);
			Drop.Ramp.Deep = Drop.Ramp.Dust = FLinearColor(0.05f, 0.005f, 0.005f);
			if (Of)
			{
				Drop.Ramp.Core = BSVfxMath::Mix(Of->Spill, FLinearColor(1.f, 1.f, 1.f), 0.25f);
				Drop.Ramp.Body = Of->Spill;
				Drop.Ramp.Deep = Drop.Ramp.Dust = BSVfxMath::Mix(Of->Spill, FLinearColor(0.f, 0.f, 0.f), 0.7f);
			}
			Sim.Add(Drop);
		}
		// La lumière du coup file dans son sens, en traits : posée en grains sur le corps, elle le couvrait de losanges
		if (bBig) { Sim.Burst(Cfg.Bursts.Sparks, Some(5 + 2 * W, 1.25f, 0.7f, 0.75f), At, Spray, R.Body); }
		break;
	}
	if (bFinal)
	{
		// Le final ne ressemble à aucun autre coup : un grand croissant passe à travers la cible, et la force ressort derrière elle
		const double Way = Serial % 2 == 0 ? 1.0 : -1.0;
		const FVector Across = (Side * Way + Up * 0.45).GetSafeNormal();
		FBSVfxBlade Moon;
		Moon.Dir = (Across + F * 0.35).GetSafeNormal();
		Moon.R0 = Moon.R1 = 190.f;
		Moon.Center = At - Moon.Dir * 150.0 - F * 20.0;
		Moon.HalfDeg = 74.f;
		Moon.WidthCm = 62.f;
		Moon.ThickCm = 20.f;
		Moon.TiltDeg = 90.f;
		Moon.Side = static_cast<float>(Way);
		Moon.Life = 0.3f;
		Moon.Sweep = 0.26f;
		Moon.Energy = 2.6f * Loud;
		Moon.Ramp = R;
		Sim.Add(Moon);
		for (int32 I = -1; I <= 1; ++I)
		{
			FBSVfxSpear S;
			S.Dir = (BSVfxMath::Yaw(F, 20.f * static_cast<float>(I)) + Up * static_cast<double>(0.16f + 0.1f * BSVfxMath::Hash(Serial + I + 2, 96))).GetSafeNormal();
			S.From = At + S.Dir * 20.0;
			S.LengthCm = (I == 0 ? 430.f : 270.f) * FMath::Lerp(0.45f, 1.f, Loud);
			S.WidthCm = I == 0 ? 30.f : 15.f;
			S.Life = 0.26f;
			S.Sweep = 0.32f;
			S.Energy = 2.f * Loud;
			S.DelayS = 0.02f;
			S.Ramp = R;
			Sim.Add(S);
		}
		// Sa matière part en cône, loin : on voit où le coup est allé une fois la lumière éteinte
		const FLinearColor Bulk = Matter == EMatter::Metal ? Cfg.Metal : Matter == EMatter::Stone ? Cfg.Stone : Of ? Of->Spill : FLinearColor(0.1f, 0.015f, 0.013f);
		Sim.Burst(Cfg.Bursts.Rock, Some(Of ? 4 : 9, 1.9f, 1.15f, 1.f, 14.f, 1.f), At + F * 25.0, Spray, Bulk);
		Sim.Burst(Cfg.Bursts.Debris, Some(Of ? 8 : 14, 2.1f, 0.95f, 0.9f, 14.f), At + F * 25.0, Spray, Bulk);
		// Près d'un danger annoncé, aucune fumée : elle masquait le torse de celui qui frappe
		for (int32 I = 0; I < (Sim.GetBladeCalm() > 0.5f ? 0 : 3); ++I)
		{
			FBSVfxEmit Trail = Some(1, 3.6f + 1.4f * static_cast<float>(I), 0.55f, 0.5f, 10.f, 0.6f);
			Trail.DelayS = 0.02f * static_cast<float>(I);
			Sim.Burst(Cfg.Bursts.Smoke, Trail, At + F * 30.0, F + Up * 0.15, BSVfxMath::Mix(Cfg.Stone, Color, 0.12f));
		}
		Sim.Burst(Cfg.Bursts.Flare, Some(1, 1.f, 1.9f * Loud), At, F, R.Core);
		Sim.Burst(Cfg.Bursts.Sparks, Some(12, 2.1f, 1.f, 0.9f), At, Spray, Filings(Color));
	}
}

void BSAaaRecipes::ElementHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FString& Element, const FVector& At, const FVector& Along, const FLinearColor& Color, int32 Serial)
{
	using namespace BSAaaExtraDetail;
	const FVector F = BSVfxMath::Flat(Along);
	FBSVfxRamp R;
	R.Core = BSVfxMath::Mix(Color, FLinearColor(1.f, 1.f, 1.f), 0.55f);
	R.Body = Color;
	R.Deep = R.Dust = BSVfxMath::Mix(Color, FLinearColor(0.f, 0.f, 0.f), 0.75f);
	const auto Pick = [Serial](int32 I, int32 Salt) { return BSVfxMath::Hash(Serial * 11 + I, Salt); };
	if (Element.Contains(TEXT("feu")))
	{
		// Le feu mord : langues qui partent de la plaie, montent et s'enroulent dans le sens du coup
		for (int32 I = 0; I < 8; ++I)
		{
			const FVector D = (BSVfxMath::Yaw(-F, 200.f * (Pick(I, 110) - 0.5f)) * 0.7 + Up * static_cast<double>(0.5f + 0.6f * Pick(I, 111))).GetSafeNormal();
			FBSVfxWisp W;
			W.From = At - F * 18.0 - Up * 20.0;
			W.To = At + D * static_cast<double>(FMath::Lerp(95.f, 190.f, Pick(I, 112)));
			W.Lift = BSVfxMath::Yaw(D, 60.f) * 30.0;
			W.Life = 0.24f + 0.16f * Pick(I, 113);
			W.Tail = 0.7f;
			W.RadiusCm = FMath::Lerp(13.f, 25.f, Pick(I, 114));
			W.Energy = 1.9f;
			W.DelayS = 0.02f * static_cast<float>(I);
			W.bFree = true;
			W.Ramp = R;
			Sim.Add(W);
		}
		Sim.Burst(Cfg.Bursts.Embers, Some(10, 1.2f, 0.9f, 1.f, 14.f), At, (Up + F * 0.5).GetSafeNormal(), Color);
	}
	else if (Element.Contains(TEXT("foudre")))
	{
		// La foudre casse : quatre branches de trois traits, chacune repart d'un autre angle
		for (int32 I = 0; I < 4; ++I)
		{
			FVector From = At;
			float A = 90.f * static_cast<float>(I) + 60.f * Pick(I, 115);
			for (int32 K = 0; K < 3; ++K)
			{
				A += (Pick(I * 3 + K, 116) - 0.5f) * 110.f;
				const float Rad = FMath::DegreesToRadians(A);
				FBSVfxSpear S;
				S.From = From;
				S.Dir = (BSVfxMath::Yaw(F, 90.f) * FMath::Cos(Rad) + Up * FMath::Sin(Rad) - F * static_cast<double>(0.5f * Pick(I * 3 + K, 117))).GetSafeNormal();
				S.LengthCm = FMath::Lerp(26.f, 52.f, Pick(I * 3 + K, 118));
				S.WidthCm = 9.f - 2.f * static_cast<float>(K);
				S.Life = 0.14f + 0.05f * Pick(I, 119);
				S.Sweep = 0.12f;
				S.Energy = 2.4f;
				S.DelayS = 0.012f * static_cast<float>(K) + 0.05f * static_cast<float>(I % 2);
				S.Ramp = R;
				Sim.Add(S);
				From = From + S.Dir * static_cast<double>(S.LengthCm * 0.86f);
			}
		}
		Sim.Burst(Cfg.Bursts.Sparks, Some(9, 1.1f, 0.6f, 0.7f), At, Up, Color);
	}
	else if (Element.Contains(TEXT("faille")))
	{
		// La Faille pousse : cristaux facettés qui sortent de la cible, puis se rétractent
		for (int32 I = 0; I < 9; ++I)
		{
			FBSVfxSpike S;
			S.Dir = (BSVfxMath::Yaw(-F, 200.f * (static_cast<float>(I) + Pick(I, 120)) / 9.f - 100.f) * 0.8 + Up * static_cast<double>(1.7f * Pick(I, 121) - 0.35f)).GetSafeNormal();
			S.Base = At + S.Dir * 14.0 + Up * static_cast<double>(46.f * (Pick(I, 123) - 0.5f)); // un bouquet réparti sur le corps, pas une étoile autour d'un point
			S.HeightCm = FMath::Lerp(38.f, 105.f, Pick(I, 122) * Pick(I, 124));
			S.WidthCm = FMath::Lerp(13.f, 22.f, Pick(I, 125));
			S.Rise = 0.05f;
			S.Hold = 0.09f;
			S.Fall = 0.16f;
			S.DelayS = 0.012f * static_cast<float>(I);
			S.Energy = I % 3 == 0 ? 2.2f : 1.1f;
			S.Color = I % 3 == 0 ? Color : BSVfxMath::Mix(Color, R.Deep, 0.45f);
			S.Seed = Serial + I;
			Sim.Add(S);
		}
		Sim.Burst(Cfg.Bursts.Embers, Some(8, 0.9f, 0.8f, 0.8f, 26.f), At, Up, Color);
	}
	Flash(Sim, At, Color, 1.8f, 320.f, 0.16f);
}

BSAaaRecipes::EMatter BSAaaRecipes::MatterOf(const FString& Id)
{
	for (const TCHAR* Metal : {TEXT("tank"), TEXT("tireur"), TEXT("petard"), TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur"), TEXT("contremaitre"), TEXT("grand_recycleur")})
	{
		if (Id == Metal) { return EMatter::Metal; }
	}
	return Id == TEXT("astrarique") || Id == TEXT("fissureur") ? EMatter::Stone : EMatter::Flesh;
}

FLinearColor BSAaaRecipes::DeathTone(EMatter Matter, const FLinearColor& Hero, const FBSVfxRemains* Of)
{
	// La gerbe a la teinte du corps : os, acier chaud, verre… et sa part sombre
	if (Of && Of->Pieces.Num() > 0) { return BSVfxMath::Mix(BSVfxMath::Mix(Of->Pieces[0].Color, Of->Spill, 0.3f), Hero, 0.08f); }
	const FLinearColor Own = Matter == EMatter::Metal ? FLinearColor(0.60f, 0.52f, 0.43f) : Matter == EMatter::Stone ? FLinearColor(0.50f, 0.44f, 0.36f) : FLinearColor(0.46f, 0.13f, 0.09f);
	return BSVfxMath::Mix(Own, Hero, 0.12f);
}

void BSAaaRecipes::Death(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, EMatter Matter, const FVector& At, float SizeM, const FLinearColor& Color, int32 Serial, const FVector& Push, float Wide, const FBSVfxRemains* Of)
{
	using namespace BSAaaExtraDetail;
	const float K = FMath::Clamp(SizeM / 1.8f, 0.6f, 1.8f) * Wide;
	const float Tall = SizeM * 50.f;
	const auto N = [K](float Count) { return FMath::RoundToInt(Count * K); };
	// Élite : la gerbe part plus loin, sans quitter le corps en hauteur
	const auto Far = [Wide](FBSVfxEmit E) { E.Speed *= Wide; return E; };
	const FVector Thrown = Push.IsNearlyZero() ? BSVfxMath::Yaw(FVector(1, 0, 0), 360.f * BSVfxMath::Hash(Serial, 101)) : BSVfxMath::Flat(Push);
	if (Of)
	{
		// Le corps se défait en ses propres morceaux, emportés par le coup
		Sim.Shed(*Of, At, Thrown, K, Tall * 0.6f, 6.2f * Wide);
		for (int32 I = 0; I < 3; ++I)
		{
			Sim.Burst(Cfg.Bursts.Smoke, Far(Some(1, 2.6f, 0.6f * K, 0.5f, Tall * 0.2f, 1.1f)), At + Up * static_cast<double>(Tall * (0.5f * static_cast<float>(I) - 0.4f)), (BSVfxMath::Yaw(Thrown, 34.f * static_cast<float>(I - 1)) + Up * 0.2).GetSafeNormal(), Of->Spill);
		}
		if (Matter == EMatter::Metal) { Sim.Burst(Cfg.Bursts.Sparks, Far(Some(N(4.f), 0.9f, 0.7f, 0.8f, Tall * 0.3f)), At, Up, Filings(Color)); }
	}
	else if (Matter == EMatter::Metal)
	{
		Sim.Burst(Cfg.Bursts.Scrap, Far(Some(N(11.f), 0.8f, 0.9f, 1.f, Tall * 0.4f)), At, Up, Cfg.Metal);
		Sim.Burst(Cfg.Bursts.Sparks, Far(Some(N(8.f), 0.9f, 0.7f, 1.f, Tall * 0.3f)), At, Up, Filings(Color));
	}
	else if (Matter == EMatter::Stone)
	{
		Sim.Burst(Cfg.Bursts.Rock, Far(Some(N(10.f), 0.7f, 1.6f, 1.1f, Tall * 0.5f)), At, Up, Cfg.Stone);
		Sim.Burst(Cfg.Bursts.Debris, Far(Some(N(14.f), 0.9f, 0.8f, 1.f, Tall * 0.5f)), At, Up, Cfg.Stone);
	}
	else
	{
		// Chair : le corps éclate en quelques gros morceaux emportés par le coup, qui retombent lourdement. Rouge sombre, aucune goutte claire
		const FVector Way = Thrown;
		const FLinearColor Meat(0.085f, 0.014f, 0.013f), Hide(0.045f, 0.03f, 0.03f);
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector From = At + Up * static_cast<double>(Tall * (0.55f * static_cast<float>(I) - 0.4f));
			const FVector D = (BSVfxMath::Yaw(Way, 30.f * static_cast<float>(I - 1)) + Up * static_cast<double>(0.05f + 0.12f * static_cast<float>(I))).GetSafeNormal();
			Sim.Burst(Cfg.Bursts.Rock, Far(Some(N(I == 1 ? 1.f : 2.f), 1.45f, I == 1 ? 4.2f : 2.6f, 1.5f, Tall * 0.14f)), From, D, I == 1 ? Hide : Meat);
			Sim.Burst(Cfg.Bursts.Rock, Far(Some(N(2.f), 1.6f, 1.3f, 1.3f, Tall * 0.22f)), From, D, Meat);
			Sim.Burst(Cfg.Bursts.Debris, Far(Some(N(8.f), 1.5f, 1.4f, 1.1f, Tall * 0.25f)), From, D, Meat);
			Sim.Burst(Cfg.Bursts.Smoke, Far(Some(N(3.f), 2.8f, 0.6f * K, 0.6f, Tall * 0.15f, 1.3f)), From, D, FLinearColor(0.075f, 0.012f, 0.013f));
		}
		for (int32 I = 0; I < N(6.f); ++I)
		{
			// Nappes déchirées, larges et basses, tirées dans l'axe du coup
			const float H = BSVfxMath::Hash(Serial + I, 102);
			const FVector D = (BSVfxMath::Yaw(Way, 64.f * (BSVfxMath::Hash(Serial + I, 103) - 0.5f)) + Up * static_cast<double>(0.1f + 0.45f * H)).GetSafeNormal();
			FBSVfxWisp Rag;
			Rag.From = At + Up * static_cast<double>(Tall * (0.9f * BSVfxMath::Hash(Serial + I, 104) - 0.4f));
			Rag.To = Rag.From + D * static_cast<double>(FMath::Lerp(150.f, 310.f, H) * K) - Up * static_cast<double>(Tall * 0.8f);
			Rag.Lift = D * 50.0 + Up * static_cast<double>(40.f + 50.f * H);
			Rag.Life = 0.36f + 0.2f * H;
			Rag.Tail = 0.55f;
			Rag.RadiusCm = FMath::Lerp(12.f, 24.f, BSVfxMath::Hash(Serial + I, 105)) * K;
			Rag.Energy = 0.62f;
			Rag.DelayS = 0.04f * BSVfxMath::Hash(Serial + I, 106);
			Rag.bFree = true;
			Rag.Ramp.Core = FLinearColor(0.46f, 0.022f, 0.016f);
			Rag.Ramp.Body = FLinearColor(0.24f, 0.012f, 0.010f);
			Rag.Ramp.Deep = Rag.Ramp.Dust = FLinearColor(0.05f, 0.005f, 0.005f);
			Sim.Add(Rag);
		}
	}
	// Le corps se défait du bas vers le haut : cendre sombre, puis son énergie s'échappe en filets
	for (int32 I = 0; I < 3; ++I)
	{
		FBSVfxEmit Ash = Some(N(Of ? 1.4f : 4.f), 0.8f, 0.85f * K, 1.f, Tall * 0.4f, 1.3f);
		Ash.DelayS = 0.05f * static_cast<float>(I);
		Sim.Burst(Cfg.Bursts.Smoke, Ash, At + Up * static_cast<double>(Tall * (0.55f * static_cast<float>(I) - 0.6f)), Up, Matter == EMatter::Stone ? Cfg.Stone : FLinearColor(0.05f, 0.044f, 0.05f));
	}
	FBSVfxRamp R;
	const FLinearColor Tone = DeathTone(Matter, Color, Of);
	R.Core = BSVfxMath::Mix(Tone, FLinearColor(1.f, 1.f, 1.f), 0.2f);
	R.Body = Tone;
	R.Deep = BSVfxMath::Mix(Tone, FLinearColor(0.f, 0.f, 0.f), 0.75f);
	R.Dust = R.Deep;
	// Tous tournent dans le même sens et montent : une énergie qui s'en va, jamais un gribouillis
	// La silhouette part en braises du bas vers le haut, emportée dans le sens du dernier coup
	const FVector Lean = Push.IsNearlyZero() ? Up : (BSVfxMath::Flat(Push) * 0.9 + Up * 0.7).GetSafeNormal();
	constexpr int32 Bands = 6;
	for (int32 I = 0; I < Bands; ++I)
	{
		const float T = static_cast<float>(I) / static_cast<float>(Bands - 1);
		const float Girth = FMath::Lerp(0.2f, 0.3f, FMath::Sin(PI * FMath::Clamp(T * 1.15f, 0.f, 1.f))); // étroit aux pieds, large au buste
		FBSVfxEmit Band = Some(N(Of || Matter == EMatter::Flesh ? 1.4f : 4.f), 0.75f, Matter == EMatter::Flesh ? 0.8f : 1.f, 1.15f, Tall * Girth);
		Band.DelayS = 0.045f * static_cast<float>(I);
		Sim.Burst(Cfg.Bursts.Embers, Band, At + Up * static_cast<double>(Tall * (1.85f * T - 0.95f)), Lean, Matter == EMatter::Flesh && !Of ? FLinearColor(0.34f, 0.016f, 0.010f) : Tone);
	}
	const int32 Threads = Of || Matter == EMatter::Flesh ? 0 : FMath::Clamp(N(7.f), 5, 11); // ce qui tombe ne s'envole pas en filets
	for (int32 I = 0; I < Threads; ++I)
	{
		const float H = BSVfxMath::Hash(Serial + I, 93);
		const FVector D = BSVfxMath::Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + 0.7f * H) / static_cast<float>(Threads));
		FBSVfxWisp W;
		W.From = At + D * static_cast<double>(Tall * 0.3f) + Up * static_cast<double>(Tall * (1.7f * H - 0.95f));
		W.To = At + BSVfxMath::Yaw(D, 48.f) * static_cast<double>(Tall * FMath::Lerp(0.12f, 0.5f, H)) + Up * static_cast<double>(Tall * FMath::Lerp(1.f, 1.9f, BSVfxMath::Hash(Serial + I, 94)));
		W.Lift = BSVfxMath::Yaw(D, 24.f) * static_cast<double>(Tall * 0.42f) + Up * static_cast<double>(Tall * 0.3f);
		W.Life = FMath::Lerp(0.42f, 0.8f, H);
		W.Tail = 0.62f;
		W.RadiusCm = FMath::Lerp(2.5f, 8.f, BSVfxMath::Hash(Serial + I, 95));
		W.Energy = Matter == EMatter::Flesh ? 0.55f : 1.1f;
		W.DelayS = 0.08f * H;
		W.bFree = true;
		W.Ramp = R;
		W.Ramp.Core = Tone;
		Sim.Add(W);
	}
	Flash(Sim, At, Tone, Matter == EMatter::Flesh ? 0.7f : 1.4f, 300.f, 0.2f);
}

void BSAaaRecipes::WallSlam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Slam, const FVector& Point, const FVector& Normal, float FloorZ, float SpeedMS)
{
	using namespace BSAaaExtraDetail;
	const float K = FMath::Clamp(SpeedMS / FMath::Max(Slam.N(TEXT("speed_full"), 10.f), 0.1f), 0.4f, 1.f);
	const FVector N = BSVfxMath::Flat(Normal);
	const FVector At(Point.X, Point.Y, FMath::Max(Point.Z, static_cast<double>(FloorZ + Slam.N(TEXT("min_height_m"), 0.8f) * 100.f)));
	const auto Count = [&](const TCHAR* Key, float Fallback) { return FMath::Max(FMath::RoundToInt(Slam.N(Key, Fallback) * K), 1); };
	const FVector Spray = (N + Up * 0.45).GetSafeNormal();
	Sim.Burst(Cfg.Bursts.Debris, Some(Count(TEXT("debris"), 16.f), Slam.N(TEXT("debris_speed"), 1.f), Slam.N(TEXT("debris_size"), 1.5f), Slam.N(TEXT("debris_life"), 0.8f), 25.f), At + N * 8.0, Spray, Slam.Color(TEXT("debris_color")));
	Sim.Burst(Cfg.Bursts.Smoke, Some(Count(TEXT("dust"), 6.f), 1.f, Slam.N(TEXT("dust_size"), 1.4f), Slam.N(TEXT("dust_life"), 0.7f), 30.f), At + N * 15.0, Spray, Slam.Color(TEXT("dust_color")));
	Sim.Burst(Cfg.Bursts.Sparks, Some(Count(TEXT("sparks"), 10.f)), At + N * 10.0, Spray, Slam.Color(TEXT("spark_color")));
	// Fracture en étoile plaquée au mur : elle dit que c'est le DÉCOR qui a frappé
	const FVector Side(-N.Y, N.X, 0.0);
	const FLinearColor Pale = Slam.Color(TEXT("flash_color"));
	const float Size = Slam.N(TEXT("flash_size_m"), 1.1f) * 100.f * K;
	for (int32 I = 0; I < 7; ++I)
	{
		const float A = 2.f * PI * (static_cast<float>(I) + 0.6f * BSVfxMath::Hash(I, 8)) / 7.f;
		FBSVfxSpear S;
		S.From = At + N * 6.0;
		S.Dir = Side * FMath::Cos(A) + Up * FMath::Sin(A);
		S.LengthCm = Size * (0.45f + 0.55f * BSVfxMath::Hash(I, 9));
		S.WidthCm = 7.f;
		S.Life = Slam.N(TEXT("flash_s"), 0.14f) * 1.6f;
		S.Sweep = 0.15f;
		S.Energy = 2.6f * Slam.N(TEXT("flash_alpha"), 0.6f);
		S.Ramp.Core = S.Ramp.Body = Pale;
		S.Ramp.Deep = Pale;
		Sim.Add(S);
	}
	Flash(Sim, At + N * 60.0, Pale, 2.6f * K, 350.f, 0.16f);
}

void BSAaaRecipes::StunStars(FBSVfxMesh& Glow, const FBSVfxSheet& Slam, const FBSAaaView& View, const FVector& Above, float TimeS, float EnergyRef, float Energy)
{
	const int32 Count = Slam.I(TEXT("mark_stars"), 3);
	const float Orbit = Slam.N(TEXT("mark_radius_m"), 0.42f) * 100.f, Size = Slam.N(TEXT("mark_size_m"), 0.4f) * 50.f;
	const float Tilt = FMath::DegreesToRadians(Slam.N(TEXT("mark_tilt_deg"), 25.f));
	const float Turn = TimeS / FMath::Max(Slam.N(TEXT("mark_turn_s"), 1.f), 0.1f);
	const FLinearColor Gold = Slam.Color(TEXT("mark_color"));
	const FVector2D Sharp(0.0, -1.0);
	for (int32 I = 0; I < Count; ++I)
	{
		const float A = 2.f * PI * (Turn + static_cast<float>(I) / static_cast<float>(FMath::Max(Count, 1)));
		const FVector C = Above + FVector(FMath::Cos(A), FMath::Sin(A), FMath::Sin(A) * FMath::Tan(Tilt)) * Orbit;
		// Celle qui passe derrière la tête pâlit : la ronde se lit en volume
		const float Front = 0.6f - 0.4f * static_cast<float>(FVector::DotProduct((C - Above).GetSafeNormal(), View.Fwd));
		const FLinearColor In = BSVfxMath::WithAlpha(BSVfxMath::Mix(Gold, FLinearColor(1.f, 1.f, 1.f), 0.4f), FMath::Clamp(Energy / EnergyRef * Front, 0.f, 1.f));
		const FLinearColor Out = BSVfxMath::WithAlpha(Gold, In.A * 0.55f);
		// Éclat à quatre branches fines, plus haut que large, et sa traînée le long de la ronde : une lueur, pas une étoile de dessin animé
		const float Beat = 0.8f + 0.2f * FMath::Sin(TimeS * 9.f + 2.1f * static_cast<float>(I));
		const auto Corner = [&](int32 K)
		{
			const float B = PI * 0.25f * static_cast<float>(K);
			const float Reach = K % 2 != 0 ? 0.13f : (K % 4 == 0 ? 0.62f : 1.25f) * Beat;
			return C + (View.Right * FMath::Cos(B) + View.Up * FMath::Sin(B)) * (Size * Reach);
		};
		for (int32 K = 0; K < 8; ++K)
		{
			Glow.Tri(C, Corner(K), Corner(K + 1), In, Out, Out, Sharp, Sharp, Sharp);
		}
		constexpr int32 Steps = 7;
		const auto Along = [&](int32 K)
		{
			const float B = A - 1.25f * static_cast<float>(K) / static_cast<float>(Steps);
			return Above + FVector(FMath::Cos(B), FMath::Sin(B), FMath::Sin(B) * FMath::Tan(Tilt)) * Orbit;
		};
		for (int32 K = 0; K < Steps; ++K)
		{
			const float K0 = 1.f - static_cast<float>(K) / static_cast<float>(Steps), K1 = 1.f - static_cast<float>(K + 1) / static_cast<float>(Steps);
			const FVector P0 = Along(K), P1 = Along(K + 1), W0 = View.Up * (Size * 0.1f * K0), W1 = View.Up * (Size * 0.1f * K1);
			const FLinearColor T0 = BSVfxMath::WithAlpha(Gold, In.A * 0.7f * K0), T1 = BSVfxMath::WithAlpha(Gold, In.A * 0.7f * K1);
			Glow.Quad(P0 - W0, P0 + W0, P1 + W1, P1 - W1, T0, T0, T1, T1, Sharp, Sharp, Sharp, Sharp);
		}
	}
}

void BSAaaRecipes::ShieldBlock(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& ToHero)
{
	using namespace BSAaaExtraDetail;
	const FVector N = BSVfxMath::Flat(ToHero);
	const FLinearColor Cold(0.72f, 0.8f, 0.92f);
	Sim.Burst(Cfg.Bursts.Sparks, Some(12, 0.9f, 0.9f, 0.7f), At, (N + Up * 0.7).GetSafeNormal(), FLinearColor(1.f, 0.62f, 0.28f));
	const FVector Side(-N.Y, N.X, 0.0);
	for (int32 I = 0; I < 2; ++I)
	{
		// Deux traits en travers du bouclier : « refusé », très différent de l'éclat d'un coup qui porte
		FBSVfxSpear S;
		S.Dir = (Side * (I == 0 ? 1.0 : -1.0) + Up * 0.55).GetSafeNormal();
		S.From = At - S.Dir * 38.0;
		S.LengthCm = 76.f;
		S.WidthCm = 5.f;
		S.Life = 0.16f;
		S.Sweep = 0.3f;
		S.Energy = 2.2f;
		S.Ramp.Core = S.Ramp.Body = S.Ramp.Deep = Cold;
		Sim.Add(S);
	}
}

void BSAaaRecipes::ItemPickup(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color, float PillarM, float Seconds, int32 Embers, float LightEnergy, float LightRangeCm, float WidthCm)
{
	using namespace BSAaaExtraDetail;
	Sim.Burst(Cfg.Bursts.Embers, Some(Embers, 1.1f, 1.3f, 1.2f, 45.f), Feet + Up * 40.0, Up, Color);
	Flash(Sim, Feet + Up * 110.0, Color, LightEnergy, LightRangeCm, Seconds);
	if (PillarM <= 0.f)
	{
		return;
	}
	// Colonne : un grand jet, deux moyens, puis quatre courts qui gardent le pied allumé jusqu'au bout ; elle ne cache pas le héros
	for (int32 I = 0; I < 7; ++I)
	{
		const FVector D = BSVfxMath::Yaw(FVector(1, 0, 0), 137.f * static_cast<float>(I) + 20.f);
		FBSVfxSpear S;
		S.From = Feet + D * (WidthCm * 0.9f) + Up * 5.0;
		S.Dir = Up;
		S.LengthCm = I < 3 ? PillarM * 100.f * (1.f - 0.18f * static_cast<float>(I)) : 90.f + 28.f * static_cast<float>(I % 3);
		S.WidthCm = WidthCm * (I == 0 ? 0.55f : 0.35f);
		S.Life = I < 3 ? Seconds : Seconds * 0.55f;
		S.Sweep = I < 3 ? 0.45f : 0.6f;
		S.DelayS = I < 3 ? 0.05f * static_cast<float>(I) : Seconds * (0.12f * static_cast<float>(I) - 0.24f);
		S.Energy = 1.7f;
		S.Ramp.Core = BSVfxMath::Mix(Color, FLinearColor(1.f, 1.f, 1.f), 0.5f);
		S.Ramp.Body = S.Ramp.Deep = Color;
		Sim.Add(S);
	}
}

void BSAaaRecipes::LevelUp(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FBSAaaLevelUpLook& Look, const FVector& Camera)
{
	using namespace BSAaaExtraDetail;
	const FLinearColor White(1.f, 1.f, 1.f);
	const FVector Eye = BSVfxMath::Flat(Camera - Feet);
	// Colonne : trois hauts jets, puis des courts qui gardent le pied allumé ; le côté caméra reste libre pour voir le héros
	for (int32 I = 0; I < Look.Jets; ++I)
	{
		const float H = BSVfxMath::Hash(I, 211);
		const bool bTall = I < 3;
		const float Step = bTall ? 72.f * static_cast<float>(I - 1) : 230.f * (static_cast<float>(I - 3) + 0.5f) / static_cast<float>(FMath::Max(Look.Jets - 3, 1)) - 115.f;
		const FVector D = BSVfxMath::Yaw(Eye, 180.f + Step + 16.f * (H - 0.5f));
		FBSVfxSpear S;
		S.From = Feet + D * static_cast<double>(Look.RadiusCm * (0.78f + 0.3f * H)) + Up * 4.0;
		S.Dir = Up;
		S.LengthCm = Look.HeightCm * (I == 1 ? 1.f : bTall ? 0.72f + 0.12f * H : 0.2f + 0.2f * H);
		S.WidthCm = Look.RadiusCm * (bTall ? 0.42f : 0.26f);
		S.Life = Look.Seconds * (bTall ? 1.f : 0.6f);
		S.Sweep = bTall ? 0.5f : 0.65f;
		S.DelayS = bTall ? 0.03f * static_cast<float>(I) : Look.Seconds * 0.45f * H;
		S.Energy = Look.Energy * (bTall ? 1.f : 0.8f);
		S.Ramp.Core = BSVfxMath::Mix(Look.Color, White, 0.3f);
		S.Ramp.Body = S.Ramp.Deep = Look.Color;
		Sim.Add(S);
	}
	// Souffle : des langues basses, inégales, qui filent jusqu'au bord ; ni anneau ni étoile régulière
	for (int32 I = 0; I < Look.Gusts; ++I)
	{
		const float H = BSVfxMath::Hash(I, 223), G = BSVfxMath::Hash(I, 227);
		const FVector D = BSVfxMath::Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + 1.4f * H) / static_cast<float>(FMath::Max(Look.Gusts, 1)));
		FBSVfxWisp W;
		W.From = Feet + D * static_cast<double>(Look.RadiusCm * (0.5f + 0.5f * G)) + Up * 12.0;
		W.To = Feet + BSVfxMath::Yaw(D, 30.f) * static_cast<double>(Look.WaveCm * (0.6f + 0.4f * G)) + Up * static_cast<double>(8.f + 20.f * H);
		W.Lift = D * 60.0 + Up * static_cast<double>(14.f + 34.f * H);
		W.Life = Look.Seconds * (0.5f + 0.4f * H);
		W.Tail = 0.55f;
		W.RadiusCm = 4.f + 9.f * G;
		W.Energy = Look.Energy * (0.35f + 0.3f * G);
		W.DelayS = 0.08f * H;
		W.bFree = true;
		W.Seed = I;
		W.Ramp.Core = Look.Color;
		W.Ramp.Body = BSVfxMath::Mix(Look.Color, FLinearColor(0.f, 0.f, 0.f), 0.35f);
		W.Ramp.Deep = W.Ramp.Dust = BSVfxMath::Mix(Look.Color, FLinearColor(0.f, 0.f, 0.f), 0.8f);
		Sim.Add(W);
	}
	Sim.Burst(Cfg.Bursts.Smoke, Some(5, 1.1f, 0.7f, 0.8f, Look.RadiusCm, 0.45f), Feet + Up * 12.0, Up, BSVfxMath::Mix(Cfg.Stone, Look.Color, 0.15f));
	Sim.Burst(Cfg.Bursts.Embers, Some(Look.Embers, 1.3f, 1.1f, 1.f, Look.RadiusCm), Feet + Up * 30.0, Up, Look.Color);
	Flash(Sim, Feet + Up * 120.0, Look.Color, Look.LightEnergy, Look.LightRangeCm, Look.Seconds);
}

FBSAaaLevelUpLook FBSAaaLevelUpLook::For(int32 Levels, bool bAlly) const
{
	FBSAaaLevelUpLook L = *this;
	const float More = 0.12f * static_cast<float>(FMath::Clamp(Levels - 1, 0, 3));
	L.HeightCm *= (1.f + More) * (bAlly ? 0.7f : 1.f);
	L.WaveCm *= bAlly ? 0.7f : 1.f; // le souffle garde ses 3 m : la portée ne dit pas le nombre de niveaux
	L.Seconds *= 1.f + More;
	L.Embers = FMath::RoundToInt(static_cast<float>(Embers) * (1.f + 3.f * More) * (bAlly ? 0.5f : 1.f));
	L.Energy *= bAlly ? 0.55f : 1.f;
	L.LightEnergy *= bAlly ? 0.4f : 1.f;
	return L;
}

bool FBSAaaLevelUpLook::Load(const FBSFlatJson& Aaa, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const auto Need = [&](const TCHAR* Key, float& Out, float Mult)
	{
		const FString Path = FString(TEXT("level_up.")) + Key;
		const float V = Aaa.NumberOr(Path, -1.f);
		if (V < 0.f) { OutErrors.Add(Path); return; }
		Out = V * Mult;
	};
	Color = BSVfxMath::HexToLinear(Aaa.TextOr(TEXT("level_up.color"), FString()), Color);
	Need(TEXT("seconds"), Seconds, 1.f);
	Need(TEXT("height"), HeightCm, BSVfxMath::CmPerM);
	Need(TEXT("radius"), RadiusCm, BSVfxMath::CmPerM);
	Need(TEXT("wave"), WaveCm, BSVfxMath::CmPerM);
	Need(TEXT("energy"), Energy, 1.f);
	Need(TEXT("light_energy"), LightEnergy, 1.f);
	Need(TEXT("light_range"), LightRangeCm, BSVfxMath::CmPerM);
	Jets = Aaa.IntOr(TEXT("level_up.jets"), Jets);
	Gusts = Aaa.IntOr(TEXT("level_up.gusts"), Gusts);
	Embers = Aaa.IntOr(TEXT("level_up.embers"), Embers);
	return OutErrors.Num() == Before;
}

FString BSAaaRecipes::HeroColorKey(const FString& HeroId)
{
	return FString(TEXT("impact.hero_colors.")) + HeroId;
}

FString BSAaaRecipes::OwnType(const FBSFlatJson& Feedback, const FString& HeroId)
{
	return Feedback.TextOr(FString(TEXT("impact.hero_own_type.")) + HeroId, FString());
}

FLinearColor BSAaaRecipes::HeroColor(const FBSFlatJson& Feedback, const FString& HeroId, const FLinearColor& Fallback)
{
	return BSVfxMath::HexToLinear(Feedback.TextOr(HeroColorKey(HeroId), FString()), Fallback);
}

void BSAaaRecipes::Rebound(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Along, const FLinearColor& Color, float Heat, bool bTemper)
{
	using namespace BSAaaExtraDetail;
	const FVector F = BSVfxMath::Flat(Along);
	const float Hot = FMath::Clamp(Heat, 0.f, 1.f);
	const FLinearColor Metal = BSVfxMath::Mix(Color, FLinearColor(1.f, 1.f, 1.f), 0.25f + 0.35f * Hot);
	// Clic juste : une gerbe brève qui monte avec la chaleur. Trempe : elle part vers l'avant, avec la lame
	Sim.Burst(Cfg.Bursts.Sparks, bTemper ? Some(26, 1.7f, 1.4f, 1.2f) : Some(5 + FMath::RoundToInt(9.f * Hot), 0.8f + 0.4f * Hot, 1.f, 0.8f),
		At, (F * (bTemper ? 1.0 : 0.25) + Up * (bTemper ? 0.35 : 1.0)).GetSafeNormal(), Metal);
	Flash(Sim, At, Metal, bTemper ? 2.2f : 0.5f + 0.6f * Hot, bTemper ? 320.f : 150.f, bTemper ? 0.18f : 0.1f);
}

void BSAaaRecipes::HotWeapon(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Travel, const FLinearColor& Color, int32 Serial)
{
	using namespace BSAaaExtraDetail;
	const FLinearColor Metal = BSVfxMath::Mix(Color, FLinearColor(1.f, 1.f, 1.f), 0.55f);
	// Gouttes de métal qui tombent derrière la lame, et une braise qui monte une fois sur deux
	const FVector Trail = (Travel * -0.004 - Up).GetSafeNormal();
	Sim.Burst(Cfg.Bursts.Sparks, Some(2, 0.22f, 0.9f, 1.1f, 9.f), At, Trail, Metal);
	if (Serial % 2 == 0) { Sim.Burst(Cfg.Bursts.Embers, Some(2, 0.5f, 1.1f, 0.6f, 12.f), At, Up, Metal); }
}

void BSAaaRecipes::CoolWeapon(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At)
{
	using namespace BSAaaExtraDetail;
	Sim.Burst(Cfg.Bursts.Smoke, Some(4, 0.8f, 0.36f, 0.6f, 9.f, 0.9f), At + Up * 10.0, Up, FLinearColor(0.2f, 0.205f, 0.215f));
	Sim.Burst(Cfg.Bursts.Scrap, Some(6, 0.35f, 1.f, 0.7f, 8.f), At, Up, Cfg.Metal);
}

void BSAaaRecipes::TiredRush(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Waist, const FVector& Along)
{
	using namespace BSAaaExtraDetail;
	const FVector F = BSVfxMath::Flat(Along);
	const FVector Back = (F * -1.0 + Up * 0.15).GetSafeNormal();
	// Trois bouffées de plus en plus maigres : le souffle qui manque
	for (int32 I = 0; I < 3; ++I)
	{
		const float Left = 1.f - 0.28f * static_cast<float>(I);
		Sim.Burst(Cfg.Bursts.Smoke, Some(4 - I, 0.7f, 0.68f * Left, 0.7f, 14.f, 0.9f * Left), Waist - F * (45.0 * I) - Up * 35.0, Back, FLinearColor(0.2f, 0.205f, 0.215f));
	}
	Sim.Burst(Cfg.Bursts.Scrap, Some(7, 0.45f, 1.f, 0.7f, 16.f), Waist - Up * 45.0, Back, Cfg.Metal);
}

void BSAaaRecipes::RushReady(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Along, const FLinearColor& Color)
{
	using namespace BSAaaExtraDetail;
	const FLinearColor White(1.f, 1.f, 1.f);
	FBSVfxSpear S;
	S.Dir = (BSVfxMath::Flat(Along) * 0.55 + Up).GetSafeNormal();
	S.LengthCm = 130.f;
	S.From = At - S.Dir * 55.0;
	S.WidthCm = 6.f;
	S.Life = 0.3f;
	S.Sweep = 0.4f;
	S.Energy = 2.f;
	S.Ramp.Core = BSVfxMath::Mix(Color, White, 0.55f);
	S.Ramp.Body = S.Ramp.Deep = Color;
	Sim.Add(S);
	Sim.Burst(Cfg.Bursts.Sparks, Some(6, 0.6f, 1.f, 0.8f), At + S.Dir * 60.0, S.Dir, S.Ramp.Core);
	Flash(Sim, At, Color, 0.8f, 160.f, 0.14f);
}

void BSAaaRecipes::ReadDodge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Chest, const FVector& Along)
{
	using namespace BSAaaExtraDetail;
	const FLinearColor Gold(1.f, 0.54f, 0.045f); // hero_controller.json > read_dodge > flash_color
	const FVector F = BSVfxMath::Flat(Along);
	for (int32 I = 0; I < 2; ++I)
	{
		const FVector Side = BSVfxMath::Yaw(F, I == 0 ? 90.f : -90.f);
		Sim.Burst(Cfg.Bursts.Sparks, Some(9, 1.1f, 1.1f, 1.f), Chest + Side * 22.0, (Side + Up * 0.6).GetSafeNormal(), Gold);
		// Un trait fin qui file avec le héros : le coup est passé juste à côté
		FBSVfxSpear S;
		S.Dir = (F + Up * 0.12).GetSafeNormal();
		S.LengthCm = 210.f;
		S.From = Chest + Side * 46.0 - S.Dir * 150.0;
		S.WidthCm = 7.f;
		S.Life = 0.26f;
		S.Sweep = 0.35f;
		S.Energy = 1.9f;
		S.DelayS = 0.02f * static_cast<float>(I);
		S.Ramp.Core = BSVfxMath::Mix(Gold, FLinearColor(1.f, 1.f, 1.f), 0.55f);
		S.Ramp.Body = S.Ramp.Deep = Gold;
		Sim.Add(S);
	}
	Flash(Sim, Chest, Gold, 1.6f, 260.f, 0.2f);
}
