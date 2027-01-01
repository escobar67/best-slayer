#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSBrokenGround.h"

namespace BSVfxRecipesDetail
{
	using namespace BSVfxMath;

	const FVector UpZ(0.0, 0.0, 1.0);

	FBSVfxEmit Emit(float Count, float Speed = 1.f, float Size = 1.f, float Life = 1.f, float Alpha = 1.f, float RadiusCm = 0.f, float DelayS = 0.f)
	{
		FBSVfxEmit E;
		E.Count = FMath::Max(FMath::RoundToInt(Count), 1);
		E.Speed = Speed;
		E.Size = Size;
		E.Life = Life;
		E.Alpha = Alpha;
		E.Radius = RadiusCm;
		E.DelayS = DelayS;
		return E;
	}

	void Light(FBSVfxSim& Sim, const FVector& At, const FLinearColor& Color, float Energy, float RangeCm, float LifeS, float RiseS = 0.02f, float DelayS = 0.f)
	{
		FBSVfxLight L;
		L.At = At;
		L.Color = Color;
		L.Energy = Energy;
		L.RangeCm = RangeCm;
		L.Life = LifeS;
		L.Rise = RiseS;
		L.DelayS = DelayS;
		Sim.Add(L);
	}

	/** Valeur donnée en deux bornes dans les données : prête, pleine. */
	float ChargePart(const FBSVfxSheet& Sheet, const TCHAR* Key, float K)
	{
		return FMath::Lerp(Sheet.N(FString(Key) + TEXT(".0")), Sheet.N(FString(Key) + TEXT(".1")), K);
	}

	/** Écart d'un éclat de la charge avec la verticale (radians), de gauche à droite. */
	float ChargeAngle(const FBSVfxSheet& Sheet, float K, int32 I, int32 N)
	{
		const float Open = FMath::DegreesToRadians(ChargePart(Sheet, TEXT("shard_open_deg"), K));
		return N > 1 ? FMath::Lerp(-Open, Open, static_cast<float>(I) / static_cast<float>(N - 1)) : 0.f;
	}

	/** Roulis qui couche une lame dressée vers Dir dans le plan perpendiculaire à Across (même repère que BuildBlade). */
	float TiltAcross(const FVector& Dir, const FVector& Across)
	{
		const FVector Ref = FMath::Abs(Dir.Z) > 0.95 ? FVector(1, 0, 0) : UpZ;
		const FVector Lat = FVector::CrossProduct(Ref, Dir).GetSafeNormal();
		const FVector Want = FVector::CrossProduct(Across, Dir);
		return FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(FVector::DotProduct(Want, FVector::CrossProduct(Dir, Lat))), static_cast<float>(FVector::DotProduct(Want, Lat))));
	}

	void Flare(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FLinearColor& Color, float SizeM, float LifeMult = 1.f)
	{
		Sim.Burst(Cfg.Bursts.Flare, Emit(1.f, 1.f, SizeM, LifeMult), At, UpZ, Color);
	}

	void Tongue(FBSVfxSim& Sim, const FBSVfxRamp& Ramp, const FVector& Base, float HeightM, float RadiusM, float LifeS, float Energy,
		const FVector& Lean = FVector::ZeroVector, float DelayS = 0.f, int32 Omen = 0, int32 Group = 0)
	{
		FBSVfxTongue T;
		T.Omen = Omen;
		T.Group = Group;
		T.Base = Base;
		T.HeightCm = HeightM * CmPerM;
		T.RadiusCm = RadiusM * CmPerM;
		T.Lean = Lean;
		T.Life = LifeS;
		T.Energy = Energy;
		T.DelayS = DelayS;
		T.Ramp = Ramp;
		Sim.Add(T);
	}

	void Spear(FBSVfxSim& Sim, const FBSVfxRamp& Ramp, const FVector& From, const FVector& Dir, float LengthCm, float WidthM, float LifeS, float Energy,
		float Sweep = 0.22f, float DelayS = 0.f, float NearCm = 0.f)
	{
		FBSVfxSpear S;
		S.NearCm = NearCm;
		S.From = From;
		S.Dir = Dir;
		S.LengthCm = LengthCm;
		S.WidthCm = WidthM * CmPerM;
		S.Life = LifeS;
		S.Sweep = Sweep;
		S.Energy = Energy;
		S.DelayS = DelayS;
		S.Ramp = Ramp;
		Sim.Add(S);
	}

	/** Part de la lame déjà chargée : la lumière monte de la garde à la pointe. */
	float ChargeReach(float K)
	{
		return 0.3f + 0.7f * K;
	}

	/** Croissant lu dans une fiche : « Prefix.width », « .thickness », « .life_s », « .sweep_part », « .energy ». */
	FBSVfxBlade BladeFrom(const FBSVfxSheet& Sheet, const FString& Prefix, const FBSVfxRamp& Ramp, const FVector& Center, const FVector& Dir, float RadiusM, float HalfDeg)
	{
		FBSVfxBlade B;
		B.Center = Center;
		B.Dir = Dir;
		B.R0 = B.R1 = RadiusM * CmPerM;
		B.HalfDeg = HalfDeg;
		B.WidthCm = Sheet.N(Prefix + TEXT(".width"), 0.4f) * CmPerM;
		B.ThickCm = Sheet.N(Prefix + TEXT(".thickness"), 0.2f) * CmPerM;
		B.Life = Sheet.N(Prefix + TEXT(".life_s"), 0.3f);
		B.Sweep = Sheet.N(Prefix + TEXT(".sweep_part"), 0.3f);
		B.Energy = Sheet.N(Prefix + TEXT(".energy"), 2.f);
		B.Ramp = Ramp;
		return B;
	}

	/** Dalle arrachée : elle bascule vers Out, tient, puis retombe. */
	void Slab(FBSVfxSim& Sim, const FBSVfxSignature& Look, const FVector& At, const FVector& Out, float HeightCm, int32 Seed)
	{
		FBSVfxSpike S;
		S.Base = At;
		S.Dir = (Out * FMath::Lerp(0.5f, 1.1f, Hash(Seed, 7)) + UpZ).GetSafeNormal();
		S.HeightCm = HeightCm * FMath::Lerp(0.6f, 1.2f, Hash(Seed, 8)) * Look.HeightMult;
		S.WidthCm = S.HeightCm * FMath::Lerp(0.7f, 1.3f, Hash(Seed, 9));
		S.Rise = 0.05f;
		S.Hold = 0.35f;
		S.Fall = 0.45f;
		S.bSolid = true;
		S.Color = Mix(Look.Stone, Look.Rim, 0.15f + 0.3f * Hash(Seed, 10));
		Sim.Add(S);
	}

	/** Le poids d'un choc : blocs, pierres et éclats (trois tailles) et colonne de poussière, lisibles à 15 m sans sortir de RadiusCm. */
	void Rubble(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& Center, float RadiusCm, float Weight)
	{
		const float K = FMath::Clamp(RadiusCm / 400.f, 0.6f, 1.6f) * Weight;
		Sim.Burst(Cfg.Bursts.Rock, Emit(5.f * K, 1.15f, 2.6f, 1.2f, 1.f, RadiusCm * 0.35f), Center + UpZ * 20.0, UpZ, Look.Stone);
		Sim.Burst(Cfg.Bursts.Rock, Emit(9.f * K, 1.f, 1.5f, 1.f, 1.f, RadiusCm * 0.5f), Center + UpZ * 12.0, UpZ, Mix(Look.Stone, Look.DebrisColor, 0.5f));
		Sim.Burst(Cfg.Bursts.Debris, Emit(14.f * K, 1.1f, 0.8f, 1.f, 1.f, RadiusCm * 0.6f), Center + UpZ * 10.0, UpZ, Look.DebrisColor);
		for (int32 I = 0; I < (Look.Haze < 1.f ? 0 : 4); ++I) // poussière tenue basse : pas de colonne devant le corps
		{
			Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 1.5f, 0.8f + 0.25f * static_cast<float>(I), 1.3f, 0.6f, RadiusCm * 0.22f, 0.04f * static_cast<float>(I)), Center + UpZ * (30.f + 55.f * static_cast<float>(I)), UpZ, Look.Dust);
		}
	}

	/** Le sol rougeoie sous un coup lourd : langues basses qui se touchent sur toute la surface frappée, 0,2 s, puis la pierre retombe. */
	void HotSpot(FBSVfxSim& Sim, const FBSVfxSignature& Look, const FVector& At, const FVector& Out, float SizeCm, int32 Seed)
	{
		FBSVfxRamp Hot;
		Hot.Core = Look.Flash;
		Hot.Body = Look.Ember.R > 0.7f && Look.Ember.B < Look.Ember.G ? Mix(Look.Ember, FLinearColor(1.f, 0.10f, 0.03f), 0.55f) : Look.Ember;
		Hot.Deep = Mix(Hot.Body, FLinearColor(0.f, 0.f, 0.f), 0.7f);
		Hot.Dust = Look.Dust;
		const float H = Hash(Seed, 111);
		Tongue(Sim, Hot, At, SizeCm / CmPerM * FMath::Lerp(0.55f, 1.25f, H * H), SizeCm / CmPerM * FMath::Lerp(0.42f, 0.62f, Hash(Seed, 112)), FMath::Lerp(0.2f, 0.34f, Hash(Seed, 113)), 2.6f, Out * 0.5, 0.03f * Hash(Seed, 114));
	}

	/** Le tranchant des remparts de Brèche : ivoire allumé, cœur clair ; la matière du coup est la pierre, pas une nappe. */
	FBSVfxRamp RampartEdge(const FBSVfxConfig& Cfg)
	{
		FBSVfxRamp R = Cfg.BrecheRamp;
		R.Core = Mix(Cfg.BrecheRamp.Body, Cfg.Gem, 0.35f);
		R.Body = Cfg.Gem;
		R.Deep = Mix(Cfg.Gem, FLinearColor(0.f, 0.f, 0.f), 0.6f);
		return R;
	}

	FLinearColor RampartStone(const FBSVfxConfig& Cfg, int32 Seed) { return Mix(Mix(Cfg.BrecheRamp.Dust, Cfg.BrecheRamp.Body, 0.1f + 0.3f * Hash(Seed, 166)), Cfg.Stone, 0.5f); } // ivoire sali par la pierre du sol

	/** Arête lumineuse posée sur la face avant d'une dalle : elle naît du sol, suit son inclinaison et finit en pointe. */
	void RampartGlint(FBSVfxSim& Sim, const FBSVfxRamp& Edge, const FBSVfxSpike& Wall, const FVector& Out)
	{
		FBSVfxSpear Lit;
		Lit.From = Wall.Base + Out * static_cast<double>(Wall.WidthCm * 0.22f);
		Lit.Dir = Wall.Dir;
		Lit.LengthCm = Wall.HeightCm * 1.12f;
		Lit.WidthCm = FMath::Clamp(Wall.WidthCm * 0.22f, 7.f, 18.f);
		Lit.Life = Wall.Rise + Wall.Hold + 0.12f;
		Lit.Sweep = 0.3f;
		Lit.Energy = 2.1f;
		Lit.DelayS = Wall.DelayS;
		Lit.Ramp = Edge;
		Sim.Add(Lit);
	}

	/** Dalles qui se dressent le long du croissant B, dans l'ordre où il passe (même repère que FBSVfxSim::BuildBlade). */
	void RampartArc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxBlade& B, int32 Count, float HeightCm, float HoldS, int32 Seed)
	{
		const FVector F = B.Dir.GetSafeNormal();
		const FVector Ref = FMath::Abs(F.Z) > 0.95 ? FVector(1, 0, 0) : UpZ;
		const FVector Lat0 = FVector::CrossProduct(Ref, F).GetSafeNormal();
		const float Tilt = FMath::DegreesToRadians(B.TiltDeg);
		const FVector Lat = Lat0 * FMath::Cos(Tilt) + FVector::CrossProduct(F, Lat0) * FMath::Sin(Tilt);
		const float Way = B.Side >= 0.f ? 1.f : -1.f;
		for (int32 I = 0; I < Count; ++I)
		{
			const int32 Pick = Seed * 13 + I;
			const float T = (static_cast<float>(I) + 0.5f + 0.5f * (Hash(Pick, 167) - 0.5f)) / static_cast<float>(Count);
			const float A = FMath::DegreesToRadians(FMath::Lerp(-B.HalfDeg, B.HalfDeg, T)) * Way;
			const FVector Out = F * FMath::Cos(A) + Lat * FMath::Sin(A);
			const FVector Along = (Lat * FMath::Cos(A) - F * FMath::Sin(A)) * Way;
			const float Big = FMath::Sin(PI * FMath::Clamp(T, 0.08f, 0.92f)); // les plus grosses au milieu du geste
			FBSVfxSpike P;
			P.HeightCm = HeightCm * FMath::Lerp(0.55f, 1.25f, Hash(Pick, 168)) * (0.45f + 0.55f * Big);
			P.WidthCm = P.HeightCm * FMath::Lerp(0.5f, 0.85f, Hash(Pick, 169));
			P.Dir = (Along * 0.9 + Out * static_cast<double>(FMath::Lerp(0.1f, 0.7f, Hash(Pick, 170))) + UpZ * static_cast<double>(0.5f * (Hash(Pick, 171) - 0.35f))).GetSafeNormal();
			P.Base = B.Center + Out * static_cast<double>(B.R0 - B.WidthCm * FMath::Lerp(0.6f, 1.3f, Hash(Pick, 172))) - P.Dir * static_cast<double>(P.HeightCm * 0.4f);
			P.Rise = 0.035f;
			P.Hold = HoldS;
			P.Fall = 0.16f;
			P.DelayS = B.DelayS + B.Life * B.Sweep * T;
			P.bSolid = true;
			P.Color = RampartStone(Cfg, Pick);
			P.Seed = Pick;
			Sim.Add(P);
			if (I % 2 == 0) { RampartGlint(Sim, B.Ramp, P, Out); } // l'ivoire vit sur la tranche, une dalle sur deux
		}
	}

	/** Coup de masse, de pince ou de pied : le corps à corps est rouge. Seule une matière en fusion garde l'orange du feu. */
	FBSVfxSignature StruckLook(const FBSVfxSignature& Raw)
	{
		FBSVfxSignature Look = Raw;
		if (Raw.Molten > 0.f || Raw.Ember.R < 0.7f || Raw.Ember.B > Raw.Ember.G)
		{
			return Look; // fonte, Faille et bile disent déjà leur nature
		}
		Look.Ember = FLinearColor(1.f, 0.045f, 0.02f);
		Look.Flash = FLinearColor(1.f, 0.24f, 0.17f);
		Look.Light = FLinearColor(1.f, 0.16f, 0.09f);
		return Look;
	}

	/** Trois ou quatre gros blocs qui se soulèvent lourdement et une colonne de poussière haute : le poids d'un boss. */
	void Heave(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& Center, float RadiusCm)
	{
		const float K = FMath::Clamp(RadiusCm / 350.f, 0.7f, 1.5f);
		Sim.Burst(Cfg.Bursts.Rock, Emit(4.f, 1.25f, 3.9f * K, 1.35f, 1.f, RadiusCm * 0.45f), Center + UpZ * 25.0, UpZ, Mix(Look.Stone, Look.Rim, 0.18f));
		for (int32 I = 0; I < 3; ++I)
		{
			const float Z = static_cast<float>(I);
			if (Look.Haze < 1.f) { continue; }
			Sim.Burst(Cfg.Bursts.Smoke, Emit(3.f, 2.1f, (1.f + 0.35f * Z) * K, 1.5f, 0.7f, RadiusCm * 0.2f, 0.05f * Z), Center + UpZ * static_cast<double>(40.f + 90.f * Z), UpZ, Look.Dust);
		}
	}

	/** Pierre fendue sous un coup : fissures irrégulières, chaudes au cœur puis froides, jamais un disque. */
	void Crack(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& At, float RadiusCm, int32 Seed)
	{
		FBSVfxCrater C;
		C.At = At;
		C.RadiusCm = RadiusCm;
		C.YawDeg = 360.f * Hash(Seed + FMath::RoundToInt(static_cast<float>(At.X * 0.1 + At.Y * 0.07)), 46);
		C.Life = Cfg.Boss.CraterLife * 0.5f;
		C.Alpha = Cfg.Boss.CraterAlpha * 0.85f;
		C.Color = Cfg.Boss.CraterColor;
		C.Heat = FMath::Clamp(Look.EmberEnergy / 6.f, 0.f, 1.f) * 0.7f;
		Sim.Add(C);
	}

	/** Éclats d'énergie penchés vers l'extérieur, à la distance qui touche : irréguliers, jamais un anneau. */
	void OutwardShards(FBSVfxSim& Sim, const FBSVfxRamp& R, const FVector& Center, float RadiusCm, int32 Count, float Low, float High, float Energy)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + 0.6f * Hash(I, 51)) / static_cast<float>(FMath::Max(Count, 1)));
			FBSVfxSpike P;
			P.Base = Center + D * (RadiusCm * FMath::Lerp(0.86f, 0.98f, Hash(I, 52)));
			P.Dir = (UpZ + D * 0.7).GetSafeNormal();
			P.HeightCm = FMath::Lerp(Low, High, Hash(I, 53));
			P.WidthCm = 13.f;
			P.Rise = 0.05f;
			P.Hold = 0.08f;
			P.Fall = 0.14f;
			P.DelayS = 0.04f;
			P.Energy = Energy;
			P.Color = Mix(R.Body, R.Core, 0.2f);
			Sim.Add(P);
		}
	}

	/** Roulis (°) qui met la normale d'un croissant d'axe Dir sur Axis (repère de FBSVfxSim::BuildBlade). */
	float RollOnto(const FVector& Dir, const FVector& Axis)
	{
		const FVector Ref = FMath::Abs(Dir.Z) > 0.95 ? FVector(1, 0, 0) : UpZ;
		const FVector Lat = FVector::CrossProduct(Ref, Dir).GetSafeNormal();
		const FVector Up = FVector::CrossProduct(Dir, Lat);
		return FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(-FVector::DotProduct(Axis, Lat)), static_cast<float>(FVector::DotProduct(Axis, Up))));
	}

	/** Sabre d'énergie courbé, centré sur At, couché dans le plan d'axe Axis et tourné de AngleRad. */
	FBSVfxBlade Sabre(const FBSVfxRamp& Ramp, const FVector& At, const FVector& Axis, float AngleRad, float HalfLengthCm, float WidthCm, float ThickCm, float Energy)
	{
		FVector U;
		FVector V;
		Basis(Axis, U, V);
		FBSVfxBlade B;
		B.Ramp = Ramp;
		B.HalfDeg = 34.f;
		B.R0 = B.R1 = HalfLengthCm / FMath::Sin(FMath::DegreesToRadians(B.HalfDeg));
		B.Dir = (U * FMath::Cos(AngleRad) + V * FMath::Sin(AngleRad)).GetSafeNormal();
		B.Center = At - B.Dir * (B.R0 * 0.93f);
		B.TiltDeg = RollOnto(B.Dir, Axis);
		B.WidthCm = WidthCm;
		B.ThickCm = ThickCm;
		B.Energy = Energy;
		return B;
	}

	/** Fantassin, fin de combo : une tôle de lumière large et épaisse, et la ferraille qu'elle arrache dans son sillage. */
	void FantassinBody(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& F, float ReachCm, bool bSheet)
	{
		const float Power = Cfg.FantassinHeavy.Body;
		FBSVfxBlade B;
		B.Ramp = Cfg.FantassinRamp;
		B.Center = Feet + UpZ * 105.0;
		B.Dir = Yaw(F, 12.f);
		B.R0 = B.R1 = ReachCm * 0.72f;
		B.HalfDeg = 62.f;
		B.WidthCm = 92.f;
		B.ThickCm = 46.f;
		B.TiltDeg = 34.f;
		B.Life = 0.24f;
		B.Sweep = 0.28f;
		B.Energy = 0.9f * Power;
		if (bSheet) { Sim.Add(B); } // balayage de côté : faux quand la lame tombe à la verticale
		// Rognures de tôle sombre, minces et nombreuses : grosses et claires, elles cachaient les zones de danger
		for (int32 I = 0; I < 14; ++I)
		{
			const float T = static_cast<float>(I) / 13.f;
			const FVector D = Yaw(F, FMath::Lerp(-50.f, 62.f, T) + 8.f * Hash(I, 301));
			FBSVfxSpike P;
			P.Base = Feet + D * static_cast<double>(ReachCm * FMath::Lerp(0.5f, 0.82f, Hash(I, 302)));
			P.Dir = (UpZ + Yaw(D, 60.f) * 0.9 + D * 0.3).GetSafeNormal(); // couchées dans le sens de la lame
			P.HeightCm = FMath::Lerp(20.f, 46.f, T) * FMath::Lerp(0.6f, 1.25f, Hash(I, 303)) * Power;
			P.WidthCm = P.HeightCm * FMath::Lerp(0.16f, 0.3f, Hash(I, 305));
			P.Rise = 0.04f;
			P.Hold = 0.09f;
			P.Fall = 0.16f;
			P.DelayS = 0.07f * T;
			P.bSolid = true;
			P.Color = Mix(Cfg.Metal, FLinearColor(0.02f, 0.021f, 0.024f), 0.6f + 0.3f * Hash(I, 304));
			P.Seed = 300 + I;
			Sim.Add(P);
		}
	}

	/** Une lueur d'ultime qui passe devant un ennemi ou un danger devient un filet pâle : on le voit toujours au travers. */
	void Unveil(const FBSVfxSim& Sim, FBSVfxSpear& L)
	{
		if (Sim.Sight.Veils(L.From, L.From + L.Dir * static_cast<double>(L.LengthCm), L.WidthCm))
		{
			L.WidthCm *= 0.4f;
			L.Energy *= 0.45f;
		}
	}

	/** De l'éclat des lames au retour au sol, dans le geste de la Tempête (gestes.json : lames à 0,30 s, sol à 0,46 s). */
	constexpr float StormLandS = 0.16f;

	/** Tempête dévorante : les lames géantes partent dans l'axe des vraies, et deux mâchoires de tôle se dressent au bout de leur course. */
	void FantassinJaws(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Floor, int32 Count)
	{
		const float Power = Cfg.FantassinHeavy.Ultimate;
		const float Reach = Cfg.Fantassin.N(TEXT("ultimate.shock_radius")) * CmPerM;
		const int32 N = FMath::Max(FMath::Min(Count, 8), 1);
		for (int32 I = 0; I < N; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 360.f * static_cast<float>(I) / static_cast<float>(N));
			// Une lame sur deux seulement : la grande lame du coup doit rester seule à l'image
			if (I % 2 == 0)
			{
				FBSVfxSpear Giant;
				Giant.Ramp = Cfg.FantassinRamp;
				Giant.From = Floor + UpZ * static_cast<double>(FMath::Lerp(95.f, 170.f, Hash(I, 311))) + D * 190.0;
				Giant.Dir = (D + UpZ * static_cast<double>(FMath::Lerp(0.02f, 0.14f, Hash(I, 312)))).GetSafeNormal();
				Giant.LengthCm = Reach * 0.85f;
				Giant.WidthCm = 44.f * Power; // longue et fine : une lame, pas un nuage
				Giant.Life = 0.24f;
				Giant.Sweep = 0.5f;
				Giant.Energy = 0.85f;
				Giant.DelayS = 0.012f * static_cast<float>(I % 3);
				Giant.NearCm = 760.f;
				Unveil(Sim, Giant);
				Sim.Add(Giant);
			}
			// Trois crocs de tôle par lame, inégaux, penchés vers le centre : la tempête mord ce qu'elle encercle
			for (int32 K = 0; K < 3; ++K)
			{
				const int32 Pick = I * 3 + K;
				const FVector Out = Yaw(D, 15.f * (static_cast<float>(K) - 1.f) + 6.f * (Hash(Pick, 313) - 0.5f));
				FBSVfxSpike Fang;
				Fang.Base = Floor + Out * static_cast<double>(Reach * FMath::Lerp(0.86f, 1.02f, Hash(Pick, 314)));
				Fang.Dir = (UpZ - Out * 0.42 + Yaw(Out, 90.f) * static_cast<double>(0.3f * (Hash(Pick, 315) - 0.5f))).GetSafeNormal();
				Fang.HeightCm = (K == 1 ? 200.f : 125.f) * FMath::Lerp(0.8f, 1.15f, Hash(Pick, 316)) * Power;
				Fang.WidthCm = Fang.HeightCm * 0.2f;
				Fang.Rise = 0.07f;
				Fang.Hold = 0.16f + 0.08f * Hash(Pick, 317);
				Fang.Fall = 0.24f;
				Fang.DelayS = StormLandS + 0.05f * Hash(Pick, 318);
				Fang.bSolid = true;
				Fang.Color = Mix(Cfg.Metal, FLinearColor(0.02f, 0.021f, 0.024f), 0.45f + 0.3f * Hash(Pick, 319));
				Fang.Seed = 330 + Pick;
				Sim.Fit(Fang);
				Sim.Add(Fang);
				if (K == 1) { RampartGlint(Sim, Cfg.FantassinRamp, Fang, Out * -1.0); }
			}
		}
	}

	/** Sévère, coup fort : trois langues épaisses côte à côte, couchées dans le sens du coup. Du feu qui a un corps. */
	void SevereBody(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& F, float HeightM)
	{
		const float Power = Cfg.SevereHeavy.Body;
		FBSVfxRamp R = Cfg.SevereRamp;
		R.Core = Mix(R.Core, R.Body, 0.45f); // elles se superposent : un cœur clair y ferait un aplat blanc
		for (int32 I = 0; I < 3; ++I)
		{
			const float K = static_cast<float>(I) - 1.f;
			const FVector Out = Yaw(F, 90.f) * static_cast<double>(K);
			Tongue(Sim, R, At + Out * 48.0 - UpZ * static_cast<double>(20.f + 12.f * FMath::Abs(K)), HeightM * (1.f - 0.22f * FMath::Abs(K)) * Power, 0.36f * Power, 0.3f, 1.5f,
				F * 0.75 + Out * 0.55, 0.025f * FMath::Abs(K));
		}
	}

	/** Couronne ardente : au bout de sa course, la vague se dresse en sept pointes géantes, la couronne de Sévère posée sur l'arène. */
	void SevereCrownWave(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Ground, const FVector& F, float ReachCm, float HalfAngleDeg, float WaveS, float Force)
	{
		const float Power = Cfg.SevereHeavy.Ultimate * Force;
		FBSVfxRamp R = Cfg.SevereRamp;
		R.Core = Mix(R.Core, R.Body, 0.6f);
		constexpr int32 Points = 7;
		for (int32 I = 0; I < Points; ++I)
		{
			const float K = static_cast<float>(I) / static_cast<float>(Points - 1) * 2.f - 1.f;
			const FVector D = Yaw(F, HalfAngleDeg * 0.92f * K);
			const FVector Foot = Ground + D * static_cast<double>(ReachCm * 0.92f);
			// La pointe du milieu domine, comme sur une couronne : une rangée de flammes égales ne dessine rien
			const float Tall = (I % 2 == 1 ? 7.6f : 4.2f) * (1.f - 0.3f * FMath::Abs(K)) * Power;
			const float Delay = WaveS * 0.92f + 0.03f * static_cast<float>(FMath::Abs(I - Points / 2));
			Tongue(Sim, R, Foot, Tall, Tall * 0.17f, 0.8f, 2.3f, D * 0.14, Delay, 0, BSVfxRecipes::SevereWaveMark);
			// Le socle : la pierre noircie se fend et porte chaque pointe
			for (int32 J = -1; J <= 1; J += 2)
			{
				FBSVfxSpike P;
				P.Base = Foot + Yaw(D, 90.f) * static_cast<double>(J * 55.f);
				P.Dir = (UpZ + Yaw(D, 90.f) * (0.35 * J) + D * 0.2).GetSafeNormal();
				P.HeightCm = (70.f + 55.f * Hash(I * 2 + J, 321)) * Power;
				P.WidthCm = P.HeightCm * 0.6f;
				P.Rise = 0.05f;
				P.Hold = 0.34f;
				P.Fall = 0.25f;
				P.DelayS = Delay;
				P.bSolid = true;
				P.Color = Cfg.Soot;
				P.Seed = 340 + I * 2 + J;
				Sim.Fit(P);
				Sim.Add(P);
			}
		}
		Light(Sim, Ground + F * static_cast<double>(ReachCm * 0.8f) + UpZ * 220.0, R.Body, 3.2f * Force, 1100.f, 0.4f, 0.05f, WaveS * 0.9f);
	}

	/** Demain-9, coup fort : le même coup vu à cinq instants, ouvert en éventail épais autour de la hanche. */
	void DemainBody(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxBlade& Kick)
	{
		const float Power = Cfg.DemainHeavy.Body;
		const FVector Right = Yaw(Kick.Dir, 90.f);
		constexpr int32 Beats = 5;
		for (int32 I = 0; I < Beats; ++I)
		{
			const float T = static_cast<float>(I) / static_cast<float>(Beats - 1);
			// Chaque instant plus ancien est plus couché : de dos, l'éventail s'ouvre au lieu de se lire comme un trait
			const float Roll = FMath::DegreesToRadians(Kick.TiltDeg - 62.f * (1.f - T));
			const FVector Across = Right * static_cast<double>(FMath::Cos(Roll)) + UpZ * static_cast<double>(FMath::Sin(Roll));
			const float A = FMath::DegreesToRadians(FMath::Lerp(40.f, 66.f, T) * Kick.Side);
			FBSVfxSpear L;
			L.Dir = (Kick.Dir * static_cast<double>(FMath::Cos(A)) + Across * static_cast<double>(FMath::Sin(A))).GetSafeNormal();
			L.From = Kick.Center + L.Dir * 55.0;
			L.LengthCm = Kick.R0 * FMath::Lerp(0.85f, 1.1f, T);
			L.WidthCm = 64.f * Power * FMath::Lerp(0.7f, 1.f, T);
			L.Life = 0.2f;
			L.Sweep = 0.2f;
			L.DelayS = 0.016f * static_cast<float>(I);
			L.Energy = FMath::Lerp(0.35f, 1.1f, T * T); // le passé pâlit, le présent frappe
			L.Ramp = Cfg.DemainAt(I);
			L.Ramp.Core = Mix(L.Ramp.Core, L.Ramp.Deep, 0.5f * (1.f - T));
			L.NearCm = 260.f;
			Sim.Add(L);
		}
	}

	/** Bits : débris selon la matière du boss. */
	const FBSVfxBurst& Bits(const FBSVfxConfig& Cfg, const FBSVfxSignature& Look)
	{
		return Look.Debris == TEXT("scrap") ? Cfg.Bursts.Scrap : Look.Debris == TEXT("embers") ? Cfg.Bursts.Embers : Look.Debris == TEXT("smoke") ? Cfg.Bursts.Smoke : Cfg.Bursts.Debris;
	}
}

namespace BSVfxRecipes
{
	using namespace BSVfxRecipesDetail;

	// --- Boss -------------------------------------------------------------------------------------------------------

	void AstralBeam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& Dir, float LengthCm, float HalfWidthCm, int32 Serial)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FBSVfxSignature& Look = Cfg.SignatureOf(TEXT("astrarique"));
		FBSVfxRamp R;
		R.Core = Look.Flash;
		R.Body = Look.Ember;
		R.Deep = Mix(Look.Ember, FLinearColor(0.f, 0.f, 0.f), 0.7f);
		R.Dust = R.Deep;
		FVector U, V;
		BSVfxMath::Basis(Dir, U, V);
		// Lambeaux de Faille : ils naissent sur la gaine, s'enroulent et se décrochent vers le bout du rayon
		for (int32 I = 0; I < 4; ++I)
		{
			const int32 Seed = Serial * 7 + I;
			const float A = 2.f * PI * Hash(Seed, 151);
			const FVector Out = U * FMath::Cos(A) + V * FMath::Sin(A);
			const FVector Turned = V * FMath::Cos(A) - U * FMath::Sin(A);
			const FVector At = From + Dir * static_cast<double>(LengthCm * (static_cast<float>(I) + Hash(Seed, 152)) / 4.f);
			FBSVfxWisp W;
			W.From = At + Out * static_cast<double>(HalfWidthCm * 0.9f);
			W.To = At + Dir * static_cast<double>(FMath::Lerp(260.f, 560.f, Hash(Seed, 153))) + Turned * static_cast<double>(HalfWidthCm * 0.8f);
			W.Lift = Dir * 160.0 + (Out + Turned) * static_cast<double>(HalfWidthCm * FMath::Lerp(0.5f, 1.3f, Hash(Seed, 154)));
			W.Life = FMath::Lerp(0.22f, 0.4f, Hash(Seed, 155));
			W.Tail = 0.55f;
			W.RadiusCm = FMath::Lerp(7.f, 17.f, Hash(Seed, 156));
			W.Energy = 2.4f;
			W.bFree = true;
			W.Ramp = R;
			Sim.Add(W);
		}
		// Le sol sous le rayon se soulève par endroits, et la braise vert-de-gris monte
		const FVector Foot = From + Dir * static_cast<double>(LengthCm * Hash(Serial, 157)) + U * static_cast<double>(HalfWidthCm * (2.f * Hash(Serial, 158) - 1.f));
		Sim.Burst(Cfg.Bursts.Embers, Emit(4.f, 1.3f, 1.f, 1.f, 1.f, HalfWidthCm * 0.6f), Foot, UpZ + Dir * 0.6, Look.Ember);
		Sim.Burst(Bits(Cfg, Look), Emit(2.f, 1.1f, 1.1f), FVector(Foot.X, Foot.Y, Sim.FloorZ + 8.0), UpZ, Look.DebrisColor);
	}

	void AstralLine(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& Dir, float LengthCm, float Power)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FBSVfxSignature& Look = Cfg.SignatureOf(TEXT("astrarique"));
		Sim.FloorZ = static_cast<float>(From.Z);
		const FVector Side = FVector::CrossProduct(UpZ, Dir);
		const int32 Steps = FMath::Max(FMath::CeilToInt(LengthCm / 65.f), 3);
		const int32 Seed = FMath::RoundToInt(static_cast<float>(From.X + Dir.X * 997.0) * 0.37f + static_cast<float>(From.Y + Dir.Y * 991.0) * 0.71f);
		for (int32 I = 0; I < Steps; ++I)
		{
			const float K = (static_cast<float>(I) + 0.2f + 0.6f * Hash(Seed + I, 61)) / static_cast<float>(Steps);
			const float Bank = I % 2 == 0 ? 1.f : -1.f;
			const FVector Out = Side * static_cast<double>(Bank);
			const FVector At = From + Dir * static_cast<double>(LengthCm * K) + Out * static_cast<double>(FMath::Lerp(16.f, 58.f, Hash(Seed + I, 62)) * Power);
			Slab(Sim, Look, At, Out + Dir * static_cast<double>(Hash(Seed + I, 63) - 0.5f), FMath::Lerp(34.f, 68.f, Hash(Seed + I, 64)) * Power, Seed + I);
			Sim.Burst(Bits(Cfg, Look), Emit(2.f * Power, 0.8f, 1.3f), At + UpZ * 10.0, UpZ + Out * 0.6, Look.DebrisColor);
			if (I % 3 == 0)
			{
				Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 0.8f, 0.7f, 1.1f, 0.6f), At + UpZ * 15.0, UpZ + Out * 0.5, Look.Dust);
			}
			if (I % 2 == 0)
			{
				Sim.Burst(Cfg.Bursts.Embers, Emit(2.f * Power, 1.2f, 0.9f, 1.1f, 0.8f, 40.f), At + UpZ * 15.0, UpZ, Look.Ember);
				continue;
			}
			// La lueur monte des trous entre les dalles, par bouquets inégaux : jamais une rangée d'aiguilles
			if (Hash(Seed + I / 4, 67) < 0.38f)
			{
				continue;
			}
			FBSVfxSpike P;
			P.Base = From + Dir * static_cast<double>(LengthCm * K) - Out * 12.0;
			P.Dir = (UpZ + Out * static_cast<double>(0.5f * Hash(Seed + I, 65)) + Dir * static_cast<double>(0.9f * Hash(Seed + I, 69))).GetSafeNormal();
			const float Tall = Hash(Seed + I, 66);
			P.HeightCm = FMath::Lerp(45.f, 230.f, Tall * Tall) * Power;
			P.WidthCm = FMath::Lerp(8.f, 24.f, Hash(Seed + I, 68));
			P.Rise = 0.04f;
			P.Hold = 0.06f;
			P.Fall = 0.2f;
			P.DelayS = 0.05f * K;
			P.Energy = 3.f;
			P.Color = Look.Flash;
			Sim.Add(P);
		}
	}

	void BossDisc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Matter, const FVector& Center, float RadiusCm, bool bCrater)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FBSVfxSignature Look = StruckLook(Matter);
		const float R = RadiusCm / CmPerM;
		const FBSVfxBossTuning& T = Cfg.Boss;
		Sim.FloorZ = static_cast<float>(Center.Z);
		Flare(Sim, Cfg, Center + UpZ * 40.0, Look.Flash, R * T.FlashShare * 2.f);

		// Le bord de la zone se lit à sa taille : bouffées et éclats y naissent, par paquets inégaux
		const int32 Dust = FMath::Clamp(FMath::RoundToInt(6.f * R), 12, 40);
		const int32 Chips = FMath::Clamp(FMath::RoundToInt(7.f * R), 14, 48);
		const int32 Seed = FMath::RoundToInt(static_cast<float>(Center.X) * 0.37f + static_cast<float>(Center.Y) * 0.71f);
		const int32 DustSpots = FMath::Max(Dust / 2, 1);
		for (int32 I = 0; I < DustSpots; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + 0.7f * Hash(Seed + I, 1)) / static_cast<float>(DustSpots));
			const FVector At = Center + D * (RadiusCm * FMath::Lerp(0.8f, 1.f, Hash(Seed + I, 2))) + UpZ * 20.0;
			Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 0.7f, FMath::Clamp(0.35f + 0.12f * R, 0.5f, 1.1f), 1.1f, 0.8f), At, D + UpZ * 0.7, Look.Dust);
		}
		const int32 ChipSpots = FMath::Max(Chips / 3, 1);
		const FBSVfxBurst& Bit = Bits(Cfg, Look);
		for (int32 I = 0; I < ChipSpots; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + Hash(Seed + I, 3)) / static_cast<float>(ChipSpots));
			const FVector At = Center + D * (RadiusCm * FMath::Lerp(0.68f, 0.85f, Hash(Seed + I, 4))) + UpZ * 10.0;
			Sim.Burst(Bit, Emit(3.f, 0.8f, 1.5f), At, D * 0.6 + UpZ, Look.DebrisColor);
		}
		// Dalles soulevées au cœur : elles pointent vers l'extérieur, puis retombent
		const int32 Slabs = FMath::Clamp(FMath::RoundToInt(3.f * R), 5, 12);
		for (int32 I = 0; I < Slabs; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + 0.6f * Hash(Seed + I, 5)) / static_cast<float>(Slabs));
			Slab(Sim, Look, Center + D * (RadiusCm * FMath::Lerp(0.35f, 0.75f, Hash(Seed + I, 6))), D, FMath::Min(22.f + RadiusCm * 0.12f, 75.f), Seed + I);
		}
		Sim.Burst(Cfg.Bursts.Embers, Emit(FMath::Clamp(3.f * R, 6.f, 18.f), 1.3f, 1.f, 1.f, FMath::Clamp(Look.EmberEnergy / 3.5f, 0.2f, 1.f), RadiusCm * 0.5f), Center + UpZ * 20.0, UpZ, Look.Ember);
		Rubble(Sim, Cfg, Look, Center, RadiusCm, 1.f);
		Heave(Sim, Cfg, Look, Center, RadiusCm);
		const int32 Hots = FMath::Clamp(FMath::RoundToInt(R * R * 1.6f), 7, 22);
		for (int32 I = 0; I < Hots; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 137.5f * static_cast<float>(I) + 30.f * Hash(Seed + I, 115));
			HotSpot(Sim, Look, Center + D * (RadiusCm * 0.93f * FMath::Sqrt((static_cast<float>(I) + 0.5f) / static_cast<float>(Hots))), D, FMath::Clamp(RadiusCm * 0.24f, 45.f, 95.f), Seed + I);
		}
		if (Look.Sparks > 0.f)
		{
			Sim.Burst(Cfg.Bursts.Sparks, Emit(30.f * Look.Sparks), Center + UpZ * 20.0, UpZ, Look.Flash);
		}
		Light(Sim, Center + UpZ * FMath::Min(0.35f * RadiusCm, 200.f), Look.Light, Look.LightEnergy,
			FMath::Max(RadiusCm, 50.f) * T.LightRangeShare + 200.f, 0.03f + T.LightS, 0.03f);
		if (bCrater)
		{
			FBSVfxCrater C;
			C.At = Center;
			C.RadiusCm = RadiusCm;
			C.YawDeg = FMath::RadiansToDegrees(Wrap(static_cast<float>(Center.X) * 0.017f + static_cast<float>(Center.Y) * 0.023f, 2.f * PI));
			C.Life = T.CraterLife;
			C.Alpha = T.CraterAlpha;
			C.Color = T.CraterColor;
			C.Heat = FMath::Clamp(Look.EmberEnergy / 6.f, 0.f, 1.f);
			Sim.Add(C);
		}
	}

	void TrapSlam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FLinearColor& Mark, const FVector& Center, float RadiusCm)
	{
		FBSVfxSignature Look = Cfg.SignatureOf(TEXT("contremaitre"));
		const FLinearColor Dull(Mark.R * 0.5f, Mark.G * 0.5f, Mark.B * 0.5f);
		Look.Ember = Look.Flash = Look.Light = Dull;
		Look.DebrisColor = Mix(Look.DebrisColor, Mark, 0.35f);
		Look.Dust = Mix(Look.Dust, Mark, 0.3f);
		Look.EmberEnergy *= 0.35f;
		Look.LightEnergy *= 0.4f;
		Look.Sparks = Look.Molten = 0.f;
		BossDisc(Sim, Cfg, Look, Center, RadiusCm, false);
	}

	void GroundBreak(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color, float LifeS, float Scale, int32 Seed)
	{
		constexpr int32 Stones = 5;
		const FBSVfxFoeStones Foe(Sim);
		const float Span = FMath::Max(LifeS, 0.3f);
		Sim.FloorZ = static_cast<float>(Feet.Z);
		const FLinearColor Rock = Mix(Cfg.Stone, FLinearColor(0.f, 0.f, 0.f), 0.25f);
		for (int32 I = 0; I < Stones; ++I)
		{
			const int32 Pick = Seed * 11 + I;
			const FVector Out = Yaw(FVector(1.0, 0.0, 0.0), 360.f * (static_cast<float>(I) + 0.6f * Hash(Pick, 181)) / static_cast<float>(Stones));
			FBSVfxSpike S;
			S.HeightCm = FMath::Lerp(34.f, 78.f, Hash(Pick, 182)) * Scale;
			S.WidthCm = S.HeightCm * FMath::Lerp(0.75f, 1.2f, Hash(Pick, 183));
			S.Base = Feet + Out * static_cast<double>(FMath::Lerp(30.f, 52.f, Hash(Pick, 184)) * Scale);
			S.Dir = (Out * static_cast<double>(FMath::Lerp(0.45f, 1.f, Hash(Pick, 185))) + UpZ).GetSafeNormal(); // écartées par ce qui pousse dessous
			S.DelayS = Span * 0.45f * static_cast<float>(I) / static_cast<float>(Stones);
			S.Rise = Span * 0.35f;
			S.Hold = Span - S.DelayS - S.Rise + 0.25f;
			S.Fall = 0.4f;
			S.bSolid = true;
			S.Color = Mix(Rock, Cfg.Stone, Hash(Pick, 186));
			Sim.Add(S);
		}
		// La couleur dit le genre d'attaque : elle monte du trou, au milieu des pierres, et finit avec la sortie
		FBSVfxRamp Glow;
		Glow.Body = Color;
		Glow.Core = Mix(Color, FLinearColor(1.f, 1.f, 1.f), 0.25f);
		Glow.Deep = Mix(Color, FLinearColor(0.f, 0.f, 0.f), 0.7f);
		Glow.Dust = Cfg.Stone;
		for (int32 I = 0; I < 4; ++I)
		{
			const int32 Pick = Seed * 11 + I;
			const FVector Out = Yaw(FVector(1.0, 0.0, 0.0), 90.f * (static_cast<float>(I) + Hash(Pick, 187)));
			const float K = static_cast<float>(I) / 4.f;
			Tongue(Sim, Glow, Feet + Out * static_cast<double>(16.f * Scale), FMath::Lerp(0.6f, 1.5f, K) * Scale, 0.3f * Scale, Span * (1.05f - 0.55f * K), 1.6f, Out * 0.25, Span * 0.55f * K);
		}
		Sim.Burst(Cfg.Bursts.Debris, Emit(6.f, 0.8f, 0.8f * Scale, 1.f, 1.f, 40.f * Scale), Feet + UpZ * 10.0, UpZ, Rock);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(3.f, 0.8f, 0.8f * Scale, 1.1f, 0.5f, 40.f * Scale), Feet + UpZ * 15.0, UpZ, Cfg.Stone);
	}

	void TrapCatch(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FLinearColor& Mark, const FVector& Feet, int32 Count)
	{
		const float K = 1.f + 0.2f * static_cast<float>(FMath::Clamp(Count, 1, 4) - 1);
		const FLinearColor& Gold = Cfg.Corpse.Reward;
		Sim.FloorZ = static_cast<float>(Feet.Z);
		FBSVfxRamp Ray;
		Ray.Core = Mix(Gold, FLinearColor(1.f, 1.f, 1.f), 0.35f);
		Ray.Body = Gold;
		Ray.Deep = Ray.Dust = Mix(Gold, FLinearColor(0.f, 0.f, 0.f), 0.55f);
		Spear(Sim, Ray, Feet + UpZ * 20.0, UpZ, 330.f * K, 0.34f * K, 0.34f, 2.f, 0.25f);
		// Six éclats couchés en étoile irrégulière, au ras du sol : on voit d'où vient l'or
		for (int32 I = 0; I < 6; ++I)
		{
			const FVector Out = Yaw(FVector(1.0, 0.0, 0.0), 60.f * static_cast<float>(I) + 26.f * Hash(I, 71));
			Spear(Sim, Ray, Feet + Out * 34.0 + UpZ * 16.0, (Out + UpZ * 0.28).GetSafeNormal(), FMath::Lerp(70.f, 150.f, Hash(I, 72)) * K, 0.13f, 0.24f, 1.3f, 0.3f);
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(16.f * K, 1.1f, 1.3f, 1.3f, 1.f, 30.f), Feet + UpZ * 90.0, UpZ, Gold);
		Sim.Burst(Cfg.Bursts.Rock, Emit(7.f * K, 1.2f, 1.1f, 1.f, 1.f, 40.f), Feet + UpZ * 30.0, UpZ, Mark);
		Light(Sim, Feet + UpZ * 120.0, Gold, 3.f * K, 520.f, 0.4f);
	}

	void TrapArc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FLinearColor& Color, float K, bool bLive, int32 Beat)
	{
		const FBSVfxTierScope Threat(Sim, EBSVfxTier::Danger);
		const FVector Way = To - From;
		const float Dist = static_cast<float>(Way.Size());
		if (Dist < 20.f)
		{
			return;
		}
		const float Grow = bLive ? 1.f : FMath::Clamp(K, 0.f, 1.f);
		FBSVfxSpear Leg;
		Leg.Ramp.Core = Mix(Color, FLinearColor(1.f, 1.f, 1.f), bLive ? 0.3f : 0.12f);
		Leg.Ramp.Body = Color;
		Leg.Ramp.Deep = Leg.Ramp.Dust = Mix(Color, FLinearColor(0.f, 0.f, 0.f), 0.6f);
		Leg.WidthCm = bLive ? 40.f : FMath::Lerp(9.f, 28.f, Grow);
		Leg.Energy = bLive ? 2.f : FMath::Lerp(0.8f, 1.5f, Grow);
		const FVector Across = Yaw(Flat(Way), 90.f);
		const float Swing = bLive ? 24.f : 9.f;
		const int32 Links = FMath::Clamp(FMath::RoundToInt(Dist / 130.f), 4, 12);
		FVector Last = From;
		for (int32 I = 1; I <= Links; ++I)
		{
			const float T = static_cast<float>(I) / static_cast<float>(Links);
			const float Side = (I % 2 == 0 ? 1.f : -1.f) * FMath::Lerp(0.5f, 1.f, Hash(I + Beat * 13, 63));
			const FVector Next = I == Links ? To : From + Way * static_cast<double>(T) + Across * static_cast<double>(Swing * Side) + UpZ * static_cast<double>(Swing * (Hash(I + Beat * 13, 64) - 0.4f));
			const FVector Step = Next - Last;
			// Les segments se recouvrent : une ligne sans trou d'une fourche à l'autre
			Leg.Dir = Step.GetSafeNormal();
			Leg.From = Last - Step * 0.3;
			Leg.LengthCm = static_cast<float>(Step.Size()) * 1.6f;
			Leg.Seed = 700 + I;
			Sim.Hold(Leg);
			Last = Next;
		}
		// Les deux fourches brûlent : on voit d'où à où elle va passer, même au-dessus d'une foule
		for (const FVector& Fork : { From, To })
		{
			Leg.From = Fork - UpZ * 85.0;
			Leg.Dir = UpZ;
			Leg.LengthCm = 150.f;
			Leg.WidthCm = bLive ? 58.f : FMath::Lerp(20.f, 46.f, Grow);
			Leg.Seed = 720;
			Sim.Hold(Leg);
			FBSVfxLight Lamp;
			Lamp.At = Fork;
			Lamp.Color = Color;
			Lamp.Energy = bLive ? 3.f : FMath::Lerp(0.6f, 2.2f, Grow);
			Lamp.RangeCm = 520.f;
			Sim.Hold(Lamp);
		}
	}

	void BossRing(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Matter, const FVector& Center, float InnerCm, float OuterCm)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FBSVfxSignature Look = StruckLook(Matter);
		Sim.FloorZ = static_cast<float>(Center.Z);
		const float Mid = (InnerCm + OuterCm) * 0.5f;
		const float Half = (OuterCm - InnerCm) * 0.5f;
		const FBSVfxBurst& Bit = Bits(Cfg, Look);
		const int32 Seed = FMath::RoundToInt(static_cast<float>(Center.X) * 0.37f + static_cast<float>(Center.Y) * 0.71f);
		// Un bouquet tous les 1,1 m de tour : la bande se lit d'un trait, le centre reste vide
		const int32 Spots = FMath::Clamp(FMath::RoundToInt(2.f * PI * Mid / 110.f), 12, 40);
		for (int32 I = 0; I < Spots; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + 0.6f * Hash(Seed + I, 1)) / static_cast<float>(Spots));
			const auto At = [&](int32 Salt, float From, float To) { return Center + D * static_cast<double>(Mid + Half * FMath::Lerp(From, To, Hash(Seed + I, Salt))); };
			// Les deux bords de la bande, puis son cœur
			Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 0.7f, 0.8f, 1.1f, 0.8f), At(2, 0.6f, 0.9f) + UpZ * 20.0, D + UpZ * 0.7, Look.Dust);
			Sim.Burst(Bit, Emit(2.f, 0.8f, 1.3f), At(3, -0.85f, -0.6f) + UpZ * 10.0, UpZ + D * 0.2, Look.DebrisColor);
			HotSpot(Sim, Look, At(4, -0.7f, 0.7f), D, FMath::Clamp(Half * 0.45f, 45.f, 95.f), Seed + I);
			if (I % 2 == 0)
			{
				Slab(Sim, Look, At(5, -0.5f, 0.5f), D, FMath::Min(22.f + Half * 0.2f, 60.f), Seed + I);
				Sim.Burst(Cfg.Bursts.Embers, Emit(2.f, 1.3f, 1.f, 1.f, FMath::Clamp(Look.EmberEnergy / 3.5f, 0.2f, 1.f), Half * 0.5f), At(6, -0.5f, 0.5f) + UpZ * 20.0, UpZ, Look.Ember);
			}
		}
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 120.f * static_cast<float>(I) + 40.f * Hash(Seed, 7));
			Light(Sim, Center + D * static_cast<double>(Mid) + UpZ * 80.0, Look.Light, Look.LightEnergy * 0.5f, Half * 2.f + 200.f, 0.03f + Cfg.Boss.LightS, 0.03f);
		}
	}

	void BossSector(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Matter, const FVector& Center, const FVector& Dir, float RadiusCm, float WidthDeg)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FBSVfxSignature Look = StruckLook(Matter);
		const FVector F = Flat(Dir);
		const float R = RadiusCm / CmPerM;
		const float Step = Cfg.Boss.SectorStepM;
		Sim.FloorZ = static_cast<float>(Center.Z);
		const FBSVfxBurst& Bit = Bits(Cfg, Look);
		auto Spot = [&](const FVector& At, const FVector& Out)
		{
			// Les éclats retombent vers la pointe : rien ne vole hors du secteur qui frappe
			Sim.Burst(Bit, Emit(4.f, 0.6f, 1.1f, 1.f), At + UpZ * 10.0, Out * -0.7 + UpZ, Look.DebrisColor);
			Sim.Burst(Cfg.Bursts.Smoke, Emit(1.f, 0.5f, 0.36f * Look.Haze, 0.55f, 0.35f), At + UpZ * 15.0, Out * -0.3 + UpZ * 0.4, Look.Dust);
		};
		const int32 Edge = FMath::Max(FMath::CeilToInt(R / Step), 2);
		for (int32 S = -1; S <= 1; S += 2)
		{
			const FVector D = Yaw(F, WidthDeg * 0.5f * static_cast<float>(S));
			for (int32 I = 0; I < Edge; ++I)
			{
				Spot(Center + D * (RadiusCm * (static_cast<float>(I) + 0.5f) / static_cast<float>(Edge)), D);
			}
		}
		const int32 Arc = FMath::Max(FMath::CeilToInt(R * FMath::DegreesToRadians(WidthDeg) / Step), 2);
		for (int32 I = 0; I < Arc; ++I)
		{
			const FVector D = Yaw(F, WidthDeg * ((static_cast<float>(I) + 0.5f) / static_cast<float>(Arc) - 0.5f));
			Spot(Center + D * RadiusCm, D);
		}
		// Le contour exact se lit en dalles serrées : les deux côtés, puis l'arc du bout
		const float RimH = FMath::Min(18.f + RadiusCm * 0.09f, 48.f);
		const int32 Rays = FMath::Clamp(FMath::CeilToInt(R / 0.42f), 5, 14);
		for (int32 S = -1; S <= 1; S += 2)
		{
			// Deux arêtes continues, de la pointe au bout : dalles épaule contre épaule, de plus en plus hautes. Le secteur se lit d'abord par elles
			const FVector D = Yaw(F, WidthDeg * 0.5f * static_cast<float>(S));
			const FVector In = Yaw(D, -90.f * static_cast<float>(S));
			for (int32 I = 0; I < Rays; ++I)
			{
				const float Far = (static_cast<float>(I) + 0.6f) / static_cast<float>(Rays);
				FBSVfxSpike Wall;
				Wall.HeightCm = RimH * FMath::Lerp(1.25f, 2.3f, Far) * FMath::Lerp(0.8f, 1.2f, Hash(I, 41 + S)) * Look.HeightMult;
				Wall.WidthCm = FMath::Max(RadiusCm / static_cast<float>(Rays) * 1.25f, Wall.HeightCm * 0.6f);
				Wall.Base = Center + D * static_cast<double>(RadiusCm * Far * 0.97f) + In * static_cast<double>(Wall.WidthCm * 0.3f);
				Wall.Dir = (UpZ + In * -0.28 + D * 0.3).GetSafeNormal();
				Wall.Rise = 0.05f;
				Wall.Hold = 0.4f;
				Wall.Fall = 0.4f;
				Wall.DelayS = 0.05f * Far; // la déchirure court de la pointe vers le bout
				Wall.bSolid = true;
				Wall.Color = Mix(Look.Stone, Look.Rim, 0.2f + 0.3f * Hash(I, 45 + S));
				Wall.Seed = I * 2 + S + 20;
				Sim.Add(Wall);
			}
			FBSVfxRamp Seam;
			Seam.Core = Look.Flash;
			Seam.Body = Look.Ember;
			Seam.Deep = Seam.Dust = Mix(Look.Ember, FLinearColor(0.f, 0.f, 0.f), 0.7f);
			// Trois traits qui se recouvrent, au ras de l'arête : le côté reste rouge tant que la pierre est debout
			for (int32 I = 0; I < 3; ++I)
			{
				const float From = 0.04f + 0.29f * static_cast<float>(I);
				Spear(Sim, Seam, Center + D * static_cast<double>(RadiusCm * From) + In * -8.0 + UpZ * static_cast<double>(9.f + RimH * 0.28f * static_cast<float>(I)), D, RadiusCm * 0.38f, 0.3f + 0.08f * static_cast<float>(I), 0.55f + 0.08f * static_cast<float>(I), 2.8f, 0.16f, 0.02f * static_cast<float>(I));
			}
		}
		const int32 Front = FMath::Clamp(FMath::CeilToInt(R * FMath::DegreesToRadians(WidthDeg) / 0.8f), 4, 12);
		for (int32 I = 0; I < Front; ++I)
		{
			const FVector D = Yaw(F, WidthDeg * ((static_cast<float>(I) + 0.5f) / static_cast<float>(Front) - 0.5f));
			Slab(Sim, Look, Center + D * (RadiusCm * 0.96f), D, RimH * FMath::Lerp(0.8f, 1.3f, Hash(I, 43)), I + 40);
		}
		// Le coup laboure le secteur : dalles de plus en plus hautes vers le bord, braises au cœur
		const int32 Slabs = FMath::Clamp(FMath::RoundToInt(R * WidthDeg / 80.f), 3, 7);
		for (int32 I = 0; I < Slabs; ++I)
		{
			const FVector D = Yaw(F, WidthDeg * 0.9f * ((static_cast<float>(I) + 0.7f * Hash(I, 5)) / static_cast<float>(Slabs) - 0.5f));
			const float Far = FMath::Lerp(0.4f, 0.92f, Hash(I + 3, 6));
			Slab(Sim, Look, Center + D * (RadiusCm * Far), D, FMath::Min(20.f + RadiusCm * 0.13f, 70.f) * (0.3f + 0.3f * Far), I); // basses au centre : les deux côtés dominent
		}
		// Le milieu n'est pas vide : pierre fendue sous le coup, poussière rasante chassée vers le bord
		const int32 Cracks = FMath::Clamp(FMath::RoundToInt(R * WidthDeg / 150.f), 1, 3);
		for (int32 I = 0; I < Cracks; ++I)
		{
			const FVector D = Yaw(F, WidthDeg * 0.62f * ((static_cast<float>(I) + 0.5f) / static_cast<float>(Cracks) - 0.5f));
			Crack(Sim, Cfg, Look, Center + D * (RadiusCm * 0.56f), RadiusCm * FMath::Lerp(0.26f, 0.36f, Hash(I, 47)), I + 3);
			for (int32 K = 0; K < 3; ++K)
			{
				const float Far = 0.25f + 0.22f * static_cast<float>(K);
				Sim.Burst(Cfg.Bursts.Smoke, Emit(Look.Haze < 1.f ? 1.f : 3.f, 1.7f, 0.75f * Look.Haze, 0.95f * Look.Haze, 0.8f * Look.Haze, RadiusCm * 0.14f, 0.03f * static_cast<float>(K)), Center + D * (RadiusCm * Far) + UpZ * 12.0, D + UpZ * 0.12, Look.Dust);
			}
		}
		const FVector Heart = Center + F * (RadiusCm * 0.62f);
		Heave(Sim, Cfg, Look, Heart, RadiusCm * 0.2f); // les gros blocs retombent dans le secteur
		const int32 Hots = FMath::Clamp(FMath::RoundToInt(R * R * WidthDeg / 200.f), 6, 20);
		for (int32 I = 0; I < Hots; ++I)
		{
			const FVector D = Yaw(F, WidthDeg * 0.94f * (Wrap(static_cast<float>(I) * 0.618f, 1.f) - 0.5f));
			// Flammèches couchées, tirées depuis la pointe : le regard remonte à celui qui frappe
			const float Far = 0.86f * FMath::Sqrt((static_cast<float>(I) + 1.f) / static_cast<float>(Hots + 1));
			if (I % 2 == 0) { HotSpot(Sim, Look, Center + D * static_cast<double>(RadiusCm * Far), D * 2.2, FMath::Clamp(RadiusCm * 0.17f, 34.f, 70.f), I + 5); continue; }
			FBSVfxRamp Drag;
			Drag.Core = Look.Flash;
			Drag.Body = Look.Ember;
			Drag.Deep = Drag.Dust = Mix(Look.Ember, FLinearColor(0.f, 0.f, 0.f), 0.7f);
			Spear(Sim, Drag, Center + D * static_cast<double>(RadiusCm * Far * 0.45f) + UpZ * 16.0, (D + UpZ * 0.06).GetSafeNormal(), RadiusCm * Far * 0.5f, 0.16f, 0.24f + 0.08f * Hash(I, 48), 1.9f, 0.3f, 0.02f * Hash(I, 49));
		}
		Sim.Burst(Cfg.Bursts.Embers, Emit(FMath::Clamp(3.f * R, 6.f, 16.f), 1.3f, 1.f, 1.f, FMath::Clamp(Look.EmberEnergy / 3.5f, 0.2f, 1.f), RadiusCm * 0.35f), Heart + UpZ * 20.0, UpZ, Look.Ember);
		if (Look.Sparks > 0.f)
		{
			Sim.Burst(Cfg.Bursts.Sparks, Emit(30.f * Look.Sparks), Heart + UpZ * 20.0, UpZ + F * 0.4, Look.Flash);
		}
		Flare(Sim, Cfg, Heart + UpZ * 40.0, Look.Flash, R * 0.35f * 2.f);
		Light(Sim, Heart + UpZ * 80.0, Look.Light, Look.LightEnergy, FMath::Max(RadiusCm * 0.6f, 50.f) * Cfg.Boss.LightRangeShare + 200.f, 0.03f + Cfg.Boss.LightS, 0.03f);
	}

	void BossRect(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Matter, const FVector& Start, const FVector& Dir, float LengthCm, float WidthCm)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FBSVfxSignature Look = StruckLook(Matter);
		const FVector F = Flat(Dir);
		const FVector Side = Yaw(F, 90.f);
		Sim.FloorZ = static_cast<float>(Start.Z);
		const int32 N = FMath::Max(FMath::CeilToInt(LengthCm / CmPerM / Cfg.Boss.RectStepM), 2);
		for (int32 S = -1; S <= 1; S += 2)
		{
			const FVector Out = Side * static_cast<float>(S);
			for (int32 I = 0; I < N; ++I)
			{
				const FVector At = Start + F * (LengthCm * (static_cast<float>(I) + 0.5f) / static_cast<float>(N)) + Out * (WidthCm * 0.5f);
				Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 1.4f, 0.5f, 0.8f, 0.6f), At + UpZ * 15.0, Out + UpZ * 0.35, Look.Dust);
			}
			const int32 Along = FMath::Clamp(FMath::CeilToInt(LengthCm / 70.f), 3, 14);
			for (int32 I = 0; I < Along; ++I)
			{
				const FVector At = Start + F * (LengthCm * (static_cast<float>(I) + 0.5f) / static_cast<float>(Along)) + Out * (WidthCm * 0.5f - 18.f);
				Slab(Sim, Look, At, Out, FMath::Min(34.f + WidthCm * 0.15f, 85.f), I * 2 + S);
			}
		}
		const int32 Across = FMath::Clamp(FMath::CeilToInt(WidthCm / 70.f), 3, 8);
		for (int32 I = 0; I < Across; ++I)
		{
			const float K = (static_cast<float>(I) + 0.5f) / static_cast<float>(Across) - 0.5f;
			Slab(Sim, Look, Start + F * (LengthCm - 18.f) + Side * (WidthCm * K), F, FMath::Min(24.f + WidthCm * 0.1f, 60.f) * FMath::Lerp(0.8f, 1.3f, Hash(I, 44)), I + 60);
		}
		// Le couloir est labouré sur toute sa longueur : fentes, dalles basses déversées et poussière qui file vers le bout
		const int32 Ploughs = FMath::Clamp(FMath::RoundToInt(LengthCm / 170.f), 2, 7);
		for (int32 I = 0; I < Ploughs; ++I)
		{
			const float K = (static_cast<float>(I) + 0.5f) / static_cast<float>(Ploughs);
			const FVector At = Start + F * (LengthCm * K) + Side * (WidthCm * 0.22f * (Hash(I, 48) * 2.f - 1.f));
			if (I % 2 == 0) { Crack(Sim, Cfg, Look, At, FMath::Min(WidthCm * 0.42f, 160.f), I + 11); }
			Slab(Sim, Look, At + Side * (WidthCm * 0.16f * (I % 2 == 0 ? 1.f : -1.f)), F + Side * (I % 2 == 0 ? 0.5 : -0.5), FMath::Min(20.f + WidthCm * 0.12f, 62.f) * (0.55f + 0.5f * K), I + 90);
			Sim.Burst(Cfg.Bursts.Smoke, Emit(5.f, 1.9f, 0.95f, 1.f, 0.9f, WidthCm * 0.3f, 0.05f * K), At + UpZ * 14.0, F + UpZ * 0.15, Look.Dust);
			Sim.Burst(Bits(Cfg, Look), Emit(4.f, 1.f, FMath::Lerp(0.7f, 1.9f, Hash(I, 49)), 1.f, 1.f, WidthCm * 0.2f, 0.05f * K), At + UpZ * 12.0, F * 0.5 + UpZ, Look.DebrisColor);
		}
		// Tout le rectangle rougeoie au coup ; ses quatre bords cassent net, plus hauts que l'intérieur
		const int32 Rows = FMath::Clamp(FMath::RoundToInt(LengthCm / 85.f), 3, 12);
		const int32 Cols = FMath::Clamp(FMath::RoundToInt(WidthCm / 85.f), 2, 5);
		for (int32 I = 0; I < Rows * Cols; ++I)
		{
			const float U = (static_cast<float>(I / Cols) + 0.5f) / static_cast<float>(Rows);
			const float W = (static_cast<float>(I % Cols) + 0.5f) / static_cast<float>(Cols) - 0.5f;
			if (Cols > 2 && I % Cols != 0 && I % Cols != Cols - 1 && Hash(I, 116) < 0.35f) { continue; }
			HotSpot(Sim, Look, Start + F * (LengthCm * U + 24.f * (Hash(I, 117) - 0.5f)) + Side * (WidthCm * 0.94f * W), Side * (W > 0.f ? 0.6 : -0.6), 72.f, I + 9);
		}
		Heave(Sim, Cfg, Look, Start + F * (LengthCm * 0.7f), FMath::Min(LengthCm, WidthCm * 1.5f) * 0.5f);
		const FVector Front = Start + F * LengthCm;
		const FVector Mid = Start + F * (LengthCm * 0.5f);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(8.f, 1.2f, 0.8f, 0.8f, 1.f, WidthCm * 0.4f), Front + UpZ * 15.0, F + UpZ * 0.5, Look.Flash);
		Sim.Burst(Bits(Cfg, Look), Emit(14.f, 1.f, 1.3f, 1.f, 1.f, FMath::Min(WidthCm, LengthCm) * 0.4f), Mid + UpZ * 15.0, UpZ, Look.DebrisColor);
		Flare(Sim, Cfg, Front + UpZ * 40.0, Look.Flash, WidthCm / CmPerM * 0.7f);
		Light(Sim, Mid + UpZ * 100.0, Look.Light, Look.LightEnergy, FMath::Max(WidthCm, LengthCm * 0.5f) * Cfg.Boss.LightRangeShare + 200.f, 0.03f + Cfg.Boss.LightS, 0.03f);
	}

	void WallCrash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Matter, const FVector& Point, const FVector& Normal, float FloorZ)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FBSVfxSignature Look = StruckLook(Matter);
		const FBSVfxSheet& W = Cfg.WallCrash;
		const FVector Out = Flat(Normal);
		const float H = Cfg.Boss.WallHeightM * CmPerM;
		const FLinearColor Chunk = W.Color(TEXT("chunk_color"));
		Sim.FloorZ = FloorZ;
		const FVector Foot(Point.X, Point.Y, static_cast<double>(FloorZ));
		for (const float Z : {60.f, H * 0.5f, H})
		{
			const FVector At = Foot + UpZ * Z + Out * 12.0;
			Sim.Burst(Cfg.Bursts.Rock, Emit(W.N(TEXT("chunks")), 1.1f, 1.4f), At, Out + UpZ * 0.35, Chunk);
			Sim.Burst(Cfg.Bursts.Smoke, Emit(W.N(TEXT("smoke")), 1.2f, 1.2f, 1.6f, 0.85f, 40.f), At, Out * 0.7 + UpZ * 0.2, Look.Dust);
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(W.N(TEXT("sparks")), 1.2f), Foot + UpZ * (H * 0.6f) + Out * 15.0, Out + UpZ * 0.3, Look.Flash);
		Flare(Sim, Cfg, Foot + UpZ * (H * 0.5f) + Out * 30.0, Look.Flash, 2.4f);
		// Le mur cède : cœur chaud à l'impact, gros blocs au pied et nappe de poussière chassée vers l'arène
		for (int32 I = 0; I < 6; ++I)
		{
			HotSpot(Sim, Look, Foot + Yaw(Out, 90.f) * static_cast<double>(55.f * (static_cast<float>(I) - 2.5f)) + Out * 25.0 + UpZ * static_cast<double>(H * 0.45f * Hash(I, 118)), Out, 90.f, I + 31);
		}
		Heave(Sim, Cfg, Look, Foot + Out * 90.0, 330.f);
		Light(Sim, Foot + UpZ * (H * 0.5f) + Out * 120.0, Look.Light, Look.LightEnergy, W.N(TEXT("light_radius")) * CmPerM * Cfg.Boss.LightRangeShare + 200.f, 0.03f + Cfg.Boss.LightS, 0.03f);
	}

	FBSVfxWave MakeWave(const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, int32 Id, const FVector& Center, float R0Cm, float R1Cm, float DurS, float WidthCm, float CrestCm)
	{
		FBSVfxWave W;
		W.Id = Id;
		W.Center = Center;
		W.R0 = R0Cm;
		W.R1 = R1Cm;
		W.Dur = FMath::Max(DurS, 0.01f);
		W.WidthCm = WidthCm;
		W.CrestCm = CrestCm;
		W.Look = StruckLook(Look);
		W.FadeOutS = Cfg.Boss.WaveFadeOutS;
		// Godot tient « amount » particules vivantes : débit = quantité / durée de vie moyenne
		W.DebrisPerS = Cfg.Boss.WaveDebris / 0.62f;
		W.DustPerS = Cfg.Boss.WaveDust * 2.f / 0.95f;
		W.SparksPerS = Look.Sparks > 0.f ? FMath::Max(Look.Sparks * 40.f, 4.f) / 0.32f : 0.f;
		return W;
	}

	void RamStart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Matter, const FVector& Feet, const FVector& Dir, float BodyCm)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FBSVfxSignature Look = StruckLook(Matter);
		const FBSVfxSheet& R = Cfg.RamStart;
		const FVector F = Flat(Dir);
		const FVector Side = Yaw(F, 90.f);
		const FVector Back = Feet - F * (BodyCm * 0.7f);
		Sim.FloorZ = static_cast<float>(Feet.Z);
		for (int32 S = -1; S <= 1; S += 2)
		{
			const FVector At = Back + Side * (BodyCm * 0.45f * static_cast<float>(S)) + UpZ * 30.0;
			// Le sol part en arrière dès la première image : deux gerbes de pierre et une bouffée déjà large
			for (int32 I = 0; I < 3; ++I)
			{
				Slab(Sim, Look, At - UpZ * 30.0 - F * (BodyCm * (0.15f + 0.4f * static_cast<float>(I))), (Side * (0.5 * static_cast<double>(S)) - F).GetSafeNormal(), BodyCm * FMath::Lerp(0.34f, 0.2f, 0.5f * static_cast<float>(I)), I * 2 + S + 70);
			}
			Sim.Burst(Cfg.Bursts.Smoke, Emit(3.f, 0.5f, 1.8f, 0.7f, 0.7f, BodyCm * 0.3f), At - F * 20.0, UpZ * 0.2 - F, Look.Dust);
			Sim.Burst(Cfg.Bursts.Smoke, Emit(R.N(TEXT("smoke")), 1.8f, 1.f, 1.1f), At, UpZ * 0.5 - F, Look.Dust);
			Sim.Burst(Cfg.Bursts.Rock, Emit(R.N(TEXT("rock")) * 0.5f), At, UpZ * 0.8 - F, Look.DebrisColor);
			Sim.Burst(Cfg.Bursts.Sparks, Emit(R.N(TEXT("sparks")) * 0.5f), At, UpZ * 0.3 - F, Look.Flash);
		}
		Rubble(Sim, Cfg, Look, Back, BodyCm * 1.6f, 1.35f);
		// Le mur d'air qu'il laisse derrière lui : quatre bouffées en file, de plus en plus larges, et l'appui qui rougeoie
		for (int32 I = 0; I < 4; ++I)
		{
			const float K = static_cast<float>(I);
			Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 0.7f, 1.6f + 0.5f * K, 1.1f, 0.75f, BodyCm * 0.35f, 0.05f * K), Back - F * static_cast<double>(BodyCm * 0.55f * K) + UpZ * static_cast<double>(25.f + 18.f * K), UpZ * 0.35 - F, Look.Dust);
		}
		for (int32 I = 0; I < 5; ++I)
		{
			HotSpot(Sim, Look, Back - F * static_cast<double>(BodyCm * 0.3f * static_cast<float>(I)) + Side * static_cast<double>(BodyCm * 0.5f * (Hash(I, 119) - 0.5f)), F * -1.0, BodyCm * FMath::Lerp(0.6f, 0.35f, static_cast<float>(I) / 4.f), I + 47);
		}
		Heave(Sim, Cfg, Look, Back, BodyCm * 1.4f);
		Flare(Sim, Cfg, Back + UpZ * 40.0, Look.Flash, 1.3f);
		Light(Sim, Back + UpZ * 60.0, Look.Ember, 2.6f, BodyCm * 4.f, 0.22f);
	}

	void FurnaceLane(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, int32 Id, const FVector& Feet, const FVector& Dir, float StartCm,
		float LengthCm, float WidthCm, float FlowS)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FVector F = Flat(Dir);
		FBSVfxZone Z;
		Z.Id = Id;
		Z.Tier = EBSVfxTier::Ambient;
		Z.Kind = Cfg.Fire;
		Z.Kind.Color = Look.Ember;
		// La coulée éclaire ses bords, pas toute l'arène : au-delà le sol garde sa couleur et les zones restent lisibles
		Z.Kind.LightEnergy *= 0.45f;
		Z.Kind.LightRangeMult *= 0.6f;
		for (FBSVfxZoneLayer& Layer : Z.Kind.Layers)
		{
			// De la fonte, pas un brasier : elle court au ras du sol
			if (Layer.Mode == TEXT("flame")) { Layer.Tall *= 0.34f; Layer.PerM2 *= 2.1f; }
		}
		Z.At = Feet + F * StartCm;
		Z.Dir = F;
		Z.A = LengthCm;
		Z.B = WidthCm;
		Z.FlowS = FlowS;
		Sim.FloorZ = static_cast<float>(Feet.Z);
		Sim.StartZone(Z);
		// Fonte du boss, à ses couleurs (jamais celles de Sévère) : une nappe basse qui avance d'un bloc, sa croûte sombre qui
		// se fend derrière, et une tête haute qui annonce le bout du couloir
		FBSVfxRamp Melt;
		Melt.Core = Look.Flash;
		Melt.Body = Look.Ember;
		Melt.Deep = Mix(Look.Ember, FLinearColor(0.f, 0.f, 0.f), 0.75f);
		Melt.Dust = Look.Dust;
		const FVector Side = Yaw(F, 90.f);
		const int32 N = FMath::Clamp(FMath::RoundToInt(LengthCm / 90.f), 4, 18);
		for (int32 I = 0; I < N; ++I)
		{
			const float K = (static_cast<float>(I) + 0.5f) / static_cast<float>(N);
			const FVector At = Z.At + F * (LengthCm * K);
			// Hauteurs, largeurs et retards inégaux : une coulée qui bouillonne, pas une rangée de bougies
			const float Wild = Hash(I, 82);
			Tongue(Sim, Melt, At + Side * (WidthCm * 0.7f * (Hash(I, 81) - 0.5f)), Wild > 0.72f ? FMath::Lerp(1.f, 1.7f, Hash(I, 83)) : FMath::Lerp(0.22f, 0.6f, Wild), WidthCm / CmPerM * FMath::Lerp(0.28f, 0.55f, Hash(I, 84)),
				FMath::Lerp(0.34f, 0.72f, Hash(I, 85)), 1.5f, F * FMath::Lerp(0.3f, 1.f, Wild) + Side * (0.5f * (Hash(I, 86) - 0.5f)), FlowS * K + 0.09f * Hash(I, 87));
			Sim.Burst(Cfg.Bursts.Rock, Emit(2.f, 0.22f, 1.7f, 1.3f, 1.f, WidthCm * 0.42f, FlowS * K + 0.1f), At + UpZ * 6.0, UpZ, FLinearColor(0.035f, 0.028f, 0.026f));
			if (I % 3 != 0) { continue; }
			Sim.Burst(Cfg.Bursts.Sparks, Emit(5.f, 0.8f, 1.f, 1.f, 1.f, WidthCm * 0.3f, FlowS * K), At + UpZ * 15.0, F * 0.4 + UpZ, Look.Flash);
		}
	}

	// --- Ennemis ----------------------------------------------------------------------------------------------------

	void PetardExplosion(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float FloorZ, float RadiusCm)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FBSVfxSheet& P = Cfg.Petard;
		const float K = FMath::Clamp(RadiusCm / CmPerM / FMath::Max(P.N(TEXT("ref_radius"), 3.f), 0.1f), P.N(TEXT("scale.0"), 0.4f), P.N(TEXT("scale.1"), 2.5f));
		FBSVfxRamp Ramp;
		Ramp.Core = P.Color(TEXT("core"));
		Ramp.Body = Cfg.Fire.Color; // feedback.json > colorblind > base > fire, adapté au daltonisme
		Ramp.Deep = P.Color(TEXT("deep"));
		const FVector Ground(At.X, At.Y, static_cast<double>(FloorZ));
		Sim.FloorZ = FloorZ;
		Flare(Sim, Cfg, At, Ramp.Core, P.N(TEXT("flare")) * K);
		// Boule de feu : langues grasses qui partent dans tous les sens, penchées vers l'extérieur
		const int32 N = P.I(TEXT("billows"));
		const float Seed = 137.f * Hash(FMath::RoundToInt(static_cast<float>(At.X + At.Y)), 5);
		for (int32 I = 0; I < N; ++I)
		{
			const float H0 = Hash(I + 3, 31 + FMath::RoundToInt(Seed));
			const FVector D = Yaw(FVector(1, 0, 0), Seed + 360.f * (static_cast<float>(I) + 0.6f * H0) / static_cast<float>(FMath::Max(N, 1)));
			const float Far = I % 3 == 0 ? 0.12f : FMath::Lerp(0.35f, 0.7f, H0);
			Tongue(Sim, Ramp, Ground + D * (RadiusCm * Far), P.N(TEXT("billow_height")) * K * FMath::Lerp(1.15f, 0.7f, Far), P.N(TEXT("billow_radius")) * K * FMath::Lerp(1.1f, 0.75f, Far),
				P.N(TEXT("billow_life")) * FMath::Lerp(0.8f, 1.15f, H0), 3.2f, D * (0.2f + 0.6f * Far), P.N(TEXT("stagger")) * Far);
		}
		// Masse de feu sous les langues : boules larges et basses qui se recouvrent, et trois gerbes hautes au cœur
		for (int32 I = 0; I < 14; ++I)
		{
			const float H1 = Hash(I + 40, 32 + FMath::RoundToInt(Seed));
			const FVector D = Yaw(FVector(1, 0, 0), Seed + 137.5f * static_cast<float>(I));
			const float Far = 0.8f * FMath::Sqrt((static_cast<float>(I) + 0.3f) / 14.f);
			const bool bTall = I < 3;
			Tongue(Sim, Ramp, Ground + D * (RadiusCm * Far), K * (bTall ? FMath::Lerp(1.9f, 2.6f, H1) : FMath::Lerp(0.6f, 1.f, H1)), K * (bTall ? 0.6f : FMath::Lerp(0.6f, 0.85f, H1)), FMath::Lerp(0.3f, 0.5f, H1), 2.f, D * 0.35, 0.05f * Far);
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(P.N(TEXT("sparks")), 1.1f * FMath::Sqrt(K), 1.2f), At, UpZ, Ramp.Core);
		Sim.Burst(Cfg.Bursts.Embers, Emit(P.N(TEXT("embers")), 1.6f, 1.2f, 1.f, 1.f, RadiusCm * 0.4f), At, UpZ, Ramp.Body);
		Sim.Burst(Cfg.Bursts.Scrap, Emit(P.N(TEXT("scrap")), 0.9f * FMath::Sqrt(K), 1.3f, 1.2f), At, UpZ, Cfg.Metal);
		// La fumée arrive après le feu et monte : elle ne cache pas l'explosion
		Sim.Burst(Cfg.Bursts.Smoke, Emit(P.N(TEXT("smoke")), 1.2f, 1.1f * K, 1.5f, 1.1f, RadiusCm * 0.45f, 0.1f), Ground + UpZ * 50.0, UpZ, P.Color(TEXT("smoke_color")));
		Light(Sim, At + UpZ * 60.0, Ramp.Body, P.N(TEXT("light_energy")), P.N(TEXT("light_range")) * K * CmPerM, P.N(TEXT("light_life")), 0.02f);
		FBSVfxCrater C;
		C.At = Ground;
		C.RadiusCm = RadiusCm * P.N(TEXT("scorch"));
		C.YawDeg = Seed;
		C.Life = Cfg.Boss.CraterLife * 0.5f;
		C.Alpha = Cfg.Boss.CraterAlpha * 0.8f;
		C.Color = P.Color(TEXT("smoke_color"));
		C.Heat = 0.5f;
		Sim.Add(C);
	}

	void CorpseFall(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float Power, float BodyScale, bool bLast)
	{
		const FBSVfxCorpseLook& Look = Cfg.Corpse;
		const float Half = BodyScale * 0.5f;
		Sim.FloorZ = static_cast<float>(Feet.Z);
		if (!bLast || Power > 0.f)
		{
			Sim.Burst(Cfg.Bursts.Smoke, Emit(14.f, 1.8f * Power, 1.25f * Half, 1.5f, 1.15f, 130.f * Half), Feet + UpZ * 40.0, UpZ, Look.Dust);
			Sim.Burst(Cfg.Bursts.Debris, Emit(22.f, 1.3f * Power, 1.8f, 1.1f, 1.f, 110.f * Half), Feet + UpZ * 30.0, UpZ, Mix(Look.Dust, FLinearColor(0.f, 0.f, 0.f), 0.3f));
		}
		if (!bLast)
		{
			// Chaque choc chasse déjà la poussière de sous lui, de tous côtés : le poids se voit à l'image même de l'impact
			constexpr int32 Jets = 12;
			const float Out = Look.WaveM * BodyScale * CmPerM * 0.5f;
			for (int32 I = 0; I < Jets; ++I)
			{
				const FVector D = Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + 0.8f * Hash(I, 137)) / static_cast<float>(Jets));
				const float Far = FMath::Lerp(0.35f, 0.8f, Hash(I, 138));
				Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 2.6f * Power, 1.1f * Half, 1.2f, 1.1f, 20.f, 0.02f), Feet + D * static_cast<double>(Out * Far) + UpZ * 20.0, D + UpZ * 0.2, Mix(Look.Dust, FLinearColor(1.f, 1.f, 1.f), 0.12f));
			}
			return;
		}
		// La poussière court au ras du sol : des paquets inégaux, chacun plus loin et plus tard, jamais un anneau fermé
		constexpr int32 Trails = 23;
		constexpr int32 Steps = 7;
		const float ReachCm = Look.WaveM * BodyScale * CmPerM;
		const int32 Seed = FMath::RoundToInt(static_cast<float>(Feet.X) * 0.37f + static_cast<float>(Feet.Y) * 0.71f);
		for (int32 I = 0; I < Trails; ++I)
		{
			const float Far = FMath::Lerp(0.62f, 1.f, Hash(Seed + I, 131));
			const float Turn = 360.f * (static_cast<float>(I) + 0.8f * Hash(Seed + I, 132)) / static_cast<float>(Trails);
			for (int32 J = 0; J < Steps; ++J)
			{
				// Les bouffées se recouvrent d'un bout à l'autre du trajet : une poussée continue, pas des taches
				const float K = (static_cast<float>(J) + 0.4f + 0.6f * Hash(Seed + I * Steps + J, 134)) / static_cast<float>(Steps);
				const FVector D = Yaw(FVector(1, 0, 0), Turn + 14.f * (Hash(Seed + I * Steps + J, 133) - 0.5f));
				const FVector At = Feet + D * static_cast<double>(ReachCm * Far * K) + UpZ * 18.0;
				// Elle s'élargit et s'éclaircit en s'éloignant
				Sim.Burst(Cfg.Bursts.Smoke, Emit(1.f, 1.9f, FMath::Lerp(0.8f, 1.45f, K), 1.35f, FMath::Lerp(1.1f, 0.75f, K), 0.f, Look.WaveS * K * Far), At, D + UpZ * 0.25, Look.Dust);
			}
			Sim.Burst(Cfg.Bursts.Debris, Emit(1.f, 0.6f, 0.8f, 0.9f, 1.f, 0.f, Look.WaveS * 0.4f * Far), Feet + Yaw(FVector(1, 0, 0), Turn) * static_cast<double>(ReachCm * Far * 0.45f) + UpZ * 8.0,
				Yaw(FVector(1, 0, 0), Turn) + UpZ, Mix(Look.Dust, FLinearColor(0.f, 0.f, 0.f), 0.5f));
		}
	}

	void CorpseReward(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float BodyScale)
	{
		const float Half = BodyScale * 0.5f;
		const FLinearColor& Gold = Cfg.Corpse.Reward;
		Sim.FloorZ = static_cast<float>(Feet.Z);
		Flare(Sim, Cfg, Feet + UpZ * static_cast<double>(150.f * Half), Gold, 4.f * Half, 0.8f);
		Sim.Burst(Cfg.Bursts.Embers, Emit(84.f, 4.2f, 1.9f, 2.6f, 1.f, 130.f * Half), Feet + UpZ * 100.0, UpZ, Gold);
		// Quelques traits d'or montent plus haut que les braises : la récompense se voit par-dessus la poussière
		Sim.Burst(Cfg.Bursts.Sparks, Emit(46.f, 1.25f, 1.9f, 2.4f, 1.f, 60.f * Half), Feet + UpZ * 100.0, UpZ, Gold);
		Light(Sim, Feet + UpZ * static_cast<double>(150.f * Half), Gold, 4.f, 900.f, 1.1f, 0.05f);
	}

	void TankSlam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float ReachCm, float HalfAngleDeg)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FBSVfxKeepIn Keep(Sim, Feet, Dir, ReachCm, HalfAngleDeg);
		Sim.NoteFoeBlow(Feet + Flat(Dir) * static_cast<double>(ReachCm * 0.5f), ReachCm * 0.6f);
		const FBSVfxSheet& T = Cfg.TankSlam;
		const FBSVfxSignature* Look = Cfg.SignatureNamed(T.S(TEXT("signature")));
		// Même teinte que la signature, mais des pierres au lieu d'un mur de fumée : le secteur reste lisible derrière le héros
		FBSVfxSignature Iron = Look != nullptr ? *Look : Cfg.SignatureOf(FString());
		Iron.Debris = TEXT("debris");
		Iron.HeightMult = FMath::Max(Iron.HeightMult, 1.f);
		Iron.Haze = 0.4f; // le torse du Tank reste visible au-dessus de son propre coup
		Iron.Ember = T.Color(TEXT("light_color")); // corps à corps : le sol rougeoie, il ne brûle pas
		BossSector(Sim, Cfg, Iron, Feet, Dir, ReachCm, HalfAngleDeg * 2.f);
		const FVector Hit = Feet + Flat(Dir) * (ReachCm * 0.6f) + UpZ * 10.0;
		Sim.Burst(Cfg.Bursts.Rock, Emit(T.N(TEXT("rock"))), Hit, UpZ + Flat(Dir) * 0.4, Cfg.Stone);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(T.N(TEXT("sparks")), 0.8f), Hit, UpZ, T.Color(TEXT("spark_color")));
		Rubble(Sim, Cfg, Iron, Feet + Flat(Dir) * (ReachCm * 0.55f), ReachCm * 0.42f, 0.5f);
		// Les deux côtés du coup, ouverts au rouge : même sous la mêlée on voit d'où il vient et jusqu'où il va
		FBSVfxRamp Cut;
		Cut.Core = Mix(T.Color(TEXT("light_color")), T.Color(TEXT("spark_color")), 0.08f);
		Cut.Body = T.Color(TEXT("light_color"));
		Cut.Deep = Mix(Cut.Body, FLinearColor(0.f, 0.f, 0.f), 0.5f);
		const float CutM = T.N(TEXT("side_width"));
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			// Rentré d'une demi-largeur : le trait finit au bord exact, jamais au-delà
			const FVector Along = Yaw(Flat(Dir), HalfAngleDeg * static_cast<float>(Side));
			const FVector In = Yaw(Along, -90.f * static_cast<float>(Side)) * static_cast<double>(CutM * CmPerM * 0.5f);
			Spear(Sim, Cut, Feet + Along * static_cast<double>(ReachCm * 0.22f) + In + UpZ * 46.0, Along, ReachCm * 0.76f, CutM, T.N(TEXT("side_life")), T.N(TEXT("side_energy")), 0.12f);
		}
		// Le poids : un éclat rouge de corps à corps et une bouffée au ras des dalles
		Flare(Sim, Cfg, Hit + UpZ * 35.0, T.Color(TEXT("light_color")), T.N(TEXT("flare")));
		Sim.Burst(Cfg.Bursts.Smoke, Emit(T.N(TEXT("dust")), 0.9f, 0.22f, 0.45f, 0.35f, ReachCm * 0.3f), Hit, Flat(Dir) + UpZ * 0.1, Iron.Dust);
		Light(Sim, Hit + UpZ * 70.0, T.Color(TEXT("light_color")), T.N(TEXT("light_energy")), ReachCm * 1.05f, 0.15f); // la lueur reste dans le secteur
	}

	void OrbFlight(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& At, const FVector& Dir, bool bReflected, float MovedCm, float& DripCm)
	{
		const FBSVfxSheet& O = Cfg.OrbSheet;
		const FBSVfxRamp& Ramp = bReflected ? Cfg.Orb.Reflected : Cfg.Orb.Enemy;
		Sim.FeedTrail(Key, At, O.N(TEXT("trail_radius")) * CmPerM * (bReflected ? 1.7f : 1.4f), O.N(TEXT("trail_life")) * 1.7f, bReflected ? 2.6f : 2.1f, Ramp);
		DripCm += MovedCm;
		const float Every = FMath::Max(O.N(TEXT("drip_every_m")) * CmPerM, 10.f);
		if (DripCm >= Every)
		{
			DripCm = Wrap(DripCm, Every);
			Sim.Burst(Cfg.Bursts.Embers, Emit(1.f, 0.4f, 0.9f, 0.6f), At, FVector(0, 0, -0.4) - Dir, Ramp.Body);
		}
	}

	void OrbPop(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, bool bReflected, bool bHit)
	{
		const FBSVfxFoeStones Foe(Sim, !bReflected);
		const FBSVfxSheet& O = Cfg.OrbSheet;
		const FBSVfxRamp& Ramp = bReflected ? Cfg.Orb.Reflected : Cfg.Orb.Enemy;
		const float K = bHit ? O.N(TEXT("hit_mult")) : 1.f;
		Flare(Sim, Cfg, At, Ramp.Core, O.N(TEXT("pop_flare")) * K);
		// Les gouttes rebondissent vers l'arrière : on voit d'où venait le tir
		Sim.Burst(Cfg.Bursts.Sparks, Emit(O.N(TEXT("pop_drops")) * K, 0.55f, 1.3f), At, UpZ * 0.6 - Dir, Ramp.Body);
		Sim.Burst(Cfg.Bursts.Embers, Emit(O.N(TEXT("pop_drops")) * 0.5f * K, 1.2f, 1.1f, 0.7f), At, UpZ, Ramp.Core);
		Light(Sim, At, Ramp.Body, O.N(TEXT("pop_light")) * K, 350.f, 0.16f);
	}

	void OrbReflect(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir)
	{
		const FBSVfxSheet& O = Cfg.OrbSheet;
		const FBSVfxRamp& Ramp = Cfg.Orb.Reflected;
		Flare(Sim, Cfg, At, Ramp.Core, O.N(TEXT("reflect_flare")));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(O.N(TEXT("reflect_sparks")), 1.1f), At, Dir, Ramp.Body);
		Light(Sim, At, Ramp.Body, 1.6f, 400.f, 0.16f);
	}

	// --- Fantassin --------------------------------------------------------------------------------------------------

	void FantassinDash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float DistanceCm)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector F = Flat(Dir);
		Sim.FloorZ = static_cast<float>(Feet.Z);
		if (S.N(TEXT("dash_aaa.spear")) > 0.f) // coupée par Juan David le 2026-12-14 (« kitsch ») ; le réglage reste
		{
			Spear(Sim, R, Feet + UpZ * (S.N(TEXT("dash_aaa.height")) * CmPerM) - F * 30.0, F, DistanceCm + S.N(TEXT("dash_aaa.overshoot")) * CmPerM,
				S.N(TEXT("dash_aaa.width")), S.N(TEXT("dash_aaa.life_s")), S.N(TEXT("dash_aaa.energy")), S.N(TEXT("dash_aaa.sweep_part")));
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("dash_aaa.sparks")), 0.8f), Feet + UpZ * 25.0, UpZ * 0.5 - F, Mix(R.Body, R.Core, 0.4f));
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("dash_aaa.smoke")), 1.f, 0.7f), Feet + UpZ * 20.0, UpZ * 0.4 - F, S.Color(TEXT("dust.smoke_tint")));
		for (int32 I = 0; I < 4; ++I)
		{
			// Braises semées sur la course, à mesure qu'il passe
			const float K = (static_cast<float>(I) + 0.5f) / 4.f;
			Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("dash_aaa.embers")) * 0.5f, 1.f, 1.f, 1.f, 1.f, 25.f, 0.12f * K), Feet + UpZ * 80.0 + F * (DistanceCm * K), UpZ - F * 0.5, R.Body);
			// Chaque appui arrache la poussière du sol : la course a du poids, sans trait de lumière
			Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 1.3f, 0.55f - 0.2f * K, 0.7f, 0.8f, 16.f, 0.12f * K), Feet + UpZ * 14.0 + F * (DistanceCm * K), UpZ * 0.35 - F, S.Color(TEXT("dust.smoke_tint")));
			Sim.Burst(Cfg.Bursts.Debris, Emit(2.f, 0.7f, 0.5f, 0.7f, 1.f, 12.f, 0.12f * K), Feet + UpZ * 8.0 + F * (DistanceCm * K), UpZ * 0.8 - F, Cfg.Stone);
		}
		Light(Sim, Feet + UpZ * 90.0 + F * (DistanceCm * 0.4f), R.Body, 1.2f, 350.f, 0.18f);
	}

	void FantassinThrust(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float LengthCm, float Charge, float Presence)
	{
		// Presence < 1 : le geste est une taille portée en courant, la lance n'est plus que son sillage et le héros reste visible
		const float Grow = (1.f + 0.4f * FMath::Clamp(Charge, 0.f, 1.f)) * Presence; // « grossit de 40 % à pleine charge »
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector F = Flat(Dir);
		const FVector A = Feet + UpZ * 128.0 + F * 50.0 + Yaw(F, 90.f) * 42.0; // côté lame : le corps ne cache pas la lance
		const float NearCm = Presence < 1.f ? 420.f : 0.f;
		Sim.FloorZ = static_cast<float>(Feet.Z);
		Spear(Sim, R, A, F, LengthCm + 60.f, S.N(TEXT("thrust_aaa.width")) * Grow, S.N(TEXT("thrust_aaa.life_s")), S.N(TEXT("thrust_aaa.energy")) * Presence, S.N(TEXT("thrust_aaa.sweep_part")), 0.f, NearCm);
		for (int32 J = -1; J <= 1; J += 2)
		{
			// Sillages évasés de part et d'autre du héros : la percée se lit de dos
			Spear(Sim, R, Feet + UpZ * (J > 0 ? 95.0 : 75.0) + Yaw(F, 90.f * static_cast<float>(J)) * 48.0, Yaw(F, 9.f * static_cast<float>(J)), LengthCm * 0.8f,
				S.N(TEXT("thrust_aaa.width")) * Grow * 0.4f, S.N(TEXT("thrust_aaa.life_s")), S.N(TEXT("thrust_aaa.energy")) * 0.55f * Presence, S.N(TEXT("thrust_aaa.sweep_part")), 0.02f, NearCm);
		}
		for (int32 J = 0; J < 3; ++J)
		{
			const float K = static_cast<float>(J + 1) / 3.f;
			// Les étincelles naissent quand la pointe passe, pas toutes au départ
			const float Delay = S.N(TEXT("thrust_aaa.life_s")) * S.N(TEXT("thrust_aaa.sweep_part")) * K;
			Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("thrust_aaa.sparks")) * Grow / 3.f, 1.2f, 1.f, 1.f, 1.f, 0.f, Delay), A + F * (LengthCm * K), F + UpZ * 0.5, Mix(R.Core, R.Body, 0.3f));
		}
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("thrust_aaa.embers"))), A + F * (LengthCm * 0.5f), UpZ, R.Body);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(3.f, 1.f, 0.6f, 0.8f, 0.8f, 40.f), Feet + UpZ * 15.0, UpZ * 0.5 - F, S.Color(TEXT("dust.tint")));
		Light(Sim, Feet + F * (LengthCm * 0.5f) + UpZ * 100.0, R.Body, 2.5f * Grow, FMath::Max(LengthCm, 300.f), 0.2f);
		if (Charge > 0.f)
		{
			// Les deux lames de la charge partent avec la pointe et s'ouvrent en croix, face à la course
			for (int32 I = Presence < 1.f ? 2 : 0; I < 4; ++I)
			{
				const float Far = I < 2 ? 0.3f : (Presence < 1.f ? 1.15f : 0.85f); // deux croix sur la course, la seconde plus grande
				FBSVfxBlade B = Sabre(R, A + F * (LengthCm * Far), (F + UpZ * 0.25).GetSafeNormal(), PI * (0.25f + 0.5f * static_cast<float>(I % 2)),
					110.f * (0.4f + 0.6f * Charge) * (Presence < 1.f ? 0.65f : 0.6f + Far), 28.f, 10.f, 2.4f);
				B.Energy *= Presence;
				B.NearCm = NearCm;
				B.DelayS = 0.09f * Far + (Presence < 1.f ? 0.04f : 0.f);
				B.Life = 0.26f;
				B.Sweep = 0.3f;
				B.Side = I % 2 == 0 ? 1.f : -1.f;
				Sim.Add(B);
			}
			// Le sol se soulève derrière lui : un coup chargé part d'un appui, pas d'une glissade
			if (Presence >= 1.f) { Flare(Sim, Cfg, A + F * 60.0, R.Core, 1.f + Charge); } // sinon l'étoile couvrirait son buste
			Sim.Burst(Cfg.Bursts.Debris, Emit(4.f + 6.f * Charge, 0.8f), Feet + UpZ * 10.0, UpZ - F * 0.8, Cfg.Stone);
		}
	}

	void FantassinFinisher(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float ReachCm, bool bSlam, bool bShaped)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector F = Flat(Dir);
		// bSlam : la lame s'abat au sol devant lui ; l'éventail naît à sa pointe, bas, et laisse voir sa tête
		const FVector Hit = Feet + F * (ReachCm * (bSlam ? 0.9f : 0.75f));
		Sim.FloorZ = static_cast<float>(Feet.Z);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("finisher.dust")), 1.f, S.N(TEXT("finisher.dust_size")) * 0.8f, 0.9f, 1.f, 70.f), Hit + UpZ * 15.0, UpZ + F * 0.3, S.Color(TEXT("dust.tint")));
		Sim.Burst(Cfg.Bursts.Debris, Emit(S.N(TEXT("finisher.debris"))), Hit + UpZ * 10.0, UpZ + F * 0.6, Cfg.Stone);
		Sim.Burst(Cfg.Bursts.Scrap, Emit(S.N(TEXT("finisher.scrap"))), Hit + UpZ * 10.0, UpZ + F * 0.6, Cfg.Metal);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("finisher.sparks")), 1.3f), Hit + UpZ * 20.0, F + UpZ * 0.9, Mix(R.Core, R.Body, 0.3f));
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("finisher.embers")), 1.4f), Hit + UpZ * 30.0, UpZ, R.Body);
		// L'entaille éclate en éventail au point d'impact, décalée côté lame et plus large que le corps du héros
		const FVector Cut = Hit + Yaw(F, 90.f) * 45.0;
		for (int32 I = 0; I < (bShaped ? 0 : 5); ++I) // une forme de transformation montre déjà son propre coup (Vfx/BSBuildForms)
		{
			const float K = static_cast<float>(I) - 2.f;
			const FVector D = Yaw(F, 38.f * K);
			Spear(Sim, R, Cut + D * 20.0 + UpZ * 15.0, (D + UpZ * ((bSlam ? 0.55 : 1.1) - 0.2 * FMath::Abs(K))).GetSafeNormal(), (bSlam ? 170.f : 230.f) - 22.f * FMath::Abs(K), 0.17f * Cfg.FantassinHeavy.Girth, 0.32f, 2.2f, 0.25f, 0.012f * FMath::Abs(K));
		}
		Light(Sim, Hit + UpZ * 40.0, R.Body, S.N(TEXT("finisher.light_energy")), 500.f, 0.18f);
		if (Cfg.FantassinHeavy.Body > 0.f && !bShaped) { FantassinBody(Sim, Cfg, Feet, F, ReachCm, !bSlam); }
	}

	void FantassinMoulinet(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float RadiusCm, bool bOneTurn)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		Sim.FloorZ = static_cast<float>(Feet.Z);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("moulinet.dust")), 1.f, 0.6f, 0.8f, 0.9f, RadiusCm * 0.6f), Feet + UpZ * 15.0, UpZ, S.Color(TEXT("dust.tint")));
		if (bOneTurn) { return; } // le corps ne fait qu'un tour : une seconde lame tournerait sans lui
		// Second tour, en retard et en sens inverse, au-dessus du premier (celui d'ABSCombatFx)
		FBSVfxBlade B = BladeFrom(S, TEXT("slash_aaa.spin"), Cfg.FantassinRamp, Feet + UpZ * (S.N(TEXT("moulinet.second_height")) * CmPerM), FVector(1, 0, 0), RadiusCm * 0.92f / CmPerM, 112.f); // ouvert côté œil : jamais un anneau
		B.Side = -1.f;
		B.TiltDeg = -S.N(TEXT("moulinet.tilt_deg")) * 1.6f;
		B.DelayS = S.N(TEXT("moulinet.second_delay_s"));
		B.NearCm = 280.f; // la part qui passe devant l'œil s'efface
		Sim.Add(B);
	}

	void FantassinPlungeDive(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		Spear(Sim, Cfg.FantassinRamp, Feet + UpZ * (S.N(TEXT("plunge_aaa.dive_from_up")) * CmPerM) + Flat(Dir) * (S.N(TEXT("plunge_aaa.dive_forward")) * CmPerM), FVector(0, 0, -1),
			S.N(TEXT("plunge_aaa.dive_length")) * CmPerM, S.N(TEXT("plunge_aaa.width")), S.N(TEXT("plunge_aaa.life_s")), S.N(TEXT("plunge_aaa.energy")), S.N(TEXT("plunge_aaa.sweep_part")));
	}

	void FantassinPlungeLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Tip, float RadiusCm)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		Sim.FloorZ = static_cast<float>(Feet.Z);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(6.f, 1.2f, 0.7f, 0.9f, 0.9f, RadiusCm * 0.6f), Tip + UpZ * 15.0, UpZ, S.Color(TEXT("dust.tint")));
		Sim.Burst(Cfg.Bursts.Debris, Emit(8.f), Tip + UpZ * 10.0, UpZ, Cfg.Stone);
		OutwardShards(Sim, R, Feet, RadiusCm, 10, 45.f, 95.f, 2.2f); // le rayon qui touche
		// La dalle éclate depuis la lame : pierres de plus en plus hautes vers le bord, qui relient le centre aux éclats du rayon
		for (int32 I = 0; I < 10; ++I)
		{
			const float Far = FMath::Lerp(0.22f, 0.84f, Hash(I, 86));
			const FVector D = Yaw(FVector(1, 0, 0), 36.f * (static_cast<float>(I) + 0.8f * Hash(I, 87)));
			FBSVfxSpike P;
			P.Base = Feet + D * static_cast<double>(RadiusCm * Far);
			P.Dir = (D * 0.9 + UpZ).GetSafeNormal();
			P.HeightCm = FMath::Lerp(18.f, 52.f, Far) * FMath::Lerp(0.7f, 1.2f, Hash(I, 88));
			P.WidthCm = P.HeightCm * 0.95f;
			P.Rise = 0.05f;
			P.Hold = 0.24f;
			P.Fall = 0.3f;
			P.DelayS = 0.05f * Far;
			P.bSolid = true;
			P.Color = Cfg.Stone;
			P.Seed = I;
			Sim.Add(P);
		}
		// L'énergie de la lame plantée remonte en geyser le long de l'acier
		Spear(Sim, R, Tip + UpZ * 5.0, UpZ, S.N(TEXT("plunge_aaa.geyser_height")) * CmPerM * 1.5f, S.N(TEXT("plunge_aaa.width")) * 1.1f, S.N(TEXT("plunge_aaa.life_s")), S.N(TEXT("plunge_aaa.energy")) * 1.6f,
			S.N(TEXT("plunge_aaa.sweep_part")));
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("plunge_aaa.embers")), 1.6f), Tip + UpZ * 40.0, UpZ, R.Body);
		Flare(Sim, Cfg, Tip + UpZ * 25.0, R.Core, S.N(TEXT("plunge_aaa.flare")));
	}

	void FantassinCharge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Guard, const FVector& Tip, float Ratio, bool bFull)
	{
		const FBSVfxSignal Signal(Sim);
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector Along = Tip - Guard;
		if (Ratio < 0.f)
		{
			// Bouton tenu, coup pas encore prêt : quelques étincelles à la garde disent que la lame se charge
			Sim.Burst(Cfg.Bursts.Sparks, Emit(2.f, 0.25f, 0.7f, 0.7f), Guard, UpZ, R.Body);
			return;
		}
		// Les étincelles partent du front de la charge, qui remonte la lame
		const float K = FMath::Clamp(Ratio, 0.f, 1.f);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(2.f + 4.f * K, 0.35f, 0.7f, 0.8f), Guard + Along * ChargeReach(K), UpZ, Mix(R.Body, R.Core, 0.3f));
		if (bFull)
		{
			// Charge pleine : un éclat net à la pointe, une fois. La lumière attend le coup (retour du 2026-12-08)
			Flare(Sim, Cfg, Tip, R.Core, 1.5f);
			Sim.Burst(Cfg.Bursts.Sparks, Emit(12.f, 0.6f), Tip, UpZ, R.Core);
			Spear(Sim, R, Guard, Along.GetSafeNormal(), 1.6f * static_cast<float>(Along.Size()), 0.16f, 0.3f, 2.4f);
		}
	}

	void FantassinChargeHeld(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Guard, const FVector& Tip, float Ratio, float TimeS)
	{
		const FBSVfxSignal Signal(Sim);
		const float K = FMath::Clamp(Ratio, 0.f, 1.f);
		const float Power = Ratio < 0.f ? 0.3f : 0.45f + 0.55f * K;
		FantassinSwordLit(Sim, Cfg, Guard, Guard + (Tip - Guard) * ChargeReach(K), Power, TimeS);
	}

	void FantassinChargeReady(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Guard, const FVector& Tip)
	{
		const FBSVfxSignal Signal(Sim);
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector Along = Tip - Guard;
		// Un trait net le long de la lame armée : relâcher maintenant porte l'Estoc
		Flare(Sim, Cfg, Guard, R.Body, 0.8f);
		Spear(Sim, R, Guard, Along.GetSafeNormal(), 1.3f * static_cast<float>(Along.Size()), 0.1f, 0.22f, 1.8f);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(6.f, 0.45f, 0.8f, 0.8f), Guard, Along.GetSafeNormal() + UpZ, R.Core);
	}

	void FantassinRising(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float ReachCm, bool bFinisher)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector F = Flat(Dir);
		const float K = bFinisher ? 1.25f : 1.f;
		Sim.FloorZ = static_cast<float>(Feet.Z);
		// Le croissant part bas côté lame, passe au-dessus et finit à gauche : ouvert vers la caméra, il se lit de dos
		const FVector Right = Yaw(F, 90.f);
		FBSVfxBlade B = BladeFrom(S, TEXT("slash_aaa.finisher"), R, Feet + UpZ * 95.0 + F * (ReachCm * 0.3f), F, ReachCm * 0.6f / CmPerM * K, 82.f);
		B.Dir = (UpZ * 0.75 + Right * 0.55 + F * 0.35).GetSafeNormal();
		const FVector Face = F * 0.9 - Right * 0.35; // vers où regarde le plan du croissant
		B.TiltDeg = RollOnto(B.Dir, (Face - B.Dir * FVector::DotProduct(Face, B.Dir)).GetSafeNormal());
		B.WidthCm *= 0.42f; // une lame, pas une faucille
		B.Energy *= 0.55f; // passe devant lui : la teinte se lit, pas un aplat blanc
		B.Side = 1.f;
		Sim.Add(B);
		// Le sillage de la lame monte avec lui
		Spear(Sim, R, Feet + F * 80.0 + UpZ * 30.0, (UpZ + F * 0.17).GetSafeNormal(), 270.f * K, 0.24f, 0.3f, 1.4f);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(14.f * K, 0.9f), Feet + F * 90.0 + UpZ * 60.0, UpZ + F * 0.2, Mix(R.Core, R.Body, 0.3f));
		Sim.Burst(Cfg.Bursts.Embers, Emit(10.f * K, 1.6f), Feet + F * 80.0 + UpZ * 120.0, UpZ, R.Body);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(4.f, 1.f, 0.6f, 0.8f, 0.8f, 50.f), Feet + UpZ * 12.0, UpZ * 0.3 - F, S.Color(TEXT("dust.tint")));
		Sim.Burst(Cfg.Bursts.Debris, Emit(5.f * K, 0.8f), Feet + F * 60.0 + UpZ * 8.0, UpZ + F * 0.3, Cfg.Stone);
		Light(Sim, Feet + F * 90.0 + UpZ * 140.0, R.Body, S.N(TEXT("slash_aaa.finisher.light_energy")) * K, 450.f, 0.18f);
	}

	void FantassinBladeThrow(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector F = Flat(Dir);
		// Le geste du lancer : une taille large et basse qui ouvre la route à la lame
		FBSVfxBlade B = BladeFrom(S, TEXT("slash_aaa.combo"), R, At - F * 20.0, F, S.N(TEXT("boomerang.throw_radius")), S.N(TEXT("boomerang.throw_half_deg")));
		B.WidthCm = S.N(TEXT("boomerang.width")) * CmPerM * 1.2f;
		B.ThickCm = S.N(TEXT("boomerang.thickness")) * CmPerM * 0.8f;
		B.Energy = S.N(TEXT("boomerang.energy"));
		B.TiltDeg = S.N(TEXT("boomerang.throw_tilt_deg"));
		Sim.Add(B);
		const FVector Out = At + F * (S.N(TEXT("boomerang.throw_radius")) * CmPerM);
		Flare(Sim, Cfg, Out, R.Core, S.N(TEXT("boomerang.throw_flare")));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(8.f, 1.f, 0.9f), Out, Dir, Mix(R.Core, R.Body, 0.4f));
		Spear(Sim, R, At + F * 40.0 + UpZ * 10.0, Dir, 300.f, 0.16f, 0.22f, 1.8f); // l'air fendu derrière elle
		Light(Sim, Out, R.Body, 1.6f, 350.f, 0.16f);
	}

	void FantassinSpinThrow(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, int32 Count, float RadiusCm)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector F = Flat(Dir);
		const int32 N = FMath::Max(Count, 1);
		const float Step = 360.f / static_cast<float>(N);
		for (int32 I = 0; I < N; ++I)
		{
			// Une taille courte par lame, à son cap et à sa hauteur : des départs séparés, jamais un anneau commun
			const FVector D = Yaw(F, Step * static_cast<float>(I));
			const float Odd = I % 2 == 0 ? 1.f : -1.f;
			FBSVfxBlade B = BladeFrom(S, TEXT("slash_aaa.combo"), R, At + UpZ * (8.0 * Odd) + D * 25.0, D, 0.95f, FMath::Min(Step * 0.3f, 40.f));
			B.WidthCm = S.N(TEXT("boomerang.width")) * CmPerM * 0.7f;
			B.ThickCm = S.N(TEXT("boomerang.thickness")) * CmPerM * 0.5f;
			B.Energy = S.N(TEXT("boomerang.energy")) * 0.4f;
			B.TiltDeg = 34.f * Odd;
			B.TravelCm = 60.f;
			B.TravelS = 0.16f;
			B.Life = 0.24f;
			Sim.Add(B);
			Spear(Sim, R, At + D * 70.0, D, FMath::Clamp(RadiusCm * 0.4f, 120.f, 260.f), 0.09f, 0.2f, 0.9f, 0.22f, 0.f, 420.f);
		}
		for (int32 I = 0; I < 4; ++I)
		{
			// Vers le dehors, avec les lames : jamais une gerbe blanche sur la tête
			const FVector D = Yaw(FVector(1, 0, 0), 90.f * static_cast<float>(I) + 20.f);
			Sim.Burst(Cfg.Bursts.Sparks, Emit(4.f, 1.f, 0.9f), At + D * 60.0, (D + UpZ * 0.3).GetSafeNormal(), Mix(R.Core, R.Body, 0.7f));
		}
		Light(Sim, At, R.Body, 1.8f, 420.f, 0.18f);
	}

	void FantassinReturnSlash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Chest, const FVector& Dir, float ReachCm, float HalfDeg, float Side, float TiltDeg)
	{
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector F = Flat(Dir);
		// L'énergie de la lame rattrapée part avec le coup : un second tranchant, plus loin et plus blanc que l'entaille
		FBSVfxBlade B = BladeFrom(Cfg.Fantassin, TEXT("slash_aaa.combo"), R, Chest, F, ReachCm * 1.12f / CmPerM, HalfDeg + 10.f);
		B.Ramp.Body = Mix(R.Body, R.Core, 0.5f);
		B.WidthCm *= 0.8f;
		B.Energy *= 1.5f;
		B.NearCm = 280.f;
		B.Side = Side;
		B.TiltDeg = TiltDeg;
		B.Life *= 1.2f;
		B.DelayS = 0.02f;
		Sim.Add(B);
		const FVector Tip = Chest + F * (ReachCm * 0.8f);
		Flare(Sim, Cfg, Tip, R.Core, 1.f);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(12.f, 1.1f, 0.9f), Tip, F + Yaw(F, 90.f * Side) * 0.6, R.Core);
		Light(Sim, Tip, R.Body, 2.2f, 420.f, 0.2f);
	}

	void FantassinDashCatch(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Chest, const FVector& Dir)
	{
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector F = Flat(Dir);
		// Lame cueillie en pleine ruée : deux sabres se referment devant lui, le finisher est prêt
		for (int32 I = 0; I < 2; ++I)
		{
			const float Odd = I == 0 ? 1.f : -1.f;
			FBSVfxBlade B = Sabre(R, Chest + F * 45.0 + Yaw(F, 90.f * Odd) * 18.0, (F + UpZ * 0.2).GetSafeNormal(), PI * (0.5f + 0.27f * Odd), 95.f, 24.f, 9.f, 2.6f);
			B.Life = 0.3f;
			B.Sweep = 0.35f;
			B.Side = Odd;
			Sim.Add(B);
			Spear(Sim, R, Chest - F * 60.0 + Yaw(F, 90.f * Odd) * 40.0, F, 170.f, 0.1f, 0.24f, 1.6f);
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(16.f, 0.9f), Chest + F * 40.0, F + UpZ * 0.6, R.Core);
	}

	void FantassinSwordLit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Guard, const FVector& Tip, float Left, float TimeS)
	{
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector Along = Tip - Guard;
		const float LengthCm = static_cast<float>(Along.Size());
		if (LengthCm < 1.f)
		{
			return;
		}
		const FVector D = Along / LengthCm;
		FVector U;
		FVector V;
		Basis(D, U, V);
		// Elle bat puis s'éteint avec la fenêtre : le joueur voit combien il lui reste
		const float Power = FMath::Clamp(Left, 0.f, 1.f) * (0.85f + 0.15f * FMath::Sin(TimeS * 38.f));
		for (int32 I = 0; I < 2; ++I)
		{
			// Deux tranchants presque droits, croisés : le fil se voit de dos comme de profil
			FBSVfxBlade B;
			B.Ramp = R;
			B.HalfDeg = 7.f;
			B.R0 = B.R1 = 0.5f * LengthCm / FMath::Sin(FMath::DegreesToRadians(B.HalfDeg));
			B.Dir = I == 0 ? U : V;
			B.Center = (Guard + Tip) * 0.5 - B.Dir * (B.R0 - 5.f);
			B.TiltDeg = RollOnto(B.Dir, FVector::CrossProduct(D, B.Dir).GetSafeNormal());
			B.WidthCm = 13.f;
			B.ThickCm = 6.f;
			B.Energy = 2.6f * Power;
			B.Seed = 90 + I;
			Sim.Hold(B);
		}
		FBSVfxLight L;
		L.At = (Guard + Tip) * 0.5;
		L.Color = R.Body;
		L.Energy = 1.4f * Power;
		L.RangeCm = 300.f;
		Sim.Hold(L);
	}

	void FantassinBladeLight(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		FBSVfxLight L; // `boomerang.gd` : 1,2 d'énergie sur 3 m
		L.At = At;
		L.Color = Cfg.FantassinRamp.Body;
		L.Energy = 1.2f;
		L.RangeCm = 300.f;
		Sim.Hold(L);
	}

	void FantassinBladeTurn(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, bool bLight)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector F = Flat(Dir);
		if (bLight)
		{
			// Lame d'accompagnement : quelques étincelles, sinon huit virages font une couronne
			Sim.Burst(Cfg.Bursts.Sparks, Emit(4.f, 0.6f, 0.8f), At, F, R.Body);
			return;
		}
		Flare(Sim, Cfg, At, R.Core, S.N(TEXT("boomerang.turn_flare")));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("boomerang.turn_sparks"))), At, F, Mix(R.Core, R.Body, 0.4f));
		// Ni croissant ni voile : la vraie lame suffit (retour du créateur, 2026-12-14)
		Light(Sim, At, R.Body, 1.4f, 320.f, 0.15f);
	}

	void FantassinBladeCatch(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, bool bCut)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		Flare(Sim, Cfg, At, R.Core, S.N(TEXT("boomerang.catch_flare")) * (bCut ? 1.25f : 1.f));
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("boomerang.catch_embers")), 1.2f), At, UpZ, R.Body);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(6.f, 0.6f, 0.8f), At, UpZ, R.Core);
		// Pas de lumière : la lame portait déjà la sienne en vol, la rattraper n'est pas un coup (retour du 2026-12-08)
		if (bCut)
		{
			// Tranche de retour prête : l'énergie file le long de l'épée, deux traits qui se croisent, ouverts vus de dos
			const FVector Across = Yaw(Flat(Dir), 90.f) * 0.45;
			Spear(Sim, R, At - UpZ * 70.0, (UpZ + Across).GetSafeNormal(), 190.f, 0.2f, 0.32f, 2.8f);
			Spear(Sim, R, At - UpZ * 70.0, (UpZ - Across).GetSafeNormal(), 190.f, 0.2f, 0.32f, 2.8f, 0.22f, 0.03f);
		}
	}

	float FantassinBladeSpin(int32 Key, float TimeS)
	{
		constexpr float TurnRate = 28.f; // rad/s (`boomerang.gd`)
		return Wrap(TimeS * TurnRate + static_cast<float>(Key % 7), 2.f * PI);
	}

	FVector FantassinBladeAxis(const FBSVfxConfig& Cfg, const FVector& Dir)
	{
		const float Bank = FMath::DegreesToRadians(Cfg.Fantassin.N(TEXT("boomerang.bank_deg")));
		return (UpZ * FMath::Cos(Bank) + Yaw(Flat(Dir), 90.f) * FMath::Sin(Bank)).GetSafeNormal();
	}

	void FantassinBladeCross(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Axis, float SpinRad, float Scale, float Power)
	{
		// Même envergure que la croix de lames du dos (1,2 m)
		for (int32 I = 0; I < 2; ++I)
		{
			FBSVfxRamp Edge = Cfg.FantassinRamp;
			Edge.Core = Mix(Edge.Core, Edge.Body, 0.6f); // une lame turquoise qui tourne, pas une étoile blanche
			FBSVfxBlade B = Sabre(Edge, At, Axis, SpinRad + 0.5f * PI * static_cast<float>(I), 62.f * Scale, 17.f * Scale, 9.f * Scale, Cfg.Fantassin.N(TEXT("boomerang.energy")) * Power);
			B.Seed = I;
			B.NearCm = 760.f; // lames parties vers la caméra : elles s'effacent avant de barrer l'image
			Sim.Hold(B);
		}
	}

	void FantassinBladeEmbers(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		Sim.Burst(Cfg.Bursts.Embers, Emit(Cfg.Fantassin.N(TEXT("boomerang.embers")), 0.6f, 0.9f, 0.6f, 1.f, 30.f), At, UpZ, Cfg.FantassinRamp.Body);
	}

	void FantassinEmpriseRip(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& TargetFeet, const FVector& HeroChest, int32 Marks)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const float M = static_cast<float>(FMath::Max(Marks, 1));
		const FVector Chest = TargetFeet + UpZ * (S.N(TEXT("emprise.chest_height")) * CmPerM);
		const FVector Away = Flat(Chest - HeroChest);
		Sim.FloorZ = static_cast<float>(TargetFeet.Z);
		Flare(Sim, Cfg, Chest, R.Core, S.N(TEXT("emprise.rip_flare")) * (0.8f + 0.2f * M));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("emprise.sparks_per_mark")) * M, 0.8f), Chest, UpZ * 0.5 - Away, Mix(R.Core, R.Body, 0.4f));
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("emprise.smoke_per_mark")) * M, 0.8f, 0.5f, 0.7f, 0.7f), Chest, UpZ, R.Dust);
		const int32 N = FMath::Clamp(FMath::RoundToInt(S.N(TEXT("emprise.wisps_per_mark")) * M), 1, S.I(TEXT("emprise.wisps_max_per_rip")));
		for (int32 I = 0; I < N; ++I)
		{
			// Chaque filament part d'un autre point du corps et prend son propre détour
			const float H0 = Hash(I, 61);
			const FVector D = Yaw(Away, 300.f * (static_cast<float>(I) + 0.5f) / static_cast<float>(N) - 150.f);
			FBSVfxWisp W;
			W.From = Chest + D * 28.0 + UpZ * FMath::Lerp(-35.f, 45.f, H0);
			W.To = HeroChest;
			W.Lift = UpZ * (S.N(TEXT("emprise.wisp_lift")) * CmPerM * FMath::Lerp(0.7f, 1.2f, H0)) + D * FMath::Lerp(50.f, 120.f, Hash(I, 62));
			W.Life = S.N(TEXT("emprise.wisp_life_s")) * FMath::Lerp(0.9f, 1.15f, Hash(I, 63));
			W.DelayS = S.N(TEXT("emprise.wisp_stagger_s")) * static_cast<float>(I);
			W.RadiusCm = S.N(TEXT("emprise.wisp_size")) * CmPerM * 0.45f;
			W.Energy = 1.8f;
			W.EndFlareM = S.N(TEXT("emprise.absorb_flare")) * 0.6f;
			W.Ramp = R;
			Sim.Add(W);
		}
	}

	void FantassinEmpriseBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& TargetFeet, const FVector& Ground, float RadiusCm)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector Chest = TargetFeet + UpZ * (S.N(TEXT("emprise.chest_height")) * CmPerM);
		Sim.FloorZ = static_cast<float>(Ground.Z);
		Flare(Sim, Cfg, Chest, R.Core, S.N(TEXT("emprise.burst_flare")));
		// Les fissures du corps cèdent : des lames d'énergie sortent dans tous les sens, inégales
		const int32 N = 9;
		for (int32 I = 0; I < N; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + 0.7f * Hash(I, 71)) / static_cast<float>(N));
			const FVector Out = (D + UpZ * FMath::Lerp(-0.1f, 0.9f, Hash(I, 72))).GetSafeNormal();
			Spear(Sim, R, Chest + Out * 25.0, Out, RadiusCm * FMath::Lerp(0.55f, 0.95f, Hash(I, 73)), FMath::Lerp(0.16f, 0.3f, Hash(I, 74)), FMath::Lerp(0.26f, 0.36f, Hash(I, 75)), 2.4f, 0.24f, 0.02f * Hash(I, 76));
		}
		OutwardShards(Sim, R, Ground, RadiusCm, 9, 30.f, 70.f, 1.8f); // le rayon qui touche
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("emprise.burst_sparks")), 1.2f), Chest, UpZ, Mix(R.Core, R.Body, 0.3f));
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("emprise.burst_embers")), 1.8f, 1.f, 1.f, 1.f, 40.f), Chest, UpZ, R.Body);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("emprise.burst_smoke")), 1.2f, 0.7f, 0.9f, 0.8f, RadiusCm * 0.3f), TargetFeet + UpZ * 40.0, UpZ, R.Dust);
		Sim.Burst(Cfg.Bursts.Debris, Emit(6.f, 0.9f), Ground + UpZ * 10.0, UpZ, Cfg.Stone);
		Light(Sim, Chest, R.Body, S.N(TEXT("emprise.burst_light")), RadiusCm * 2.f, 0.22f);
	}

	void FantassinReturnSpin(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Chest, const FVector& Dir, float ReachCm)
	{
		const FVector F = Flat(Dir);
		FantassinReturnSlash(Sim, Cfg, Chest, Yaw(F, 35.f), ReachCm, 48.f, 1.f, 16.f);
		FantassinReturnSlash(Sim, Cfg, Chest - UpZ * 22.0, Yaw(F, -70.f), ReachCm * 0.85f, 34.f, 1.f, -12.f); // rien du côté de l'œil
	}

	void FantassinStormCaught(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand)
	{
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		// Des éclats de longueurs inégales se referment sur la main, puis un éclat bref : l'ultime est fini
		for (int32 I = 0; I < 7; ++I)
		{
			const FVector D = (Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + 0.6f * Hash(I, 91)) / 7.f) + UpZ * FMath::Lerp(-0.2f, 0.7f, Hash(I, 92))).GetSafeNormal();
			const float Long = FMath::Lerp(90.f, 170.f, Hash(I, 93));
			Spear(Sim, R, Hand + D * static_cast<double>(Long + 25.f), D * -1.0, Long, 0.1f, 0.24f, 1.6f, 0.3f, 0.03f * Hash(I, 94));
		}
		Flare(Sim, Cfg, Hand, R.Core, 1.3f);
		Sim.Burst(Cfg.Bursts.Embers, Emit(12.f, 1.1f), Hand, UpZ, R.Body);
		Light(Sim, Hand, R.Body, 1.6f, 380.f, 0.25f);
	}

	void FantassinMarkSet(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& TargetFeet, const FVector& From, int32 Marks)
	{
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector Chest = TargetFeet + UpZ * (Cfg.Fantassin.N(TEXT("emprise.chest_height")) * CmPerM);
		const FVector Out = Flat(From - Chest);
		const FVector Across = Yaw(Out, 90.f);
		const float M = static_cast<float>(FMath::Clamp(Marks, 1, 4));
		const FVector At = Chest + Out * 32.0;
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector D = (Across * (I == 0 ? 0.7 : -0.9) + UpZ * (I == 0 ? 1.0 : 0.55)).GetSafeNormal();
			Spear(Sim, R, At - D * 12.0, D, 34.f + 9.f * M, 0.07f, 0.16f, 1.6f + 0.25f * M, 0.3f, 0.02f * static_cast<float>(I));
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(1.f + M, 0.35f, 0.7f, 0.7f), At, Out, R.Body);
	}

	void FantassinCracks(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Middle, float BodyRadiusCm, float BodyHeightCm, const FVector& Camera, int32 Marks, int32 BurstAt, int32 Seed)
	{
		const bool bReady = Marks >= BurstAt;
		FBSVfxSpear Line;
		Line.Ramp = Cfg.FantassinRamp;
		Line.WidthCm = Cfg.Fantassin.N(TEXT("emprise.overlay_vein_width")) * CmPerM * 1.6f;
		Line.Life = 1.f;
		Line.Sweep = 0.1f;
		Line.Age = 0.1f;
		Line.NearCm = 220.f;
		Line.Energy = Cfg.Fantassin.N(TEXT("emprise.overlay_vein_energy")) * (bReady ? 1.7f : 1.1f); // mûre : elle appelle la prochaine lame
		const FVector Seen = Flat(Camera - Middle);
		const auto Skin = [&](float AngleDeg, float Height) { return Middle + Yaw(Seen, AngleDeg) * static_cast<double>(BodyRadiusCm * 1.04f) + UpZ * static_cast<double>(BodyHeightCm * Height); };
		const int32 Count = FMath::Clamp(Marks, 0, 4);
		for (int32 I = 0; I < Count; ++I)
		{
			// Une ligne brisée en trois segments, à sa place propre sur le corps
			const int32 Key = Seed * 13 + I * 5;
			float Angle = (I % 2 == 0 ? -1.f : 1.f) * FMath::Lerp(8.f, 34.f, Hash(Key, 101));
			float Height = 0.3f - 0.17f * static_cast<float>(I);
			FVector From = Skin(Angle, Height);
			for (int32 K = 0; K < 3; ++K)
			{
				Angle += (K % 2 == 0 ? 1.f : -1.f) * FMath::Lerp(14.f, 26.f, Hash(Key + K, 102));
				Height -= FMath::Lerp(0.05f, 0.1f, Hash(Key + K, 103));
				const FVector To = Skin(Angle, Height);
				Line.From = From;
				Line.Dir = (To - From).GetSafeNormal();
				Line.LengthCm = static_cast<float>((To - From).Size()) * 1.25f; // les pointes se recouvrent aux coudes
				Line.Seed = 1 + Key + K;
				Sim.Hold(Line);
				From = To;
			}
		}
	}

	void FantassinEmpriseSeep(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& TargetFeet, float BodyRadiusCm, float BodyHeightCm, int32 Marks)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		Sim.FloorZ = static_cast<float>(TargetFeet.Z);
		Sim.Burst(Cfg.Bursts.Embers, Emit(static_cast<float>(FMath::Clamp(Marks, 1, 4)), 0.5f, 0.9f, 0.55f, 1.f, BodyRadiusCm), TargetFeet + UpZ * (BodyHeightCm * 0.55f), UpZ, R.Body);
	}

	void FantassinMarks(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& HeadTop, const FVector& Camera, int32 Marks, int32 MaxMarks, int32 BurstAt, float HalfScreenPerCm)
	{
		if (Marks <= 0)
		{
			return;
		}
		FBSVfxPips P;
		P.At = HeadTop + UpZ * 26.0;
		P.Count = Marks;
		P.Max = MaxMarks;
		P.SizeCm = 12.f;
		if (Cfg.MarksMaxPx > 0.f)
		{
			// 1080 px couvrent 2 × HalfScreenPerCm × distance ; un losange fait 2 × SizeCm de haut
			const float Dist = static_cast<float>((P.At - Camera).Size());
			P.SizeCm = FMath::Min(P.SizeCm, Cfg.MarksMaxPx / 1080.f * HalfScreenPerCm * Dist);
		}
		// Turquoise de l'Emprise ; blanc froid quand la prochaine lame la fera éclater
		const bool bReady = Marks >= BurstAt;
		P.Color = bReady ? Cfg.FantassinRamp.Core : Cfg.FantassinRamp.Body;
		P.Energy = bReady ? 3.6f : 2.4f;
		Sim.Hold(P);
	}

	void FantassinStormGather(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, int32 Count, float K)
	{
		const float Radius = Cfg.Fantassin.N(TEXT("ultimate.windup_radius")) * CmPerM;
		const float T = FMath::Clamp(K, 0.f, 1.f);
		// Elles s'élancent : environ 0,6 tour en accélérant, arrêté sur un cap de départ de lame
		const float Step = 360.f / static_cast<float>(FMath::Max(Count, 1));
		const float Turn = Step * FMath::Max(static_cast<float>(FMath::RoundToInt(216.f / Step)), 1.f) * T * T;
		// Dernier cinquième : elles se couchent et se resserrent là où les vraies lames partent (80 cm devant la main)
		const float Fall = SmoothStep(0.8f, 1.f, T);
		for (int32 I = 0; I < Count; ++I)
		{
			const float Born = FMath::Clamp((T - 0.05f * static_cast<float>(I % 4)) / 0.6f, 0.f, 1.f);
			if (Born <= 0.f)
			{
				continue;
			}
			// Dépasse un peu sa taille, puis se pose (TRANS_BACK)
			const float Size = 1.f + 2.70158f * FMath::Pow(Born - 1.f, 3.f) + 1.70158f * FMath::Pow(Born - 1.f, 2.f);
			const FVector D = Yaw(FVector(1, 0, 0), 360.f * static_cast<float>(I) / static_cast<float>(FMath::Max(Count, 1)) + Turn);
			// Dressées face au dehors, comme des lames au râtelier : on les compte de dos
			const FVector Axis = (D * (1.f - Fall) + FantassinBladeAxis(Cfg, D) * Fall).GetSafeNormal();
			FantassinBladeCross(Sim, Cfg, Feet + UpZ * 110.0 + D * FMath::Lerp(Radius, 80.f, Fall), Axis, PI * 0.25f + 5.f * T * T,
				FMath::Lerp(0.72f, 1.f, Fall) * Size, 0.28f + 0.12f * T);
		}
		// L'air se tend : deux croissants bas tournent avec les lames et se resserrent ; le vide se fait juste avant le coup
		const float Pull = SmoothStep(0.15f, 0.85f, T) * (1.f - SmoothStep(0.92f, 1.f, T));
		for (int32 I = 0; I < 2 && Pull > 0.02f; ++I)
		{
			FBSVfxBlade Draft;
			Draft.Ramp = Cfg.FantassinRamp;
			Draft.Ramp.Core = Draft.Ramp.Body;
			Draft.Ramp.Deep = Mix(Draft.Ramp.Body, FLinearColor(0.f, 0.f, 0.f), 0.5f);
			Draft.Center = Feet + UpZ * static_cast<double>(45.f + 70.f * static_cast<float>(I));
			Draft.Dir = Yaw(FVector(1, 0, 0), 180.f * static_cast<float>(I) + 1.6f * Turn);
			Draft.R0 = Draft.R1 = FMath::Lerp(Radius * 1.9f, Radius * 1.05f, T);
			Draft.HalfDeg = 58.f;
			Draft.WidthCm = 30.f;
			Draft.ThickCm = 6.f;
			Draft.Energy = 0.55f * Pull;
			Draft.Seed = 70 + I;
			Sim.Hold(Draft);
		}
	}

	void FantassinStormRelease(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Floor, const FVector& Facing, int32 Count)
	{
		const FBSVfxSheet& S = Cfg.Fantassin;
		const FBSVfxRamp& R = Cfg.FantassinRamp;
		const FVector Chest = Feet + UpZ * 110.0;
		const float Star = S.N(TEXT("ultimate.star_radius")) * CmPerM;
		Sim.FloorZ = static_cast<float>(Floor.Z); // le héros est en l'air : la pierre, elle, reste au sol
		// Premier temps, 0 à 0,1 s : une seule grande lame suit l'épée, de sa droite à sa gauche en passant devant (gestes.json > quaternius__ultimate)
		FBSVfxBlade Great;
		Great.Ramp = R;
		Great.Center = Feet + UpZ * 92.0;
		Great.Dir = Yaw(Facing, 8.f);
		Great.R0 = 270.f; // le vide autour du corps : le héros reste lisible au milieu
		Great.R1 = S.N(TEXT("ultimate.shock_radius")) * CmPerM * 0.62f;
		Great.HalfDeg = 82.f; // ouvert derrière lui, côté œil : jamais un anneau, et aucun ruban en travers de l'écran
		Great.WidthCm = 135.f;
		Great.ThickCm = 42.f; // large et mince : un tranchant, pas un tube de lumière
		Great.Side = -1.f;
		Great.TiltDeg = 11.f;
		Great.Life = 0.22f; // un coup, pas une banderole : elle meurt avec le geste
		Great.Sweep = 0.3f;
		Great.Energy = 1.f;
		Great.NearCm = 540.f;
		Sim.Add(Great);
		// La Tempête elle-même : trois lames d'air brèves empilées en entonnoir, chacune croisée avec la précédente. C'est la forme
		// de cet ultime, visible de partout ; elle s'ouvre au-dessus des têtes : ni le héros ni un ennemi n'est caché
		constexpr int32 Tiers = 3; // cinq étages tenus une demi-seconde barraient tout le haut de l'écran
		for (int32 I = 0; I < Tiers; ++I)
		{
			const float K = static_cast<float>(I) / static_cast<float>(Tiers - 1);
			FBSVfxBlade Gale;
			Gale.Ramp = R;
			Gale.Ramp.Core = Mix(R.Core, R.Body, 0.35f); // empilées, des tranches blanches feraient un aplat
			Gale.Center = Floor + UpZ * static_cast<double>(FMath::Lerp(258.f, 385.f, K));
			Gale.Dir = Yaw(Facing, (I % 2 == 0 ? 1.f : -1.f) * FMath::Lerp(24.f, 5.f, K));
			Gale.R0 = FMath::Lerp(330.f, 600.f, K) * 0.74f;
			Gale.R1 = FMath::Lerp(330.f, 600.f, K);
			Gale.HalfDeg = FMath::Lerp(48.f, 58.f, K);
			Gale.WidthCm = FMath::Lerp(60.f, 90.f, K);
			Gale.ThickCm = 26.f;
			Gale.Side = -1.f;
			Gale.TiltDeg = I % 2 == 0 ? 5.f : -5.f; // croisées : elles tressent le vent
			Gale.Life = 0.2f + 0.03f * static_cast<float>(I);
			Gale.Sweep = 0.42f;
			Gale.Energy = FMath::Lerp(0.78f, 0.55f, K);
			Gale.DelayS = 0.045f + 0.03f * static_cast<float>(I);
			Gale.NearCm = 760.f;
			Gale.bStays = true;
			Sim.Add(Gale);
		}
		// Retombée : l'air chargé finit sa course autour de lui, en filets qui montent
		for (int32 I = 0; I < 7; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 51.4f * static_cast<float>(I) + 30.f * Hash(I, 88));
			FBSVfxWisp W;
			W.From = Floor + D * static_cast<double>(FMath::Lerp(230.f, 380.f, Hash(I, 89))) + UpZ * 40.0;
			W.To = Floor + Yaw(D, -105.f) * static_cast<double>(FMath::Lerp(170.f, 300.f, Hash(I, 90))) + UpZ * static_cast<double>(FMath::Lerp(260.f, 470.f, Hash(I, 91)));
			W.Lift = Yaw(D, -50.f) * 190.0;
			W.Life = FMath::Lerp(0.6f, 0.95f, Hash(I, 92));
			W.DelayS = StormLandS + 0.1f + 0.05f * static_cast<float>(I % 4);
			W.Tail = 0.5f;
			W.RadiusCm = FMath::Lerp(5.f, 11.f, Hash(I, 93));
			W.Energy = 0.9f;
			W.bFree = true;
			W.Ramp = R;
			Sim.Add(W);
		}
		// Second temps, à l'instant où il retombe : la pierre éclate. Esquilles basses près de lui, dalles arrachées plus loin
		for (int32 I = 0; I < 32; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 11.25f * (static_cast<float>(I) + 1.4f * Hash(I, 81)));
			const bool bBig = I % 2 == 0;
			FBSVfxSpike P;
			P.Base = Floor + D * static_cast<double>(bBig ? FMath::Lerp(420.f, 620.f, Hash(I, 82)) : Star * FMath::Lerp(0.3f, 0.9f, Hash(I, 82)));
			P.Dir = (D * static_cast<double>(FMath::Lerp(0.7f, 1.3f, Hash(I, 84))) + UpZ).GetSafeNormal();
			P.HeightCm = bBig ? FMath::Lerp(45.f, 95.f, Hash(I, 83)) : FMath::Lerp(12.f, 30.f, Hash(I, 83) * Hash(I, 83));
			P.WidthCm = P.HeightCm * FMath::Lerp(0.4f, 0.75f, Hash(I, 85));
			P.Rise = 0.05f;
			P.Hold = 0.3f;
			P.Fall = 0.4f;
			P.DelayS = StormLandS + 0.02f * Hash(I, 86);
			P.bSolid = true;
			P.Color = Mix(BSBrokenGround::Stone().Stone, Cfg.Stone, 0.15f + 0.3f * Hash(I, 87)); // la pierre du lieu, pas celle d'ailleurs
			P.Seed = 360 + I;
			Sim.Fit(P);
			Sim.Add(P);
		}
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("ultimate.dust")) * 0.6f, 1.3f, 0.9f, 0.9f, 0.9f, S.N(TEXT("ultimate.dust_radius")) * CmPerM, StormLandS), Floor + UpZ * 15.0, UpZ, Mix(S.Color(TEXT("dust.tint")), R.Body, 0.1f)); // poussière éclairée par les lames
		Sim.Burst(Cfg.Bursts.Debris, Emit(S.N(TEXT("ultimate.debris")) * 2.2f, 1.35f, 0.6f, 1.f, 1.f, Star, StormLandS), Floor + UpZ * 10.0, UpZ, Cfg.Stone);
		// Les étincelles partent avec les lames, vers le dehors : en gerbe serrée, elles blanchissaient la tête du héros
		for (int32 I = 0; I < 6; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 60.f * static_cast<float>(I) + 22.f);
			Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("ultimate.sparks")) / 8.f, 1.3f, 0.6f), Chest + D * 150.0, (D + UpZ * 0.35).GetSafeNormal(), Mix(R.Core, R.Body, 0.75f));
			Sim.Burst(Cfg.Bursts.Embers, Emit(3.f, 1.6f, 0.7f, 1.f, 1.f, 40.f), Chest + D * 190.0 - UpZ * 40.0, D, R.Body);
		}
		Light(Sim, Feet + UpZ * 150.0, R.Body, S.N(TEXT("ultimate.light_energy")) * 0.8f, 480.f, 0.3f); // elle tient autour de lui : le sol de l'arène garde sa couleur
		Light(Sim, Floor + UpZ * 260.0, R.Body, S.N(TEXT("ultimate.light_energy")) * 0.55f, 560.f, 0.4f, 0.03f, StormLandS); // le second temps éclaire ceux qu'il touche, pas l'arène
		if (Cfg.FantassinHeavy.Ultimate > 0.f) { FantassinJaws(Sim, Cfg, Floor, Count); }
	}

	// --- Sévère -----------------------------------------------------------------------------------------------------

	void SevereEruption(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, float Strength)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		const float K = FMath::Max(Strength, 0.3f);
		Sim.FloorZ = static_cast<float>(Center.Z);
		Tongue(Sim, R, Center, S.N(TEXT("aaa.eruption.pillar_height")) * K, S.N(TEXT("aaa.eruption.pillar_radius")) * K, S.N(TEXT("aaa.eruption.pillar_life_s")) * 0.65f, 2.2f); // un pic bref : la main qui frappe reste visible
		// Langues penchées, en léger décalé : le feu court du centre vers le bord de la zone
		const int32 N = S.I(TEXT("aaa.eruption.tongues"));
		const int32 Seed = FMath::RoundToInt(static_cast<float>(Center.X - Center.Y));
		for (int32 I = 0; I < N; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 360.f * (static_cast<float>(I) + 0.6f * Hash(Seed + I, 0)) / static_cast<float>(FMath::Max(N, 1)));
			const float Far = FMath::Lerp(0.35f, 0.88f, Hash(Seed + I, 1));
			const float H = FMath::Lerp(1.f, 1.7f, Hash(Seed + I, 2)) * K * S.N(TEXT("aaa.eruption.tongue_height")) * 0.8f;
			Tongue(Sim, R, Center + D * (RadiusCm * Far), H, H * 0.2f, S.N(TEXT("aaa.eruption.tongue_life_s")) * 0.75f, 2.f, D * S.N(TEXT("aaa.eruption.lean")),
				S.N(TEXT("aaa.eruption.stagger_s")) * (0.4f + 2.f * Far));
		}
		for (int32 I = 0; I < 9; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 137.5f * static_cast<float>(I) + static_cast<float>(Seed % 90));
			Tongue(Sim, R, Center + D * (RadiusCm * 0.7f * FMath::Sqrt((static_cast<float>(I) + 0.4f) / 9.f)), FMath::Lerp(0.55f, 0.95f, Hash(Seed + I, 121)) * K, RadiusCm / CmPerM * 0.2f, 0.42f, 1.7f, D * 0.3, 0.02f * static_cast<float>(I));
		}
		const float Embers = S.N(TEXT("eruption.embers")) * 0.5f;
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("aaa.eruption.sparks")), 1.1f), Center + UpZ * 30.0, UpZ, Mix(R.Core, R.Body, 0.3f));
		Sim.Burst(Cfg.Bursts.Embers, Emit(Embers, 1.3f, 1.f, 1.2f, 1.f, RadiusCm * 0.7f), Center + UpZ * 40.0, UpZ, R.Body);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("eruption.smoke")), 1.f, 0.8f, 1.2f, 0.9f, RadiusCm * 0.6f, 0.12f), Center + UpZ * 30.0, UpZ, R.Dust);
		Sim.Burst(Cfg.Bursts.Debris, Emit(S.N(TEXT("aaa.eruption.debris")), 0.9f), Center + UpZ * 15.0, UpZ, Cfg.Stone);
		Flare(Sim, Cfg, Center + UpZ * 90.0, R.Core, S.N(TEXT("aaa.eruption.flare_size")) * K);
		Light(Sim, Center + UpZ * 120.0, R.Body, S.N(TEXT("eruption.light_energy")) * K, RadiusCm * 2.5f, 0.3f);
		FBSVfxCrater C;
		C.At = Center;
		C.RadiusCm = RadiusCm * S.N(TEXT("aaa.eruption.scorch_ratio"));
		C.YawDeg = 360.f * Hash(Seed, 9);
		C.Life = S.N(TEXT("eruption.scorch_life_s"));
		C.Alpha = Cfg.Boss.CraterAlpha * 0.7f;
		C.Color = R.Dust;
		C.Heat = 0.8f;
		Sim.Add(C);
	}

	const FBSVfxZoneKind& ZoneKindOf(const FBSVfxConfig& Cfg, const FString& DamageType)
	{
		if (DamageType == TEXT("foudre"))
		{
			return Cfg.Lightning;
		}
		return DamageType == TEXT("poison") || DamageType == TEXT("acide") ? Cfg.Acid : Cfg.Fire;
	}

	void ZoneOmen(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxZoneKind& Kind, const FVector& Center, float RadiusCm, float Seconds, int32 Id)
	{
		Sim.FloorZ = static_cast<float>(Center.Z);
		FBSVfxRamp R;
		R.Core = Kind.Hot;
		R.Body = Kind.Color;
		R.Deep = Mix(Kind.Color, FLinearColor(0.f, 0.f, 0.f), 0.7f);
		const bool bArc = &Kind == &Cfg.Lightning;
		// La limite est dite par le décalque de la zone ; ici, des foyers épars dans toute la surface, groupés par deux ou trois :
		// jamais une couronne de bougies
		const int32 Rim = FMath::Clamp(FMath::RoundToInt(2.f * PI * RadiusCm / 60.f), 12, 26);
		for (int32 I = 0; I < Rim; ++I)
		{
			const float K = Hash(I, 31);
			const float Delay = Seconds * 0.45f * K;
			const int32 Nest = I / 3;
			const FVector D = Yaw(FVector(1, 0, 0), 137.5f * static_cast<float>(Nest) + 40.f * Hash(Nest, 32));
			const FVector Heart = Center + D * (RadiusCm * FMath::Lerp(0.12f, 0.84f, FMath::Sqrt(Hash(Nest, 33))));
			const FVector At = Heart + Yaw(D, 360.f * Hash(I, 36)) * (RadiusCm * 0.12f * Hash(I, 37));
			const float Tall = FMath::Lerp(0.7f, 1.2f, Hash(I, 34));
			if (bArc)
			{
				if (I % 2 != 0) { continue; }
				FBSVfxSpike N;
				N.Base = At;
				N.Dir = (UpZ + Yaw(D, 70.f) * FMath::Lerp(-0.5f, 0.5f, Hash(I, 35))).GetSafeNormal();
				N.HeightCm = Tall * CmPerM;
				N.WidthCm = 7.f;
				N.Rise = 0.05f;
				N.Hold = FMath::Max(Seconds - Delay - 0.05f, 0.05f);
				N.Fall = 0.06f;
				N.Energy = 2.2f;
				N.Color = Mix(Kind.Color, Kind.Hot, 0.3f);
				N.DelayS = Delay;
				N.Omen = Id;
				// Trait brisé en l'air : deux tronçons qui repartent de travers, jamais un néon droit ni une racine au sol
				N.HeightCm *= 0.5f;
				Sim.Add(N);
				N.Base = At + N.Dir * static_cast<double>(N.HeightCm * 0.92f);
				N.Dir = (UpZ - Yaw(D, 70.f) * FMath::Lerp(-0.9f, 0.9f, Hash(I, 35))).GetSafeNormal();
				Sim.Add(N);
			}
			else
			{
				Tongue(Sim, R, At, Tall * 0.8f, 0.14f, FMath::Max(Seconds - Delay, 0.2f) * 1.15f, 2.f, FVector::ZeroVector, Delay, Id);
			}
		}
		// Le cœur s'emballe à l'approche de l'impact
		const int32 Beats = FMath::Clamp(FMath::RoundToInt(Seconds / 0.05f), 5, 16);
		for (int32 I = 0; I < Beats; ++I)
		{
			const float K = static_cast<float>(I) / static_cast<float>(Beats);
			Sim.Burst(bArc ? Cfg.Bursts.Sparks : Cfg.Bursts.Embers, Emit(3.f + 4.f * K, bArc ? 0.4f + 0.3f * K : 0.8f + K, 1.f, 0.7f, 1.f, RadiusCm * 0.75f, Seconds * K), Center + UpZ * 8.0, UpZ, Kind.Color);
		}
		FBSVfxLight L;
		L.At = Center + UpZ * 60.0;
		L.Color = Kind.Color;
		L.Energy = Kind.LightEnergy * 0.6f;
		L.RangeCm = RadiusCm * 1.6f;
		L.Rise = Seconds * 0.85f;
		L.Life = Seconds;
		Sim.Add(L);
	}

	void ZoneStrike(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxZoneKind& Kind, const FVector& Center, float RadiusCm)
	{
		const FBSVfxFoeStones Foe(Sim);
		Sim.FloorZ = static_cast<float>(Center.Z);
		FBSVfxRamp R;
		R.Core = Kind.Hot;
		R.Body = Kind.Color;
		R.Deep = Mix(Kind.Color, FLinearColor(0.f, 0.f, 0.f), 0.7f);
		const bool bArc = &Kind == &Cfg.Lightning;
		const float M = RadiusCm / CmPerM;
		const int32 N = FMath::Clamp(FMath::RoundToInt(3.f + M * 2.f), 5, 11);
		for (int32 I = 0; I < N; ++I)
		{
			const float Out = I == 0 ? 0.f : FMath::Lerp(0.5f, 0.92f, Hash(I, 11));
			const FVector D = Yaw(FVector(1, 0, 0), 137.5f * static_cast<float>(I) + 20.f * Hash(I, 12));
			const FVector At = Center + D * (RadiusCm * Out);
			const float Tall = I == 0 ? 1.f + 0.45f * M : FMath::Lerp(0.6f, 1.05f, Hash(I, 13));
			if (bArc)
			{
				FBSVfxSpike P;
				P.Base = At;
				P.Dir = (UpZ + D * (0.45f * Out)).GetSafeNormal();
				P.HeightCm = Tall * 150.f;
				P.WidthCm = I == 0 ? 16.f : 8.f;
				P.Rise = 0.04f;
				P.Hold = 0.07f + 0.04f * Hash(I, 14);
				P.Fall = 0.1f;
				P.DelayS = 0.05f * Out;
				P.Energy = 3.f;
				P.Color = Mix(Kind.Color, Kind.Hot, I == 0 ? 0.7f : 0.3f);
				// L'éclair est brisé : tronçons de travers, de plus en plus fins vers le haut
				const int32 Parts = I == 0 ? 5 : 3;
				P.HeightCm /= static_cast<float>(Parts);
				const FVector Heading = P.Dir, Across = Yaw(D, 90.f);
				for (int32 J = 0; J < Parts; ++J)
				{
					P.Dir = (Heading + Across * ((J % 2 == 0 ? 0.5f : -0.5f) * FMath::Lerp(0.5f, 1.3f, Hash(I * 7 + J, 15)))).GetSafeNormal();
					Sim.Add(P);
					P.Base = P.Base + P.Dir * static_cast<double>(P.HeightCm * 0.94f);
					P.WidthCm *= 0.88f;
				}
			}
			else
			{
				Tongue(Sim, R, At, Tall, Tall * 0.22f, 0.45f, 2.4f, D * (0.25f * Out), 0.06f * Out);
			}
		}
		Flare(Sim, Cfg, Center + UpZ * 60.0, Mix(Kind.Hot, Kind.Color, 0.3f), 0.8f + 0.4f * M);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(8.f + 6.f * M, 0.8f), Center + UpZ * 25.0, UpZ, Mix(Kind.Hot, Kind.Color, 0.4f));
		Sim.Burst(Cfg.Bursts.Debris, Emit(3.f + 2.f * M, 0.8f), Center + UpZ * 10.0, UpZ, Cfg.Stone);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f + M, 1.f, 0.7f, 0.9f, 0.7f, RadiusCm * 0.4f), Center + UpZ * 20.0, UpZ, Cfg.Soot);
		Light(Sim, Center + UpZ * 80.0, Kind.Color, Kind.LightEnergy * 1.6f, RadiusCm * 2.2f, 0.28f);
	}

	FBSVfxZone MakeZone(const FBSVfxZoneKind& Kind, int32 Id, const FVector& Center, float RadiusCm, float DurationS)
	{
		FBSVfxZone Z;
		Z.Id = Id;
		Z.Kind = Kind;
		Z.At = Center;
		Z.A = RadiusCm;
		Z.Duration = DurationS;
		return Z;
	}

	FBSVfxZone SevereSeal(const FBSVfxConfig& Cfg, int32 Id, const FVector& Center, float RadiusCm)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		FBSVfxZone Z;
		Z.Id = Id;
		Z.Kind = Cfg.Fire;
		Z.Kind.Color = Cfg.SevereRamp.Body;
		Z.Kind.LightEnergy = S.N(TEXT("seal_light.energy"));
		Z.Kind.LightRangeMult = S.N(TEXT("seal_light.range_mult"));
		Z.Kind.LightHeightM = S.N(TEXT("seal_light.height"));
		Z.Kind.Flicker = S.N(TEXT("seal_light.flicker"));
		Z.Kind.FlickerHz = S.N(TEXT("seal_light.flicker_hz"));
		Z.Kind.DeathS = S.N(TEXT("seal_light.fade_s"));
		Z.At = Center;
		Z.A = RadiusCm;
		// Flammes basses entre deux pulsations : on doit voir les ennemis dans le Sceau
		for (FBSVfxZoneLayer& L : Z.Kind.Layers)
		{
			L.Tall *= 0.6f;
			L.PerM2 *= 0.7f;
		}
		return Z;
	}

	void SevereSealPulse(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 ZoneId, const FVector& Center, float RadiusCm)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Severe;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		Sim.KickZone(ZoneId);
		Sim.FloorZ = static_cast<float>(Center.Z);
		const float Tall = S.N(TEXT("aaa.seal.pulse_height_mult"));
		const int32 N = S.I(TEXT("seal.pulse_flames"));
		const int32 Seed = Sim.GetTongues().Num() * 13 + FMath::RoundToInt(static_cast<float>(Center.X));
		for (int32 I = 0; I < N; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 360.f * Hash(Seed + I, 0));
			const float H = FMath::Lerp(0.9f, 1.6f, Hash(Seed + I, 2)) * Tall * 0.7f;
			Tongue(Sim, R, Center + D * (RadiusCm * FMath::Sqrt(Hash(Seed + I, 1)) * 0.8f), H, H * 0.2f, 0.42f, 2.6f, D * 0.15);
		}
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("seal.pulse_embers")), 1.f, 1.f, 1.f, 1.f, RadiusCm * 0.6f), Center + UpZ * 20.0, UpZ, R.Body);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(8.f, 0.7f), Center + UpZ * 20.0, UpZ, Mix(R.Core, R.Body, 0.4f));
	}

	void SevereOmen(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, float Seconds)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		// Braises et flammèches de plus en plus serrées jusqu'à l'impact : la zone se lit sans aplat ni anneau
		const int32 Beats = FMath::Clamp(FMath::RoundToInt(Seconds / 0.08f), 2, 10);
		for (int32 I = 0; I < Beats; ++I)
		{
			const float K = static_cast<float>(I) / static_cast<float>(Beats);
			Sim.Burst(Cfg.Bursts.Embers, Emit(2.f + 4.f * K, 0.8f + K, 1.f, 0.6f, 1.f, RadiusCm, Seconds * K), Center + UpZ * 10.0, UpZ, Cfg.SevereRamp.Body);
			const FVector D = Yaw(FVector(1, 0, 0), 137.5f * static_cast<float>(I));
			Tongue(Sim, Cfg.SevereRamp, Center + D * (RadiusCm * 0.85f), 0.45f + 0.35f * K, 0.1f, 0.35f, 1.6f, FVector::ZeroVector, Seconds * K, 0, SevereOmenMark);
		}
	}

	void SevereCast(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, bool bFinisher, bool bShaped, const FVector* Palm)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		const FVector F = Flat(Dir);
		Sim.FloorZ = static_cast<float>(Feet.Z);
		if (!bFinisher)
		{
			// Palm : la vraie paume ; la flamme y naît et s'étire vers la cible, assez haute pour dépasser de l'épaule, vue de dos
			const FVector Hand = Palm ? *Palm + UpZ * 12.0 + F * 10.0 : Feet + UpZ * 120.0 + F * 55.0;
			const float Tall = S.N(TEXT("aaa.flick.height")) * (Palm ? 1.35f : 1.f);
			// Les lames d'une transformation remplacent ses flammes (Vfx/BSBuildForms)
			if (!bShaped) { Tongue(Sim, R, Hand - UpZ * 25.0, Tall, (Palm ? 0.19f : 0.14f) * Cfg.SevereHeavy.Girth, 0.26f, 2.2f, F * 0.9); }
			Sim.Burst(Cfg.Bursts.Embers, Emit(4.f, 1.5f), Hand, F + UpZ * 0.4, Mix(R.Body, R.Core, 0.3f));
			return;
		}
		// Les deux bras s'abattent : une flamme par main, née devant elle et chassée vers la cible : de dos, les bras se lisent
		const FVector Chest = Feet + UpZ * (S.N(TEXT("aaa.split_cast.height")) * CmPerM);
		const FVector Side = Yaw(F, 90.f);
		for (int32 K = -1; K <= 1; K += 2)
		{
			const FVector Out = Side * static_cast<float>(K);
			const FVector Hand = Chest + Out * (S.N(TEXT("aaa.split_cast.reach")) * CmPerM);
			if (!bShaped) { Tongue(Sim, R, Hand - UpZ * 20.0 + F * 70.0, S.N(TEXT("aaa.split_cast.flame_height")) * 0.5f, 0.09f * Cfg.SevereHeavy.Girth, 0.18f, 1.4f, F * 1.8 + Out * 0.2); }
			Sim.Burst(Cfg.Bursts.Embers, Emit(6.f, 1.6f), Hand, F + Out * 0.35 + UpZ * 0.3, Mix(R.Body, R.Core, 0.3f));
		}
		Flare(Sim, Cfg, Chest + F * 130.0, R.Core, S.N(TEXT("aaa.split_cast.flare_size")) * 0.6f);
		if (Cfg.SevereHeavy.Body > 0.f && !bShaped) { SevereBody(Sim, Cfg, Chest + F * 150.0, F, 0.75f); }
	}

	void SevereSplit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		const FVector F = Flat(Dir);
		for (int32 K = -1; K <= 1; K += 2)
		{
			const FVector Out = Yaw(F, 90.f * static_cast<float>(K));
			FBSVfxBlade B = BladeFrom(S, TEXT("aaa.split"), R, At + UpZ * 40.0, Out, S.N(TEXT("aaa.split.radius")), S.N(TEXT("aaa.split.half_deg")));
			B.Side = static_cast<float>(K);
			B.TiltDeg = S.N(TEXT("aaa.split.tilt_deg")) * static_cast<float>(K);
			Sim.Add(B);
			Tongue(Sim, R, At + Out * 60.0 - UpZ * 60.0, S.N(TEXT("aaa.split.flame_height")) * 0.75f, S.N(TEXT("aaa.split.flame_height")) * 0.15f * Cfg.SevereHeavy.Girth, 0.45f, 2.6f, Out * 0.3);
		}
		Flare(Sim, Cfg, At + UpZ * 40.0, R.Core, S.N(TEXT("aaa.split.flare_size")));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("aaa.split.sparks"))), At, UpZ, R.Core);
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("aaa.split.embers"))), At, UpZ, R.Body);
		Light(Sim, At + UpZ * 60.0, R.Body, S.N(TEXT("aaa.split.light_energy")), 500.f, 0.2f);
	}

	void SevereDash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		const FVector F = Flat(Dir);
		Sim.FloorZ = static_cast<float>(Feet.Z);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(3.f, 0.8f, 0.6f, 0.8f, 0.8f, 35.f), Feet - F * 40.0 + UpZ * 20.0, UpZ * 0.5 - F, R.Dust);
		Sim.Burst(Cfg.Bursts.Embers, Emit(14.f, 1.f, 1.f, 0.8f, 1.f, 40.f), Feet + UpZ * 40.0, UpZ - F, R.Body);
		const FVector Side = Yaw(F, 90.f);
		for (int32 K = -1; K <= 1; K += 2)
		{
			Tongue(Sim, R, Feet + Side * (25.0 * K), S.N(TEXT("aaa.dash.flame_height")), 0.17f, 0.35f, 2.2f, F * -0.7);
		}
	}

	void SevereComet(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float LengthCm)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		const FVector F = Flat(Dir);
		const FVector From = Feet + UpZ * 95.0;
		Spear(Sim, R, From - F * 40.0, F, LengthCm * S.N(TEXT("aaa.comet.length_ratio")) + 60.f, S.N(TEXT("aaa.comet.width")) * Cfg.SevereHeavy.Girth, S.N(TEXT("aaa.comet.life_s")), S.N(TEXT("aaa.comet.energy")) * 1.3f, S.N(TEXT("aaa.comet.sweep_part")));
		Tongue(Sim, R, Feet - F * 30.0, 0.9f, 0.18f, 0.3f, 2.2f, F * -0.8);
		for (int32 J = 0; J < 3; ++J)
		{
			Sim.Burst(Cfg.Bursts.Embers, Emit(5.f, 1.2f), From + F * (LengthCm * (static_cast<float>(J) + 0.5f) / 3.f), UpZ, R.Body);
		}
		Light(Sim, From + F * (LengthCm * 0.5f), R.Body, S.N(TEXT("aaa.comet.light_energy")), FMath::Max(LengthCm, 300.f), 0.18f);
	}

	void SevereLift(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Ground, bool bLanding)
	{
		Sim.FloorZ = static_cast<float>(Ground.Z);
		Sim.Burst(Cfg.Bursts.Embers, Emit(bLanding ? 10.f : 16.f, 0.9f, 1.f, 0.9f, 1.f, 50.f), Ground + UpZ * 10.0, UpZ, Cfg.SevereRamp.Body);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 0.8f, 0.6f, 0.7f, 0.8f, 40.f), Ground + UpZ * 15.0, UpZ, Cfg.SevereRamp.Dust);
	}

	void SevereBoltHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		const FVector At = Feet + UpZ * 90.0;
		const float H = S.N(TEXT("aaa.bolt_hit.height"));
		Tongue(Sim, R, At - UpZ * 60.0, H, H * 0.2f, S.N(TEXT("aaa.bolt_hit.life_s")), 2.4f);
		Sim.Burst(Cfg.Bursts.Embers, Emit(8.f, 1.1f, 1.f, 0.7f), At, UpZ, R.Body);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(6.f, 0.9f), At, UpZ, Mix(R.Core, R.Body, 0.3f));
		Flare(Sim, Cfg, At, R.Core, S.N(TEXT("aaa.bolt_hit.flare_size")));
	}

	void SevereHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, bool bFinisher)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		const FVector F = Flat(Dir);
		Tongue(Sim, R, At - UpZ * 55.0, S.N(TEXT("aaa.hit.height")) * (bFinisher ? 1.3f : 1.f), 0.16f * Cfg.SevereHeavy.Girth, 0.32f, 2.3f, F * 0.6);
		if (bFinisher && Cfg.SevereHeavy.Body > 0.f) { SevereBody(Sim, Cfg, At, F, 1.9f); }
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("aaa.hit.embers")), 1.3f), At, F + UpZ, Mix(R.Body, R.Core, 0.3f));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(bFinisher ? 12.f : 7.f, 0.9f), At, F + UpZ * 0.45, R.Core);
		Flare(Sim, Cfg, At, R.Core, bFinisher ? 1.4f : 0.9f);
	}

	void SevereFan(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand, const FVector& Origin, const FVector& Dir, float SpreadDeg, float Ratio, int32 Count)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		const FBSVfxSheet& Charge = Cfg.SevereCharge;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		const FVector F = Flat(Dir);
		// Une gerbe née dans la main : une langue par éclat et une entre deux, dans le plan de leur trajectoire
		const FVector End = Origin + F * (S.N(TEXT("aaa.fan.radius")) * CmPerM * FMath::Lerp(0.8f, 1.f, Ratio));
		const FVector Path = End - Hand;
		const FVector Axis = Path.GetSafeNormal();
		const int32 N = FMath::Clamp(Count, 3, 7); // des langues séparées : l'éventail se lit de dos
		for (int32 I = 0; I < N; ++I)
		{
			const float A = N > 1 ? SpreadDeg * (static_cast<float>(I) / static_cast<float>(N - 1) - 0.5f) : 0.f;
			// La flamme s'ouvre plus large que les éclats et se dresse au centre : une main de feu
			const float Off = N > 1 ? 2.f * static_cast<float>(I) / static_cast<float>(N - 1) - 1.f : 0.f;
			const FVector D = (Yaw(F, A * 1.9f) + UpZ * static_cast<double>(Axis.Z + 0.35f * (1.f - Off * Off))).GetSafeNormal();
			const float Big = I % 2 == 0 ? 2.2f : 1.6f;
			Tongue(Sim, R, Hand + D * (Charge.N(TEXT("launch_flame_ahead")) * CmPerM), FMath::Lerp(0.8f, 1.2f, Ratio) * Big * Charge.N(TEXT("launch_flame_height")), 0.085f * Big * Cfg.SevereHeavy.Girth, 0.2f + 0.12f * Hash(I, 57), 1.15f, D * 2.4 + Yaw(F, 90.f) * static_cast<double>(1.1f * Off), 0.045f * FMath::Abs(A) / FMath::Max(SpreadDeg * 0.5f, 1.f));
			// La gerbe s'éteint en braises qui filent plus loin : elle avance, elle ne s'arrête pas net
			Sim.Burst(Cfg.Bursts.Embers, Emit(2.f, 1.4f, 1.f, 0.9f, 1.f, 12.f, 0.1f), Hand + D * (Path.Size() * 0.6), D, R.Body);
		}
		// L'éclat et les étincelles du départ sont dans la main (SevereChargeLaunch)
		Light(Sim, Hand + Path * 0.6, R.Body, 1.8f + Ratio, 400.f, 0.14f);
	}

	FVector SevereChargeHand(const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Facing)
	{
		const FBSVfxSheet& S = Cfg.SevereCharge;
		const FVector F = Flat(Facing);
		return Feet + UpZ * (S.N(TEXT("hand_up")) * CmPerM) + FVector(-F.Y, F.X, 0.0) * (S.N(TEXT("hand_side")) * CmPerM) + F * (S.N(TEXT("hand_ahead")) * CmPerM);
	}

	void SevereChargeBeat(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand, float Ratio)
	{
		const FBSVfxSignal Signal(Sim);
		const FBSVfxSheet& S = Cfg.SevereCharge;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		const float K = FMath::Clamp(Ratio, 0.f, 1.f);
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("embers")) + static_cast<float>(FMath::FloorToInt(K * S.N(TEXT("embers_gain")))), S.N(TEXT("ember_speed")), 1.f, S.N(TEXT("ember_life"))),
			Hand, UpZ, Mix(R.Body, R.Core, 0.25f));
	}

	void SevereChargeHold(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand, const FVector& Facing, float Ratio, int32 Shards, float TimeS, float FullAgeS)
	{
		const FBSVfxSignal Signal(Sim);
		if (Ratio < 0.f)
		{
			return;
		}
		const FBSVfxSheet& S = Cfg.SevereCharge;
		const float K = FMath::Clamp(Ratio, 0.f, 1.f);
		const bool bFull = Ratio >= 1.f;
		const float Beat = bFull ? 1.f + S.N(TEXT("full_beat")) * FMath::Sin(Wrap(TimeS * S.N(TEXT("full_beat_hz")), 1.f) * 2.f * PI) : 1.f;
		const float Size = ChargePart(S, TEXT("shard_size"), K) * CmPerM * (bFull ? S.N(TEXT("full_size")) * Beat : 1.f);
		const float Reach = ChargePart(S, TEXT("shard_reach"), K) * CmPerM * (bFull ? S.N(TEXT("full_reach")) : 1.f);
		const FVector F = Flat(Facing);
		const FVector Side(-F.Y, F.X, 0.0);
		const int32 N = FMath::Clamp(Shards, 1, 9);
		// Flammes de la main : figées au milieu de leur vie, elles dansent encore (l'âge boucle sur un tour entier, sans saut)
		FBSVfxTongue T;
		T.Ramp = Cfg.SevereRamp;
		T.Base = Hand;
		T.Life = 100.f;
		T.Age = 35.f + Wrap(TimeS, 2.f * PI);
		T.RadiusCm = ChargePart(S, TEXT("flame_width"), K) * CmPerM;
		T.Energy = ChargePart(S, TEXT("flame_energy"), K);
		if (bFull && FullAgeS >= 0.f && FullAgeS < S.N(TEXT("full_flame_life_s")))
		{
			// La grande flamme de Godot, au moment où la charge devient pleine
			FBSVfxTongue Big = T;
			Big.Base = Hand - UpZ * (S.N(TEXT("full_flame_drop")) * CmPerM);
			Big.HeightCm = S.N(TEXT("full_flame_height")) * CmPerM;
			Big.RadiusCm = S.N(TEXT("full_flame_width")) * CmPerM;
			Big.Life = S.N(TEXT("full_flame_life_s"));
			Big.Age = FullAgeS;
			Big.Energy = S.N(TEXT("full_flame_energy"));
			Sim.Hold(Big);
		}
		for (int32 I = 0; I < N; ++I)
		{
			const float A = ChargeAngle(S, K, I, N);
			FBSVfxBlade B;
			B.Ramp = Cfg.SevereRamp;
			// Lame dressée dans l'axe de son départ, ventre vers l'extérieur : l'éventail reste ajouré même à cinq éclats
			const float Belly = A < 0.f ? -1.f : 1.f;
			B.Dir = (Side * FMath::Cos(A) - UpZ * FMath::Sin(A)) * Belly;
			B.Center = Hand + (UpZ * FMath::Cos(A) + Side * FMath::Sin(A)) * Reach - B.Dir * Size;
			B.R0 = B.R1 = Size;
			B.HalfDeg = S.N(TEXT("shard_half_deg"));
			B.WidthCm = Size * S.N(TEXT("shard_width"));
			B.ThickCm = Size * S.N(TEXT("shard_thickness"));
			B.Energy = bFull ? S.N(TEXT("full_energy")) : ChargePart(S, TEXT("shard_energy"), K);
			B.TiltDeg = TiltAcross(B.Dir, F);
			B.Seed = I + 3;
			Sim.Hold(B);
			T.HeightCm = ChargePart(S, TEXT("flame_height"), K) * CmPerM * FMath::Cos(A);
			T.Lean = Side * FMath::Tan(A);
			T.Seed = I + 1;
			Sim.Hold(T);
		}
	}

	void SevereChargeMark(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand, bool bFull)
	{
		const FBSVfxSignal Signal(Sim);
		const FBSVfxSheet& S = Cfg.SevereCharge;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		Flare(Sim, Cfg, Hand, R.Core, S.N(bFull ? TEXT("full_flare") : TEXT("ready_flare")));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(bFull ? TEXT("full_sparks") : TEXT("ready_sparks")), S.N(TEXT("spark_speed"))), Hand, UpZ, Mix(R.Core, R.Body, 0.3f));
		Light(Sim, Hand, R.Body, S.N(bFull ? TEXT("full_light") : TEXT("ready_light")), S.N(TEXT("light_range")) * CmPerM, S.N(TEXT("light_life_s")));
	}

	void SevereChargeLaunch(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand, const FVector& Dir)
	{
		const FBSVfxSheet& S = Cfg.SevereCharge;
		const FVector F = Flat(Dir);
		// Le départ tire vers la cible : deux traits de feu et un éclat court, pas une boule blanche
		Flare(Sim, Cfg, Hand, Mix(Cfg.SevereRamp.Core, Cfg.SevereRamp.Body, 0.5f), S.N(TEXT("launch_flare")) * 0.55f);
		for (int32 I = 0; I < 2; ++I)
		{
			Spear(Sim, Cfg.SevereRamp, Hand + F * 15.0, (Yaw(F, I == 0 ? -7.f : 7.f) + UpZ * (I == 0 ? 0.05 : -0.04)).GetSafeNormal(), I == 0 ? 190.f : 130.f, 0.16f, 0.16f, 1.8f, 0.25f);
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("launch_sparks")), S.N(TEXT("launch_speed"))), Hand, F, Cfg.SevereRamp.Core);
	}

	FVector SevereFanPath(const FBSVfxConfig& Cfg, const FVector& At, const FVector& From, const FVector& Hand)
	{
		const float Join = FMath::Max(Cfg.SevereCharge.N(TEXT("launch_join")) * CmPerM, 1.f);
		const float Left = 1.f - FMath::Clamp(static_cast<float>((At - From).Size()) / Join, 0.f, 1.f);
		return At + (Hand - From) * static_cast<double>(Left * Left * (3.f - 2.f * Left));
	}

	void SevereChargeCancel(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.SevereCharge;
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("cancel_embers")), S.N(TEXT("cancel_speed")), 1.f, S.N(TEXT("cancel_life"))), Hand, UpZ, Cfg.SevereRamp.Body);
	}

	void SevereCrown(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Facing, float Seconds)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		const FBSVfxRamp& R = Cfg.SevereRamp;
		const FVector F = Flat(Facing);
		Sim.FloorZ = static_cast<float>(Feet.Z);
		// Couronne penchée vers la caméra (derrière elle) : l'arrière descend, l'avant monte
		const FVector Top = Feet + UpZ * (S.N(TEXT("aaa.crown.height")) * CmPerM);
		const float Slope = FMath::Tan(FMath::DegreesToRadians(S.N(TEXT("aaa.crown.tilt_deg"))));
		const float R0 = S.N(TEXT("aaa.crown.radius")) * CmPerM;
		const float Life = Seconds + S.N(TEXT("aaa.crown.linger_s"));
		const int32 N = S.I(TEXT("aaa.crown.spikes"));
		for (int32 I = 0; I < N; ++I)
		{
			const FVector D = Yaw(F, 360.f * static_cast<float>(I) / static_cast<float>(FMath::Max(N, 1)));
			const double Ahead = FVector::DotProduct(D, F);
			const float H = S.N(TEXT("aaa.crown.spike_height")) * FMath::Lerp(0.7f, 1.35f, Hash(I + 5, 7)) * (I % 2 == 0 ? 1.15f : 0.85f);
			Tongue(Sim, R, Top + D * R0 + UpZ * (Ahead * R0 * Slope), H, H * 0.17f, Life, 2.6f, D * 0.25, Seconds * 0.05f * static_cast<float>(I % 3),
				0, SevereCrownMark);
		}
		const int32 Pyre = S.I(TEXT("aaa.crown.pyre_flames"));
		for (int32 I = 0; I < Pyre; ++I)
		{
			const FVector D = Yaw(F, 360.f * (static_cast<float>(I) + 0.5f * Hash(I + 9, 0)) / static_cast<float>(FMath::Max(Pyre, 1)) + 45.f);
			const float H = S.N(TEXT("aaa.crown.pyre_height")) * FMath::Lerp(0.8f, 1.2f, Hash(I + 9, 2));
			Tongue(Sim, R, Feet + D * (S.N(TEXT("aaa.crown.pyre_radius")) * CmPerM), H, H * 0.18f, FMath::Max(Seconds * 0.9f, 0.3f), 2.2f, D * -0.35,
				Seconds * 0.6f * static_cast<float>(I) / static_cast<float>(FMath::Max(Pyre, 1)), 0, SevereCrownMark);
		}
		Sim.Burst(Cfg.Bursts.Embers, Emit(20.f, 1.4f, 1.f, 1.2f, 1.f, 90.f), Feet + UpZ * 60.0, UpZ, Mix(R.Body, R.Core, 0.3f));
		Flare(Sim, Cfg, Top, R.Core, S.N(TEXT("aaa.crown.flare_size")));
		Light(Sim, Feet + UpZ * 200.0, R.Body, 2.4f, 600.f, Seconds + 0.1f, Seconds * 0.7f);
	}

	void SevereWave(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Ground, const FVector& Dir, float ReachCm, float HalfAngleDeg, float WaveS, bool bEcho)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		FBSVfxRamp R = Cfg.SevereRamp;
		R.Core = Mix(R.Core, R.Body, 0.5f); // un mur de flammes se superpose : des cœurs clairs y feraient un aplat blanc
		const FVector F = Flat(Dir);
		const float Force = bEcho ? 0.7f : 1.f;
		Sim.FloorZ = static_cast<float>(Ground.Z);
		// Le départ est déjà du feu : une gerbe couchée vers l'avant, aucun croissant lisse au-dessus de la tête
		for (int32 I = 0; I < 5; ++I)
		{
			const FVector D = Yaw(F, HalfAngleDeg * (static_cast<float>(I) / 2.f - 1.f));
			Tongue(Sim, R, Ground + D * 90.0 + UpZ * 20.0, 1.1f * Force, 0.16f, 0.2f + 0.08f * Hash(I, 58), 1.6f * Force, D * 2.0, 0.f, 0, SevereWaveMark);
		}
		// Front de flammes tous les « front_step » mètres jusqu'à la portée exacte
		const int32 Rows = FMath::Clamp(FMath::CeilToInt(ReachCm / CmPerM / FMath::Max(S.N(TEXT("ultimate.front_step")), 0.5f)), 2, 8);
		const int32 Wide = S.I(TEXT("aaa.front.count"));
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			const float K = static_cast<float>(Row + 1) / static_cast<float>(Rows);
			const float At = ReachCm * K;
			const float Delay = WaveS * K;
			for (int32 I = 0; I < Wide; ++I)
			{
				const float T = (static_cast<float>(I) + 0.25f + 0.5f * Hash(Row * 17 + I, 3)) / static_cast<float>(Wide);
				const FVector D = Yaw(F, FMath::Lerp(-HalfAngleDeg, HalfAngleDeg, T));
				// Plus basse au centre : le joueur voit ce que la vague touche ; les flancs montent et ferment le cadre. Près d'elle, le centre reste au ras du sol
				const float H = FMath::Lerp(Row * 2 < Rows ? 0.45f : 0.85f, 2.1f, FMath::Abs(T - 0.5f) * 2.f) * S.N(TEXT("aaa.front.height")) * Force;
				Tongue(Sim, R, Ground + D * (At * FMath::Lerp(0.92f, 1.f, Hash(Row * 17 + I, 4))), H, H * 0.17f, S.N(TEXT("aaa.front.life_s")) * FMath::Lerp(0.6f, 1.f, K), FMath::Lerp(1.5f, 2.6f, FMath::Abs(T - 0.5f) * 2.f) * Force, D * S.N(TEXT("aaa.front.lean")), Delay, 0, SevereWaveMark);
			}
			Sim.Burst(Cfg.Bursts.Embers, Emit(6.f, 1.6f, 1.f, 1.f, 1.f, At * 0.4f, Delay), Ground + F * At + UpZ * 60.0, F + UpZ, Mix(R.Body, R.Core, 0.3f));
			Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 1.f, 0.9f, 1.f, 0.7f, At * 0.3f, Delay + 0.08f), Ground + F * At + UpZ * 40.0, UpZ, Cfg.Soot);
			if (Row % 2 == 0)
			{
				Light(Sim, Ground + F * At + UpZ * 90.0, R.Body, S.N(TEXT("aaa.release.light_energy")) * Force, 700.f, 0.3f, 0.04f, Delay);
			}
		}
		Flare(Sim, Cfg, Ground + UpZ * 110.0, R.Body, 0.5f * S.N(TEXT("aaa.release.flare_size")) * Force);
		if (Cfg.SevereHeavy.Ultimate > 0.f) { SevereCrownWave(Sim, Cfg, Ground, F, ReachCm, HalfAngleDeg, WaveS, Force); }
	}

	void SevereCrescent(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& At, const FVector& Heading, float Size, bool bFlying, bool bBurning, float TimeS, float Edge)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		FBSVfxBlade B;
		B.Ramp = Cfg.SevereRamp;
		B.Ramp.Core = S.Color(TEXT("aaa.blade.edge_color"));
		B.HalfDeg = S.N(TEXT("aaa.blade.half_deg"));
		B.ThickCm = S.N(TEXT("aaa.blade.thickness")) * CmPerM * Size;
		B.WidthCm = S.N(TEXT("aaa.blade.width")) * CmPerM * Size;
		B.Energy = S.N(TEXT("aaa.blade.energy")) * (bBurning ? 1.5f : 1.f);
		const float Radius = S.N(TEXT("aaa.blade.radius")) * CmPerM * Size * (bFlying ? 0.75f : 0.5f);
		B.R0 = B.R1 = Radius;
		const FVector F = Flat(Heading);
		if (bFlying)
		{
			B.Dir = Yaw(F, FMath::RadiansToDegrees(Wrap(TimeS * S.N(TEXT("aaa.blade.spin")) + static_cast<float>(Key % 7), 2.f * PI)));
			B.TiltDeg = 0.f;
			B.Center = At;
			B.WidthCm *= 0.7f; // en vol il passe devant elle : plus fin, il laisse voir la main qui le lance
			B.Energy *= 0.8f;
		}
		else
		{
			// En orbite : dressé, dos vers elle, il flotte comme une lame au fourreau
			B.Dir = F;
			B.TiltDeg = S.N(TEXT("aaa.blade.tilt_deg"));
			B.Center = At - F * (Radius * 0.6f);
			B.WidthCm *= 0.6f;
			B.Energy *= 0.7f;
			if (Edge >= 0.f)
			{
				// Ennemi à la bonne distance : le seul tranchant s'allume, un filet, sans le feu de la charge
				B.WidthCm *= 0.45f;
				B.Energy *= 1.6f * Edge;
			}
		}
		B.Seed = Key;
		Sim.Hold(B);
		if (bFlying)
		{
			Sim.FeedTrail(Key, At, S.N(TEXT("aaa.crescent_trail.radius")) * CmPerM * (bBurning ? 1.6f : 1.f), 0.22f, 1.8f, Cfg.SevereRamp);
		}
	}

	void SevereBolt(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& At, const FVector& Heading)
	{
		const FBSVfxSheet& S = Cfg.Severe;
		FBSVfxBlade B;
		B.Ramp = Cfg.SevereRamp;
		const float Scale = S.N(TEXT("aaa.bolt.blade_scale"));
		B.R0 = B.R1 = S.N(TEXT("aaa.blade.radius")) * CmPerM * Scale;
		B.HalfDeg = 55.f;
		B.WidthCm = S.N(TEXT("aaa.blade.width")) * CmPerM * Scale;
		B.ThickCm = S.N(TEXT("aaa.blade.thickness")) * CmPerM * Scale;
		B.Dir = Heading;
		B.TiltDeg = 90.f; // dressée face à la course
		B.Center = At - Heading * B.R0;
		B.Energy = 2.4f;
		B.Seed = Key;
		Sim.Hold(B);
		Sim.FeedTrail(Key, At, S.N(TEXT("aaa.bolt.trail_radius")) * CmPerM, 0.2f, 2.2f, Cfg.SevereRamp);
	}

	// --- Brèche -----------------------------------------------------------------------------------------------------

	void BrecheSwing(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, int32 Step, bool bShaped)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		const FVector F = Flat(Dir);
		const bool bBoth = Step >= 2;
		for (int32 K = -1; K <= 1; K += 2)
		{
			if (!bBoth && K != (Step == 1 ? -1 : 1))
			{
				continue;
			}
			// Un pan de rempart balayé : des dalles se dressent l'une après l'autre, un fil d'ivoire allumé sur leur tranche
			const float Side = static_cast<float>(K);
			FBSVfxBlade B = BladeFrom(S, TEXT("aaa.arc"), RampartEdge(Cfg), Feet + UpZ * (S.N(TEXT("aaa.arc.height")) * CmPerM), Yaw(F, Side * S.N(TEXT("aaa.arc.yaw_deg"))),
				S.N(TEXT("aaa.arc.radius")) * (bBoth ? 1.15f : 1.f), S.N(TEXT("aaa.arc.half_deg")));
			B.Side = -Side;
			B.TiltDeg = Side * S.N(TEXT("aaa.arc.tilt_deg"));
			B.WidthCm *= 0.42f;
			B.ThickCm *= 0.5f;
			// Une transformation dresse sa propre pierre (Vfx/BSBuildForms) : ni dalles ni éboulis par-dessus
			if (!bShaped) { RampartArc(Sim, Cfg, B, bBoth ? 10 : 8, bBoth ? 84.f : 74.f, 0.06f, 17 * Step + K); }
			// Le sol suit le balayage : la pierre du coup vient de la dalle, elle ne flotte pas
			const int32 Roots = bShaped ? 0 : bBoth ? 6 : 5;
			for (int32 I = 0; I < Roots; ++I)
			{
				const float T = (static_cast<float>(I) + 0.4f + 0.4f * Hash(I + Step, 196)) / static_cast<float>(Roots);
				const FVector Out = Yaw(F, Side * FMath::Lerp(74.f, -12.f, T));
				FBSVfxSpike Root;
				Root.Base = Feet + Out * static_cast<double>(FMath::Lerp(135.f, 190.f, Hash(I + Step, 197)));
				Root.Dir = (UpZ + Yaw(Out, -Side * 90.f) * 0.75 + Out * 0.2).GetSafeNormal();
				Root.HeightCm = FMath::Lerp(52.f, 118.f, T) * FMath::Lerp(0.8f, 1.15f, Hash(I + Step, 198)); // le coup prend du poids en finissant
				Root.WidthCm = Root.HeightCm * 0.75f;
				Root.Rise = 0.04f;
				Root.Hold = 0.08f;
				Root.Fall = 0.18f;
				Root.DelayS = 0.09f * T;
				Root.bSolid = true;
				Root.Color = RampartStone(Cfg, I + 5 * Step);
				Root.Seed = I + 9 * Step + K + 1;
				Sim.Add(Root);
				if (I >= Roots - 2) { RampartGlint(Sim, B.Ramp, Root, Out); }
			}
			// L'élan : trois bouffées couchées dans le sens du balayage, en retard sur la pierre
			for (int32 I = 0; I < 3; ++I)
			{
				const FVector Out = Yaw(F, Side * FMath::Lerp(62.f, -8.f, static_cast<float>(I) * 0.5f));
				Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 2.6f, 0.42f, 0.5f, 0.7f, 12.f, 0.02f + 0.035f * static_cast<float>(I)), Feet + UpZ * 85.0 + Out * 150.0, Yaw(Out, -Side * 80.f) + UpZ * 0.1, Cfg.BrecheRamp.Dust);
			}
			Sim.Burst(Cfg.Bursts.Debris, Emit(7.f, 1.1f, 1.f, 1.f, 1.f, 25.f, 0.05f), Feet + UpZ * 90.0 + Yaw(F, Side * 25.f) * 120.0, Yaw(F, -Side * 55.f) + UpZ * 0.35, Cfg.BrecheRamp.Dust);
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("aaa.arc.sparks")), 1.f, 1.f, 1.f, 1.f, 0.f, 0.07f), Feet + UpZ * 115.0 + F * 130.0, F, Cfg.BrecheRamp.Body);
	}

	void BrecheLaunch(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& Dir, bool bSkill)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		const float K = bSkill ? 1.25f : 1.f;
		const FVector F = Flat(Dir);
		const FVector At = From; // déjà à la hauteur du bouclier tenu
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("aaa.rempart.launch_sparks")), 0.8f), At, F + UpZ * 0.2, Cfg.BrecheRamp.Body);
		Flare(Sim, Cfg, At, Mix(Cfg.Gem, Cfg.BrecheRamp.Core, 0.5f), S.N(TEXT("aaa.rempart.launch_flare")) * K);
		FBSVfxBlade B;
		B.Ramp = RampartEdge(Cfg);
		B.R0 = B.R1 = S.N(TEXT("aaa.rempart.bow_radius")) * CmPerM * K;
		B.HalfDeg = S.N(TEXT("aaa.rempart.bow_half_deg"));
		B.WidthCm = S.N(TEXT("aaa.rempart.bow_width")) * CmPerM * K;
		B.ThickCm = S.N(TEXT("aaa.rempart.bow_thickness")) * CmPerM * K;
		B.Center = At - F * (B.R0 * 0.8f);
		B.Dir = F;
		B.TiltDeg = S.N(TEXT("aaa.rempart.bow_roll_deg"));
		B.Side = 0.f;
		B.Life = S.N(TEXT("aaa.rempart.bow_life_s"));
		B.TravelCm = 260.f;
		B.TravelS = B.Life;
		B.Energy = S.N(TEXT("aaa.rempart.bow_energy")) * 1.1f;
		B.WidthCm *= 0.5f;
		B.ThickCm *= 0.6f;
		// La courbe ne sert que de gabarit : la proue est en pierre, aucun croissant ne flotte devant
		RampartArc(Sim, Cfg, B, 7, 66.f, 0.08f, bSkill ? 91 : 92);
	}

	void BrecheFistTrail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& Fist)
	{
		Sim.FeedTrail(Key, Fist, 9.f, 0.13f, 1.5f, RampartEdge(Cfg));
	}

	void BrecheFist(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Fist, const FVector& Dir, bool bHeavy)
	{
		// Le coup part du poing : un éclat court, de la pierre et de la poussière chassées dans son sens
		const FBSVfxRamp& R = Cfg.BrecheRamp;
		const FVector F = Flat(Dir);
		const float K = bHeavy ? 1.3f : 1.f;
		Flare(Sim, Cfg, Fist, R.Core, 0.7f * K);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(8.f * K, 1.f), Fist, F + UpZ * 0.15, R.Body);
		Sim.Burst(Cfg.Bursts.Debris, Emit(4.f * K, 0.8f), Fist, F + UpZ * 0.3, R.Dust);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 1.8f, 0.35f, 0.4f, 0.6f, 8.f), Fist, F, R.Dust);
	}

	void BrecheRempart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& At)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		Sim.FeedTrail(Key, At, S.N(TEXT("aaa.rempart.trail_radius")) * CmPerM, 0.2f, S.N(TEXT("aaa.trail.energy")) * 1.8f, Cfg.BrecheRamp);
	}

	void BrecheWave(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, const FVector& Away, float RadiusCm, float DurS, float Power, float HalfDeg, float Soft)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		const FBSVfxRamp& R = Cfg.BrecheRamp;
		const FVector F = Flat(Away);
		const float P = FMath::Clamp(Power, 0.f, 1.f);
		const float Half = HalfDeg > 0.f ? HalfDeg : S.N(TEXT("aaa.wave.spread_deg"));
		Sim.FloorZ = static_cast<float>(Center.Z);
		const FBSVfxKeepIn Keep(Sim, Center, F, RadiusCm, Half < 80.f ? Half : 180.f);
		const float Spread = FMath::Min(Half, 150.f); // toujours une ouverture : jamais un anneau fermé
		// Le front est un mur de dalles qui se relève trois fois en s'éloignant. La lumière n'existe que sur leur tranche : aucune nappe, aucun croissant
		for (int32 Row = 0; Row < 3; ++Row)
		{
			const float K = Row == 0 ? 0.42f : Row == 1 ? 0.7f : 0.95f;
			const float Ring = RadiusCm * K;
			const int32 Count = FMath::Clamp(FMath::RoundToInt(2.f * FMath::DegreesToRadians(Spread) * Ring / 78.f), 3, 16);
			for (int32 I = 0; I < Count; ++I)
			{
				const int32 Pick = Row * 31 + I + FMath::RoundToInt(RadiusCm);
				if (Row < 2 && Hash(Pick, 85) < 0.3f) { continue; } // rangs brisés
				const FVector D = Yaw(F, FMath::Lerp(-Spread, Spread, (static_cast<float>(I) + 0.5f + 0.5f * (Hash(Pick, 86) - 0.5f)) / static_cast<float>(Count)));
				FBSVfxSpike Wall;
				Wall.Base = Center + D * static_cast<double>(Ring - RadiusCm * 0.05f * Hash(Pick, 87));
				Wall.Dir = (UpZ + D * static_cast<double>(FMath::Lerp(0.35f, 0.8f, Hash(Pick, 88)))).GetSafeNormal(); // penchées vers l'avant, comme poussées
				Wall.HeightCm = S.N(TEXT("wave.spike_height")) * CmPerM * FMath::Lerp(0.42f, 0.85f, K) * FMath::Lerp(0.6f, 1.15f, Hash(Pick, 89)) * FMath::Lerp(0.7f, 1.1f, P) * Soft;
				Wall.WidthCm = Wall.HeightCm * FMath::Lerp(0.6f, 0.95f, Hash(Pick, 82));
				Wall.Rise = 0.05f;
				Wall.Hold = S.N(TEXT("wave.hold_s")) * (0.3f + 0.35f * K);
				Wall.Fall = 0.2f;
				Wall.DelayS = DurS * (1.f - FMath::Pow(1.f - K, 1.f / 3.f)) + 0.02f * Hash(Pick, 81);
				Wall.bSolid = true;
				Wall.Color = RampartStone(Cfg, Pick);
				Wall.Seed = Pick;
				Sim.Fit(Wall);
				Sim.Add(Wall);
				if (Soft < 1.f || I % 2 != 0) { continue; }
				// L'arête d'ivoire monte le long de la dalle et la dépasse d'une pointe
				RampartGlint(Sim, RampartEdge(Cfg), Wall, D);
			}
		}
		// Éclats de pierre et d'ivoire qui se lèvent au passage du front, plus hauts vers le bord
		const float R1M = RadiusCm / CmPerM;
		const int32 Spikes = FMath::Clamp(FMath::RoundToInt(R1M * (Soft < 1.f ? 1.8f : 3.6f)), 5, 20); // côté caméra, deux fois moins
		const int32 Seed = FMath::RoundToInt(static_cast<float>(Center.X + Center.Y * 3.0));
		for (int32 I = 0; I < Spikes; ++I)
		{
			const float K = FMath::Sqrt((static_cast<float>(I) + 0.7f) / static_cast<float>(Spikes));
			const FVector D = Yaw(F, FMath::Lerp(-Spread, Spread, Hash(Seed + I, 1)));
			FBSVfxSpike K1;
			K1.Base = Center + D * (RadiusCm * K * 0.95f);
			K1.Dir = (UpZ + D * 0.45).GetSafeNormal();
			K1.HeightCm = S.N(TEXT("wave.spike_height")) * CmPerM * FMath::Lerp(0.35f, 0.75f, K) * FMath::Lerp(0.7f, 1.2f, Hash(Seed + I, 2)) * FMath::Lerp(0.7f, 1.1f, P);
			K1.WidthCm = K1.HeightCm * (I % 4 != 0 ? 0.62f : 0.2f); // dalles larges, aiguilles fines
			K1.Rise = 0.06f;
			K1.Hold = S.N(TEXT("wave.hold_s")) * 0.6f;
			K1.Fall = 0.2f;
			K1.DelayS = DurS * (1.f - FMath::Pow(1.f - K, 1.f / 3.f));
			K1.bSolid = I % 4 != 0; // une pointe sur quatre en ivoire, la marque de Brèche
			K1.Color = K1.bSolid ? R.Dust : Cfg.Gem;
			K1.Energy = 2.2f;
			Sim.Add(K1);
		}
		const FVector Front = Center + F * FMath::Min(RadiusCm * 0.3f, 100.f);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("aaa.wave.sparks"))), Front + UpZ * 50.0, F + UpZ * 0.6, R.Body);
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("aaa.wave.motes")), 1.2f), Front + UpZ * 60.0, UpZ, Cfg.Gem);
		Sim.Burst(Cfg.Bursts.Debris, Emit(S.N(TEXT("aaa.wave.debris")), 0.9f), Center + UpZ * 30.0, UpZ + F * 0.5, R.Dust);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("aaa.wave.dust")), 1.f + P, 0.5f + R1M * 0.1f, 1.f, 0.8f, RadiusCm * 0.4f), Center + UpZ * 15.0, UpZ + F, R.Dust);
		if (Soft >= 1.f) { Flare(Sim, Cfg, Front + UpZ * 80.0, Mix(R.Body, Cfg.Gem, 0.5f), S.N(TEXT("aaa.wave.flare_size")) * (0.5f + P * 0.35f)); }
		Light(Sim, Center + UpZ * 100.0, R.Body, S.N(TEXT("aaa.wave.light_energy")) * FMath::Lerp(0.7f, 1.3f, P), RadiusCm * 2.f, 0.3f);
	}

	void BrecheHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, bool bHeavy)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		const FBSVfxRamp& R = Cfg.BrecheRamp;
		const FVector F = Flat(Dir);
		const float M = bHeavy ? 1.4f : 1.f;
		const FVector At = Feet + UpZ * (S.N(TEXT("aaa.hit.height")) * CmPerM);
		Sim.FloorZ = static_cast<float>(Feet.Z);
		Flare(Sim, Cfg, At, R.Core, S.N(TEXT("aaa.hit.flare_size")) * M);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("aaa.hit.sparks")) * M), At, F + UpZ * 0.35, R.Body);
		Sim.Burst(Cfg.Bursts.Debris, Emit(S.N(TEXT("aaa.hit.debris")) * M, 0.8f), At - UpZ * 30.0, F + UpZ, R.Dust);
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("aaa.hit.motes"))), At, UpZ, Cfg.Gem);
		Light(Sim, At, R.Body, S.N(TEXT("aaa.hit.light_energy")) * M, 300.f, 0.12f);
		if (bHeavy && Cfg.BrecheHeavy.Body > 0.f)
		{
			// Coup fort : un pan de rempart entier se lève sous la cible, cinq dalles jointives plus hautes qu'elle au milieu
			for (int32 I = 0; I < 5; ++I)
			{
				const float K = static_cast<float>(I) - 2.f;
				const FVector D = Yaw(F, 24.f * K);
				FBSVfxSpike P;
				P.Base = Feet + D * static_cast<double>(125.f - 9.f * FMath::Abs(K));
				P.Dir = (UpZ + D * 0.45).GetSafeNormal();
				P.HeightCm = (205.f - 42.f * FMath::Abs(K)) * FMath::Lerp(0.9f, 1.1f, Hash(I, 351)) * Cfg.BrecheHeavy.Body;
				P.WidthCm = 78.f * Cfg.BrecheHeavy.Body;
				P.Rise = 0.04f;
				P.Hold = 0.12f;
				P.Fall = 0.2f;
				P.DelayS = 0.012f * FMath::Abs(K);
				P.bSolid = true;
				P.Color = RampartStone(Cfg, 350 + I);
				P.Seed = 350 + I;
				Sim.Add(P);
				if (I % 2 == 0) { RampartGlint(Sim, RampartEdge(Cfg), P, D); }
			}
		}
		if (!bHeavy)
		{
			// La force passe dans le sol : dalles qui se lèvent vers l'avant, de plus en plus hautes ; la grande onde d'un coup lourd a son propre événement
			const FBSVfxRamp Gem = RampartEdge(Cfg);
			const float Near = S.N(TEXT("aaa.hit.wave_r0")) * CmPerM, Far = S.N(TEXT("aaa.hit.wave_radius")) * CmPerM, Half = S.N(TEXT("aaa.hit.wave_half_deg"));
			for (int32 I = 0; I < 6; ++I)
			{
				const float T = (static_cast<float>(I) + Hash(I, 201)) / 6.f;
				const FVector D = Yaw(F, Half * 0.9f * (Hash(I, 202) * 2.f - 1.f));
				FBSVfxSpike P;
				P.Base = Feet + D * static_cast<double>(FMath::Lerp(Near, Far, T) * 0.92f);
				P.Dir = (UpZ + D * 0.8).GetSafeNormal();
				P.HeightCm = FMath::Lerp(30.f, 64.f, T);
				P.WidthCm = P.HeightCm * FMath::Lerp(0.6f, 0.95f, Hash(I, 203));
				P.Rise = 0.04f;
				P.Hold = 0.09f;
				P.Fall = 0.18f;
				P.DelayS = 0.06f * T;
				P.bSolid = true;
				P.Color = RampartStone(Cfg, I + 60);
				P.Seed = I + 11;
				Sim.Add(P);
				if (I % 3 == 2) { RampartGlint(Sim, Gem, P, D); }
			}
		}
	}

	void BrecheDisc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, const FVector& Facing, float RadiusCm, float DurS, float Power)
	{
		BrecheWave(Sim, Cfg, Center, Facing, RadiusCm, DurS, Power, 84.f);
		BrecheWave(Sim, Cfg, Center, Facing * -1.0, RadiusCm, DurS, Power * 0.8f, 84.f, 0.5f); // moitié proche de la caméra : elle ne cache pas les ennemis au contact
	}

	void BrecheCitadelWalls(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, const FVector& Facing, float RadiusCm, float DurS)
	{
		const float Power = Cfg.BrecheHeavy.Ultimate;
		if (Power <= 0.f)
		{
			return;
		}
		const FVector F = Flat(Facing);
		const FBSVfxRamp Edge = RampartEdge(Cfg);
		Sim.FloorZ = static_cast<float>(Center.Z);
		const FBSVfxKeepIn Keep(Sim, Center, F, RadiusCm, 180.f);
		// Une porte de citadelle encadre le combat : deux donjons sur les côtés, une ogive de pierre et d'ivoire au-dessus des
		// têtes, puis les murailles qui descendent vers les flancs. Rien derrière elle, rien devant les ennemis
		const auto Raise = [&](float Deg, int32 Way, float SlackDeg, float Tall, float WideCm, float DelayS, float HoldS, int32 Seed)
		{
			// Le pan glisse de quelques degrés vers l'extérieur plutôt que de se baisser devant un ennemi
			FBSVfxSpike Best;
			Best.HeightCm = -1.f;
			for (int32 Try = 0; Try < 5; ++Try)
			{
				const FVector D = Yaw(F, static_cast<float>(Way) * (Deg + SlackDeg * static_cast<float>(Try) / 4.f));
				FBSVfxSpike P;
				P.Base = Center + D * static_cast<double>(RadiusCm * 0.74f);
				P.Dir = (UpZ + D * static_cast<double>(Tall > 300.f ? 0.04f : 0.16f)).GetSafeNormal();
				P.HeightCm = Tall * Power;
				P.WidthCm = WideCm * Power;
				P.Rise = 0.1f;
				P.Hold = HoldS;
				P.Fall = 0.34f;
				P.DelayS = DelayS;
				P.bSolid = true;
				P.Color = RampartStone(Cfg, Seed);
				P.Seed = Seed;
				P.bMonument = true;
				P.Face = D * -1.0; // pierre taillée, pas un rocher : c'est un mur bâti
				P.ThickCm = P.WidthCm * 0.7f;
				P.TopRatio = 0.86f;
				Sim.Fit(P);
				if (P.HeightCm > Best.HeightCm + 1.f) { Best = P; }
				if (P.HeightCm > Tall * Power - 1.f) { break; }
			}
			Sim.Add(Best);
			if (Best.HeightCm < Tall * Power - 1.f) { return Best; } // baissé devant un ennemi : rien de plus par-dessus
			// Couronnement en encorbellement : la silhouette d'une tour, même à contre-jour
			FBSVfxSpike Cap = Best;
			Cap.Base = Best.Base + Best.Dir * static_cast<double>(Best.HeightCm * 0.97f);
			Cap.HeightCm = FMath::Min(Best.HeightCm * 0.16f, 58.f);
			Cap.WidthCm = Best.WidthCm * 1.02f;
			Cap.ThickCm = Best.ThickCm * 1.1f;
			Cap.TopRatio = 1.2f;
			Cap.DelayS = Best.DelayS + Best.Rise * 0.85f;
			Cap.Hold = FMath::Max(Best.Hold - 0.06f, 0.1f);
			Cap.Fall = Best.Fall * 0.6f;
			Cap.Seed = Seed + 40;
			const float Whole = Cap.HeightCm;
			Sim.Fit(Cap);
			if (FMath::Abs(Cap.HeightCm - Whole) < 1.f) { Sim.Add(Cap); } // il cacherait un ennemi lointain : la tour s'en passe
			return Best;
		};
		const auto Vein = [&](const FVector& From, const FVector& To, float WideCm, float Energy, float DelayS, float LifeS)
		{
			FBSVfxSpear L;
			L.From = From;
			L.Dir = (To - From).GetSafeNormal();
			L.LengthCm = static_cast<float>((To - From).Size());
			L.WidthCm = WideCm;
			L.Life = LifeS;
			L.Sweep = 0.14f;
			L.Energy = Energy;
			L.DelayS = DelayS;
			L.Ramp = Edge;
			L.bStays = true;
			L.NearCm = 260.f;
			Sim.Add(L);
		};
		const float Start = DurS * 0.2f;
		const float Stay = 0.62f;
		FVector Spring[2]; // départ de l'ogive, au flanc de chaque donjon
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const int32 Way = Side == 0 ? -1 : 1;
			const FBSVfxSpike Keep0 = Raise(33.f, Way, 14.f, 430.f, 150.f, Start, Stay, 360 + Side);
			const FVector In = (Center - Keep0.Base).GetSafeNormal();
			Spring[Side] = Keep0.Base + In * 60.0 + UpZ * static_cast<double>(270.f * Power);
			// L'ivoire coule sur l'arête tournée vers le combat, même si la pierre a dû se baisser
			Vein(Keep0.Base + In * static_cast<double>(Keep0.WidthCm * 0.45f), Keep0.Base + In * static_cast<double>(Keep0.WidthCm * 0.3f) + UpZ * static_cast<double>(480.f * Power), 30.f, 2.2f, Start, 0.1f + Stay + 0.18f);
			Light(Sim, Keep0.Base + In * 150.0 + UpZ * 240.0, Edge.Body, 3.2f, 900.f, 0.6f, 0.04f, Start);
			Sim.Burst(Cfg.Bursts.Smoke, Emit(3.f, 1.4f, 1.1f, 1.f, 0.55f, 80.f, Start), Keep0.Base + UpZ * 20.0, UpZ * 0.6 - In, Cfg.BrecheRamp.Dust);
			Sim.Burst(Cfg.Bursts.Debris, Emit(10.f, 1.3f, 1.7f, 1.f, 1.f, 70.f, Start), Keep0.Base + UpZ * 20.0, UpZ, Cfg.BrecheRamp.Dust);
			// Muraille : de plus en plus basse vers l'arrière, une tour au bout
			for (int32 Rank = 0; Rank < 6; ++Rank)
			{
				const bool bTower = Rank == 5;
				const FBSVfxSpike Wall = Raise(56.f + 9.f * static_cast<float>(Rank), Way, 5.f, bTower ? 310.f : (Rank % 2 == 0 ? 225.f : 175.f) * (1.f - 0.05f * static_cast<float>(Rank)),
					bTower ? 125.f : 116.f, Start + 0.05f + 0.022f * static_cast<float>(Rank), Stay - 0.04f * static_cast<float>(Rank), 370 + Side * 8 + Rank);
				if (bTower || Rank == 2) { RampartGlint(Sim, Edge, Wall, (Center - Wall.Base).GetSafeNormal()); }
			}
		}
		// L'ogive : les pierres partent des deux donjons et se rejoignent à la clé
		const FVector Key = (Spring[0] + Spring[1]) * 0.5 + UpZ * static_cast<double>(130.f * Power);
		const float Joined = Start + 0.1f;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			constexpr int32 Blocks = 5;
			const FVector Over = Key - Spring[Side];
			const auto On = [&](float K) { return Spring[Side] + FVector(Over.X * K, Over.Y * K, Over.Z * static_cast<double>(FMath::Sin(K * PI * 0.5f))); };
			for (int32 I = 0; I < Blocks; ++I)
			{
				const FVector A = On(static_cast<float>(I) / Blocks), B = On(static_cast<float>(I + 1) / Blocks);
				const float Late = Joined + 0.025f * static_cast<float>(I);
				FBSVfxSpike P;
				P.Base = A;
				P.Dir = (B - A).GetSafeNormal();
				P.HeightCm = static_cast<float>((B - A).Size()) * 1.3f;
				P.WidthCm = 62.f * Power;
				P.Rise = 0.06f;
				P.Hold = Stay - 0.1f - 0.02f * static_cast<float>(I);
				P.Fall = 0.26f;
				P.DelayS = Late;
				P.bSolid = true;
				P.Color = RampartStone(Cfg, 390 + Side * 8 + I);
				P.Seed = 390 + Side * 8 + I;
				P.bMonument = true;
				P.Face = F * -1.0;
				P.ThickCm = 84.f * Power;
				P.TopRatio = 0.96f;
				Sim.Fit(P);
				Sim.Add(P);
				Vein(A - UpZ * 34.0, B - UpZ * 34.0 + (B - A) * 0.12, 22.f, 2.f, Late, 0.06f + P.Hold + 0.1f);
			}
		}
		Flare(Sim, Cfg, Key, Edge.Body, 1.6f);
	}

	void BrechePull(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, float Seconds)
	{
		Sim.FloorZ = static_cast<float>(Center.Z);
		const int32 N = 14;
		for (int32 I = 0; I < N; ++I)
		{
			// Lances d'ivoire qui filent du bord vers le centre : tout est attiré, rien n'a encore frappé
			const FVector D = Yaw(FVector(1, 0, 0), 137.5f * static_cast<float>(I));
			FBSVfxRamp R = Cfg.BrecheRamp;
			R.Body = Cfg.Gem;
			R.Core = Mix(Cfg.Gem, FLinearColor(1.f, 1.f, 1.f), 0.25f);
			Spear(Sim, R, Center + D * (RadiusCm * FMath::Lerp(0.7f, 1.f, Hash(I, 61))) + UpZ * FMath::Lerp(30.f, 130.f, Hash(I, 62)), D * -1.0, RadiusCm * 0.55f, 0.13f, 0.32f, 1.6f, 0.5f,
				FMath::Max(Seconds - 0.3f, 0.f) * static_cast<float>(I) / static_cast<float>(N));
		}
		Sim.Burst(Cfg.Bursts.Embers, Emit(16.f, 1.f, 1.f, 1.f, 1.f, RadiusCm * 0.4f), Center + UpZ * 40.0, UpZ, Cfg.Gem);
		Light(Sim, Center + UpZ * 120.0, Cfg.Gem, 3.f, RadiusCm * 1.5f, Seconds + 0.1f, Seconds * 0.8f);
	}

	void BrecheRam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		const FVector F = Flat(Dir);
		const FVector Side = Yaw(F, 90.f);
		Sim.FloorZ = static_cast<float>(Feet.Z);
		const float RamS = S.N(TEXT("aaa.ram.head_life_s"));
		// Son passage laboure le sol : des dalles se couchent des deux côtés, de plus en plus hautes vers l'avant
		const int32 Rows = 7;
		for (int32 I = 0; I < Rows; ++I)
		{
			const float K = static_cast<float>(I) / static_cast<float>(Rows - 1);
			for (int32 Bank = -1; Bank <= 1; Bank += 2)
			{
				const int32 Seed = I * 2 + (Bank + 1) / 2;
				const FVector Out = Side * static_cast<double>(Bank);
				FBSVfxSpike P;
				P.Base = Feet + F * static_cast<double>(30.f + 330.f * K + 26.f * (Hash(Seed, 161) - 0.5f)) + Out * static_cast<double>(FMath::Lerp(58.f, 82.f, Hash(Seed, 162)));
				P.Dir = (UpZ + Out * static_cast<double>(FMath::Lerp(0.5f, 1.1f, Hash(Seed, 163))) + F * 0.45).GetSafeNormal();
				P.HeightCm = FMath::Lerp(24.f, 54.f, K) * FMath::Lerp(0.7f, 1.2f, Hash(Seed, 164)); // sous la hanche : le poing se lit au-dessus
				P.WidthCm = P.HeightCm * FMath::Lerp(0.6f, 0.9f, Hash(Seed, 165));
				P.Rise = 0.05f;
				P.Hold = 0.12f;
				P.Fall = 0.25f;
				P.DelayS = RamS * 0.75f * K;
				P.bSolid = true;
				P.Color = RampartStone(Cfg, Seed);
				P.Seed = Seed;
				Sim.Add(P);
				if (I >= 1) { RampartGlint(Sim, RampartEdge(Cfg), P, Out); } // l'ivoire vit sur la tranche des dalles
			}
			if (I % 2 == 0) { Sim.Burst(Cfg.Bursts.Smoke, Emit(1.f, 0.5f, 0.5f, 0.8f, 0.5f, 30.f, RamS * 0.75f * K), Feet + F * static_cast<double>(330.f * K) + UpZ * 14.0, UpZ * 0.3 - F, Cfg.BrecheRamp.Dust); }
		}
		Sim.Burst(Cfg.Bursts.Rock, Emit(3.f, 0.6f, 0.8f, 1.f, 1.f, 50.f), Feet + UpZ * 12.0, UpZ * 0.45 - F, Cfg.BrecheRamp.Dust);
		Sim.Burst(Cfg.Bursts.Debris, Emit(S.N(TEXT("aaa.ram.debris")) * 0.5f, 0.6f), Feet + UpZ * 15.0, UpZ * 0.5 - F, Cfg.BrecheRamp.Dust);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("aaa.ram.dust")) * 0.5f, 0.8f, 0.5f), Feet + UpZ * 15.0, UpZ * 0.2 - F, Cfg.BrecheRamp.Dust);
	}

	void BrecheLeap(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Ground, const FVector& Dir)
	{
		// Pas BrecheWave : c'est la recette des ondes qui frappent, et le Bond ne blesse personne
		const FBSVfxSheet& S = Cfg.BrecheMoves;
		const FBSVfxRamp& R = Cfg.BrecheRamp;
		const FVector F = Flat(Dir);
		Sim.FloorZ = static_cast<float>(Ground.Z);
		// L'appui casse le sol derrière lui : cinq dalles basses, couchées à l'opposé du saut
		for (int32 I = 0; I < 5; ++I)
		{
			const FVector Out = Yaw(F, 180.f + 34.f * (static_cast<float>(I) - 2.f));
			FBSVfxSpike P;
			P.Base = Ground + Out * static_cast<double>(FMath::Lerp(28.f, 52.f, Hash(I, 173)));
			P.Dir = (Out + UpZ * 0.8).GetSafeNormal();
			P.HeightCm = FMath::Lerp(24.f, 44.f, Hash(I, 174));
			P.WidthCm = P.HeightCm * 0.9f;
			P.Rise = 0.04f;
			P.Hold = 0.08f;
			P.Fall = 0.18f;
			P.bSolid = true;
			P.Color = RampartStone(Cfg, I);
			P.Seed = I;
			Sim.Add(P);
			if (I % 2 == 0) { RampartGlint(Sim, RampartEdge(Cfg), P, Out); }
		}
		Sim.Burst(Cfg.Bursts.Debris, Emit(S.N(TEXT("leap_stones")), 0.45f), Ground + UpZ * 12.0, UpZ - F * 0.35, R.Dust);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("leap_dust")), 0.6f, S.N(TEXT("leap_dust_size")), 0.6f, 0.7f, 45.f), Ground + UpZ * 12.0, UpZ * 0.6 - F * 0.2, R.Dust);
	}

	void BrecheChargeEdge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Wall, const FVector& Facing, int32 Side, float SpinDeg, float Ratio, float PopK)
	{
		if (Ratio < 0.f)
		{
			return; // pas prête : relâcher ne ferait rien, rien ne s'allume
		}
		const FBSVfxSheet& S = Cfg.BrecheMoves;
		const FVector F = Yaw(Flat(Facing), SpinDeg);
		const FVector Out = FVector(-F.Y, F.X, 0.0) * static_cast<float>(Side < 0 ? -1 : 1);
		const float Pop = FMath::Clamp(PopK, 0.f, 1.f);
		const bool bFull = Ratio >= 1.f;
		FBSVfxBlade B;
		B.Ramp = Cfg.BrecheRamp;
		B.Ramp.Core = Mix(Cfg.BrecheRamp.Core, Cfg.Gem, bFull ? 0.25f : 0.6f); // ivoire, puis blanc à pleine charge
		B.Ramp.Body = Mix(Cfg.BrecheRamp.Body, Cfg.Gem, 0.8f);
		B.Ramp.Deep = Cfg.Gem;
		B.R0 = B.R1 = S.N(TEXT("edge_radius")) * CmPerM;
		// Le fil court le long du bord extérieur, du côté de la caméra : le rempart ne le cache pas
		B.Center = Wall + Out * (S.N(TEXT("edge_out")) * CmPerM - B.R1) - F * (S.N(TEXT("edge_back")) * CmPerM);
		B.Dir = Out;
		B.TiltDeg = 90.f; // dressé face à la caméra : le bord du rempart, pas un arc au sol
		B.HalfDeg = S.N(TEXT("edge_half_deg"));
		B.WidthCm = S.N(TEXT("edge_width")) * CmPerM * FMath::Lerp(bFull ? S.N(TEXT("edge_full_width")) : 1.f, S.N(TEXT("edge_pop_width")), Pop);
		B.ThickCm = S.N(TEXT("edge_thickness")) * CmPerM;
		B.Energy = FMath::Lerp(S.N(TEXT("edge_energy.0")), S.N(TEXT("edge_energy.1")), FMath::Clamp(Ratio, 0.f, 1.f)) + S.N(TEXT("edge_pop")) * Pop;
		// Arête brisée : quatre éclats décalés le long du bord, jamais un croissant lisse
		const float Whole = B.HalfDeg;
		const FVector Heart = B.Center;
		for (int32 I = 0; I < 4; ++I)
		{
			const float Seat = Whole * (0.5f * static_cast<float>(I) - 0.75f + 0.12f * (Hash(I + Side, 191) - 0.5f));
			const float Rad = FMath::DegreesToRadians(Seat);
			const FVector Ray = Out * FMath::Cos(Rad) + UpZ * FMath::Sin(Rad);
			B.Dir = (Ray + UpZ * static_cast<double>(0.35f * (Hash(I + Side, 192) - 0.5f))).GetSafeNormal();
			B.HalfDeg = Whole * FMath::Lerp(0.18f, 0.3f, Hash(I + Side, 193));
			B.Center = Heart + Ray * static_cast<double>(B.R1) - B.Dir * static_cast<double>(B.R1) + Out * static_cast<double>(9.f * (Hash(I + Side, 194) - 0.5f));
			B.Seed = 20 + Side + 10 * I;
			Sim.Hold(B);
		}
	}

	void BrecheChargeReady(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Wall)
	{
		const FBSVfxSignal Signal(Sim);
		Sim.Burst(Cfg.Bursts.Embers, Emit(Cfg.BrecheMoves.N(TEXT("ready_motes")), 0.9f), Wall, UpZ, Cfg.Gem);
	}

	void BrecheCharge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float Ratio, bool bFull)
	{
		const FBSVfxSignal Signal(Sim);
		const FBSVfxSheet& S = Cfg.Breche;
		const FBSVfxRamp& R = Cfg.BrecheRamp;
		// La montée se lit de battement en battement : éclats plus nombreux, plus gros, plus hauts, plus écartés du corps.
		// Aucune lumière, comme Godot : rien n'est encore parti, et un flash par battement userait le quota photosensible.
		const float K = FMath::Clamp(Ratio, 0.f, 1.f);
		Sim.Burst(Cfg.Bursts.Embers, Emit(3.f + K * S.N(TEXT("aaa.charge.motes")), FMath::Lerp(0.8f, 1.7f, K), FMath::Lerp(0.9f, 1.7f, K), 1.f, 1.f, FMath::Lerp(60.f, 105.f, K)),
			Feet + UpZ * FMath::Lerp(30.f, 60.f, K), UpZ, Mix(R.Body, Cfg.Gem, 0.3f));
		if (bFull)
		{
			Flare(Sim, Cfg, Feet + UpZ * 110.0, R.Core, S.N(TEXT("aaa.charge.full_flare")));
			Sim.Burst(Cfg.Bursts.Embers, Emit(8.f), Feet + UpZ * 110.0, UpZ, Cfg.Gem);
		}
	}

	void BrechePush(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float ReachCm, float HalfAngleDeg)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		const FVector F = Flat(Dir);
		FBSVfxBlade B;
		B.Ramp = Cfg.BrecheRamp;
		B.R0 = B.R1 = S.N(TEXT("aaa.push.front_radius")) * CmPerM;
		B.HalfDeg = HalfAngleDeg * 0.85f;
		B.WidthCm = S.N(TEXT("aaa.push.front_width")) * CmPerM;
		B.ThickCm = S.N(TEXT("aaa.push.front_thickness")) * CmPerM;
		B.Center = Feet + UpZ * (S.N(TEXT("aaa.push.front_height")) * CmPerM);
		B.Dir = F;
		B.Side = 0.f;
		B.Life = S.N(TEXT("aaa.push.front_life_s"));
		B.Energy = S.N(TEXT("aaa.push.energy")) * 1.4f;
		B.TravelCm = FMath::Max(ReachCm - B.R0, 50.f);
		B.TravelS = S.N(TEXT("aaa.push.travel_s"));
		Sim.Add(B);
		BrecheWave(Sim, Cfg, Feet, F, ReachCm, B.TravelS, S.N(TEXT("aaa.push.power")), HalfAngleDeg);
	}

	void BrecheLine(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Start, const FVector& Dir, float LengthCm, float WidthCm)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		const FBSVfxRamp& R = Cfg.BrecheRamp;
		const FVector F = Flat(Dir);
		const FVector Side = Yaw(F, 90.f);
		const float Dur = 0.25f;
		Sim.FloorZ = static_cast<float>(Start.Z);
		// Deux files d'éclats au bord exact de la faille, en quinconce
		const int32 N = FMath::Clamp(FMath::RoundToInt(LengthCm / CmPerM / FMath::Max(S.N(TEXT("wave.spike_spacing")), 0.2f) * 1.7f), 5, 22);
		for (int32 I = 0; I < N; ++I)
		{
			const float K = (static_cast<float>(I) + 0.5f) / static_cast<float>(N);
			const float Edge = I % 2 == 0 ? 1.f : -1.f;
			FBSVfxSpike P;
			P.Base = Start + F * (LengthCm * K) + Side * (WidthCm * 0.5f * Edge * FMath::Lerp(0.6f, 0.95f, Hash(I, 3)));
			P.Dir = (UpZ + F * 0.35 + Side * (0.25f * Edge)).GetSafeNormal();
			P.HeightCm = S.N(TEXT("wave.spike_height")) * CmPerM * FMath::Lerp(0.6f, 1.25f, Hash(I, 4));
			P.Rise = 0.06f;
			P.Hold = S.N(TEXT("wave.hold_s"));
			P.Fall = 0.22f;
			P.DelayS = Dur * K;
			P.bSolid = I % 3 != 1;
			P.WidthCm = P.HeightCm * (P.bSolid ? 0.5f : 0.2f); // la lumière est une aiguille, la pierre a du corps
			P.Color = P.bSolid ? R.Dust : Cfg.Gem;
			Sim.Add(P);
		}
		const FVector End = Start + F * LengthCm;
		Sim.Burst(Cfg.Bursts.Sparks, Emit(10.f, 1.f, 1.f, 1.f, 1.f, 0.f, Dur), End + UpZ * 50.0, F, R.Body);
		// La faille court : poussière et pierraille se lèvent l'une après l'autre, du héros vers le bout
		for (int32 I = 0; I < 4; ++I)
		{
			const float K = (static_cast<float>(I) + 0.5f) / 4.f;
			const FVector On = Start + F * (LengthCm * K) + UpZ * 15.0;
			Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 1.f, 0.9f, 1.f, 0.9f, WidthCm * 0.4f, Dur * K), On, UpZ, R.Dust);
			Sim.Burst(Cfg.Bursts.Debris, Emit(5.f, 1.f, 1.f, 1.f, 1.f, WidthCm * 0.4f, Dur * K), On, (UpZ + F * 0.5).GetSafeNormal(), Cfg.Stone);
		}
		Light(Sim, End + UpZ * 100.0, R.Body, 1.8f, 400.f, 0.2f, 0.02f, Dur);
	}

	void BrecheGuard(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Facing, float Ratio)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		const FVector F = Flat(Facing);
		const FVector Center = Feet + UpZ * (S.N(TEXT("aaa.guard.shield_height")) * CmPerM) + F * (S.N(TEXT("aaa.guard.shield_ahead")) * CmPerM);
		const float Roll = FMath::Atan2(static_cast<float>(F.Y), static_cast<float>(F.X));
		const FVector Wide = Yaw(F, 90.f);
		for (int32 Id = 0; Id < 6; ++Id)
		{
			// Six pierres de lumière disjointes, trois en haut, trois en bas : les remparts joints, pas un croissant lisse
			const int32 K = Id < 3 ? 1 : -1;
			const float Lean = (static_cast<float>(Id % 3) - 1.f) * 40.f + 6.f * (Hash(Id, 161) - 0.5f);
			const float A = FMath::DegreesToRadians(Lean);
			FBSVfxBlade B;
			B.Ramp = Cfg.BrecheRamp;
			B.Ramp.Core = Mix(Cfg.Gem, Cfg.BrecheRamp.Core, 0.35f);
			B.Ramp.Body = Mix(Cfg.Gem, Cfg.BrecheRamp.Deep, 0.45f);
			B.Center = Center;
			B.Dir = (UpZ * static_cast<double>(static_cast<float>(K) * FMath::Cos(A)) + Wide * static_cast<double>(FMath::Sin(A))).GetSafeNormal();
			B.R0 = B.R1 = S.N(TEXT("aaa.guard.shield_radius")) * CmPerM * (Id % 3 == 1 ? 1.12f : 0.96f + 0.06f * Hash(Id, 162));
			B.HalfDeg = Id % 3 == 1 ? 17.f : 23.f; // clef de voûte étroite : un écu, jamais un chapeau
			B.WidthCm = S.N(TEXT("aaa.guard.shield_width")) * CmPerM * (Id % 3 == 1 ? 2.f : 1.8f);
			B.ThickCm = S.N(TEXT("aaa.guard.shield_thickness")) * CmPerM;
			B.Energy = S.N(TEXT("aaa.guard.energy")) * FMath::Lerp(0.4f, 0.85f, FMath::Clamp(Ratio, 0.f, 1.f)); // épaisse et teintée, jamais blanche
			// Plan du croissant perpendiculaire au regard : roulis de l'angle de la face
			B.TiltDeg = FMath::RadiansToDegrees(Roll) * static_cast<float>(K);
			B.Seed = Id + 1;
			Sim.Hold(B);
		}
	}

	void BrecheGuardHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Facing, bool bPerfect)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		const FBSVfxRamp& R = Cfg.BrecheRamp;
		const FVector F = Flat(Facing);
		const FVector At = Feet + UpZ * (S.N(TEXT("aaa.guard.shield_height")) * CmPerM) + F * (S.N(TEXT("aaa.guard.shield_ahead")) * CmPerM);
		Flare(Sim, Cfg, At, bPerfect ? Mix(Cfg.Gem, R.Core, 0.4f) : R.Core, S.N(TEXT("aaa.hit.flare_size")) * (bPerfect ? 1.9f : 1.f));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("aaa.hit.sparks")) * (bPerfect ? 2.f : 1.f), bPerfect ? 1.2f : 0.8f), At, F + UpZ * 0.3, R.Body);
		if (bPerfect)
		{
			Sim.Burst(Cfg.Bursts.Embers, Emit(10.f, 1.4f), At, UpZ, Cfg.Gem);
		}
		Light(Sim, At, bPerfect ? Cfg.Gem : R.Body, S.N(TEXT("aaa.hit.light_energy")) * (bPerfect ? 1.8f : 1.f), 350.f, 0.14f);
	}

	void BrecheCitadelRise(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float Seconds)
	{
		const FBSVfxSheet& S = Cfg.Breche;
		const FVector F = Flat(Dir);
		const float Total = Seconds + S.N(TEXT("aaa.citadel.orbit_linger_s"));
		// Deux pans de rempart qui se resserrent en tournant, en relais : dalles et tranchant d'ivoire, jamais un tour fermé
		const int32 Beats = 4;
		for (int32 I = 0; I < Beats; ++I)
		{
			const float K = static_cast<float>(I) / static_cast<float>(Beats);
			const float Close = FMath::Lerp(1.f, S.N(TEXT("aaa.citadel.orbit_close")), K);
			for (int32 Arm = 0; Arm < 2; ++Arm)
			{
				FBSVfxBlade B;
				B.Ramp = RampartEdge(Cfg);
				B.Center = Feet + UpZ * (S.N(TEXT("aaa.citadel.orbit_height")) * CmPerM * (0.7f + 0.6f * K));
				B.Dir = Yaw(F, 90.f + 180.f * static_cast<float>(Arm) + 360.f * S.N(TEXT("aaa.citadel.orbit_turns")) * K);
				B.R0 = B.R1 = S.N(TEXT("aaa.citadel.orbit_radius")) * CmPerM * Close;
				B.HalfDeg = S.N(TEXT("aaa.citadel.orbit_half_deg"));
				B.WidthCm = S.N(TEXT("aaa.citadel.orbit_width")) * CmPerM * 0.5f;
				B.ThickCm = S.N(TEXT("aaa.citadel.orbit_thickness")) * CmPerM * 0.5f;
				B.Energy = S.N(TEXT("aaa.citadel.energy")) * (1.1f + 0.6f * K);
				B.Life = Total / static_cast<float>(Beats) * 1.8f;
				B.Sweep = 0.45f;
				B.DelayS = Total * K;
				RampartArc(Sim, Cfg, B, 6, FMath::Lerp(54.f, 86.f, K), 0.1f, I * 2 + Arm);
				// Le rempart monte du sol sous chaque pan : plaques jointives, de plus en plus hautes
				for (int32 J = 0; J < 4; ++J)
				{
					const FVector Out = Yaw(B.Dir, B.HalfDeg * (0.5f * static_cast<float>(J) - 0.75f));
					FBSVfxSpike Wall;
					Wall.Base = Feet + Out * static_cast<double>(B.R0 * 1.05f);
					Wall.Dir = (UpZ + Out * 0.12).GetSafeNormal();
					Wall.HeightCm = FMath::Lerp(55.f, 125.f, K) * FMath::Lerp(0.8f, 1.15f, Hash(I * 8 + Arm * 4 + J, 199));
					Wall.WidthCm = FMath::Max(B.R0 * FMath::DegreesToRadians(B.HalfDeg) * 0.75f, 30.f);
					Wall.Rise = 0.06f;
					Wall.Hold = B.Life * 0.55f;
					Wall.Fall = 0.2f;
					Wall.DelayS = B.DelayS + 0.015f * static_cast<float>(J);
					Wall.bSolid = true;
					Wall.Color = RampartStone(Cfg, I * 8 + J);
					Wall.Seed = I * 8 + Arm * 4 + J;
					Sim.Add(Wall);
					if (J == 1) { RampartGlint(Sim, B.Ramp, Wall, Out); }
				}
			}
		}
		Sim.Burst(Cfg.Bursts.Embers, Emit(10.f, 1.f, 1.f, 1.f, 1.f, 120.f), Feet + UpZ * 40.0, UpZ, Cfg.Gem);
		Sim.Burst(Cfg.Bursts.Embers, Emit(12.f, 0.8f, 1.f, 1.f, 1.f, 120.f, Seconds * 0.4f), Feet + UpZ * 20.0, UpZ, Cfg.BrecheRamp.Body);
	}

	// --- Demain-9 ---------------------------------------------------------------------------------------------------

	static void DemainBlade(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, FBSVfxBlade B, int32 Echoes, float GapS)
	{
		const FBSVfxSheet& S = Cfg.Demain9;
		Sim.Add(B);
		const FVector Center = B.Center;
		const FVector Dir = B.Dir;
		const float Radius = B.R0;
		const float Energy = B.Energy;
		for (int32 I = 1; I <= Echoes; ++I)
		{
			const float K = static_cast<float>(I);
			B.Center = Center - Dir * (S.N(TEXT("aaa.echo_step")) * CmPerM * K);
			B.Dir = Yaw(Dir, 3.4f * K * B.Side);
			B.R0 = B.R1 = Radius * (1.f - 0.06f * K);
			B.Energy = Energy * FMath::Pow(S.N(TEXT("aaa.echo_fade")), K);
			B.DelayS = GapS * K;
			Sim.Add(B);
		}
	}

	/** Citron plein : le cœur s'éclaircit à peine, le bord descend vers un jaune-vert profond. Jamais blanc plat, jamais kaki. */
	static FBSVfxRamp DemainGlow(const FBSVfxRamp& Ramp)
	{
		FBSVfxRamp R = Ramp;
		R.Body = FLinearColor(Ramp.Body.R * 0.86f, Ramp.Body.G * 0.9f, Ramp.Body.B * 0.35f);
		R.Core = Mix(Ramp.Body, FLinearColor(1.f, 1.f, 1.f), 0.25f);
		R.Deep = Mix(R.Body, FLinearColor(0.f, 0.f, 0.f), 0.55f);
		return R;
	}

	static void DemainLance(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& Dir, float LengthCm, float WidthM, float LifeS, float Fade, float DelayS = 0.f)
	{
		Spear(Sim, Cfg.DemainAt(FMath::RoundToInt(DelayS * 60.f)), From, Dir, LengthCm, WidthM * Cfg.DemainHeavy.Girth, LifeS, Cfg.Demain9.N(TEXT("aaa.volume_energy")) * 1.05f * Fade, 0.25f, DelayS);
	}

	void DemainKick(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, int32 Step, bool bFinisher, bool bShaped)
	{
		const FBSVfxSheet& S = Cfg.Demain9;
		const FBSVfxRamp& R = Cfg.DemainRamp;
		const FVector F = Flat(Dir);
		const FString I = FString::FromInt(FMath::Clamp(Step, 0, 2));
		const float K = bFinisher ? S.N(TEXT("aaa.kick.finisher_scale")) : 1.f;
		FBSVfxBlade B;
		B.Ramp = R;
		B.Center = Feet + UpZ * (S.N(FString(TEXT("aaa.kick.height.")) + I) * CmPerM) - F * 25.0 + UpZ * (bFinisher ? 45.0 : 0.0); // le talon de la lame reste au-dessus du sol
		B.Dir = F;
		B.R0 = B.R1 = S.N(TEXT("aaa.kick.radius")) * CmPerM * K;
		B.HalfDeg = S.N(TEXT("aaa.kick.half_deg")) * K * (bFinisher ? 1.f : 0.78f);
		B.WidthCm = S.N(TEXT("aaa.kick.width")) * CmPerM * K * Cfg.DemainHeavy.Girth * (bFinisher ? 1.f : 0.42f); // coups légers : plus fin que la jambe qui frappe
		B.ThickCm = S.N(TEXT("aaa.kick.thickness")) * CmPerM * K * Cfg.DemainHeavy.Girth;
		B.Side = Step % 2 == 0 ? 1.f : -1.f;
		B.TiltDeg = S.N(FString(TEXT("aaa.kick.tilt_deg.")) + I);
		B.Life = S.N(TEXT("aaa.kick.life_s")) * (bFinisher ? 1.f : 0.6f); // un coup léger claque : sa lame ne reste pas devant la jambe
		B.Energy = S.N(TEXT("aaa.volume_energy")) * 0.75f;
		if (bFinisher && Cfg.DemainHeavy.Body > 0.f && !bShaped) { DemainBody(Sim, Cfg, B); }
		const FVector Tip = B.Center + F * B.R0;
		if (!bShaped) { DemainBlade(Sim, Cfg, B, bFinisher ? S.I(TEXT("aaa.kick.echoes")) + 1 : 1, S.N(TEXT("aaa.kick.echo_gap_s")) * (bFinisher ? 1.f : 0.6f)); } // l'aiguille d'une transformation la remplace
		Sim.TimeShards(Tip, S.I(TEXT("aaa.kick.shards")) + (bFinisher ? 5 : 0), 4.f, 0.2f, R.Body, &Cfg.DemainSilk);
		Sim.Burst(Cfg.Bursts.Sparks, Emit(bFinisher ? 6.f : 4.f, 0.9f), Tip, F + UpZ * 0.2, R.Body);
		Light(Sim, Tip, R.Body, S.N(TEXT("aaa.kick.light_energy")) * K, 350.f, 0.12f);
	}

	void DemainStep(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To)
	{
		const FBSVfxSheet& S = Cfg.Demain9;
		const FVector Way(To.X - From.X, To.Y - From.Y, 0.0);
		const float Dist = static_cast<float>(Way.Size());
		if (Dist < 30.f)
		{
			return;
		}
		const FVector F = Flat(Way);
		const FVector Side = Yaw(F, 90.f);
		const int32 N = S.I(TEXT("aaa.step.lances"));
		for (int32 I = 0; I < N; ++I)
		{
			const FVector Off = Side * (28.0 * (I - 1)) + UpZ * FMath::Lerp(50.f, 140.f, static_cast<float>(I) / static_cast<float>(FMath::Max(N - 1, 1)));
			DemainLance(Sim, Cfg, To + Off, F * -1.0, FMath::Min(Dist, S.N(TEXT("aaa.step.lance_max")) * CmPerM), 0.09f, S.N(TEXT("aaa.step.lance_life_s")), 0.8f);
		}
		Sim.TimeShards(To + UpZ * 90.0, 5, 3.f, 0.2f, Cfg.DemainRamp.Body, &Cfg.DemainSilk);
	}

	void DemainEchoRipe(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 45.f + 90.f * static_cast<float>(I));
			DemainLance(Sim, Cfg, Feet + D * 95.0 + UpZ * 15.0, UpZ, 85.f, 0.1f, 0.3f, 1.1f);
		}
		Sim.TimeShards(Feet + UpZ * 110.0, 7, 3.f, 0.25f, Cfg.DemainRamp.Body, &Cfg.DemainSilk);
		Light(Sim, Feet + UpZ * 100.0, Cfg.DemainRamp.Body, 1.4f, 260.f, 0.25f, 0.f);
	}

	void DemainEcho(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, float RadiusCm)
	{
		const FBSVfxSheet& S = Cfg.Demain9;
		const FBSVfxRamp& R = Cfg.DemainRamp;
		const FVector F = Flat(Dir);
		const int32 Seed = FMath::RoundToInt(static_cast<float>(At.X * 0.7 + At.Y));
		FBSVfxBlade B;
		B.Ramp = R;
		B.Center = At + UpZ * 90.0 - F * (RadiusCm * 0.4f);
		B.Dir = F;
		B.R0 = B.R1 = RadiusCm * 0.9f;
		B.HalfDeg = 70.f;
		B.WidthCm = 30.f * Cfg.DemainHeavy.Girth;
		B.ThickCm = 14.f * Cfg.DemainHeavy.Girth;
		B.TiltDeg = 20.f;
		B.Side = Seed % 2 == 0 ? 1.f : -1.f;
		B.Life = 0.24f;
		B.Energy = S.N(TEXT("aaa.volume_energy")) * 1.1f;
		DemainBlade(Sim, Cfg, B, 1, 0.08f);
		const int32 N = S.I(TEXT("aaa.echo.lances"));
		for (int32 I = 0; I < N; ++I)
		{
			const FVector D = Yaw(F, 360.f * (static_cast<float>(I) + Hash(Seed, 1)) / static_cast<float>(FMath::Max(N, 1)));
			DemainLance(Sim, Cfg, At + UpZ * FMath::Lerp(40.f, 130.f, Hash(Seed + I, 2)) + D * (RadiusCm * 0.15f), D, RadiusCm * FMath::Lerp(0.5f, 0.85f, Hash(Seed + I, 3)), 0.08f, 0.2f, 0.8f);
		}
		Sim.TimeShards(At + UpZ * 80.0, S.I(TEXT("echo_shards")), 5.f, 0.35f, R.Body, &Cfg.DemainSilk);
		Light(Sim, At + UpZ * 100.0, R.Body, 2.4f, RadiusCm * 2.5f, 0.2f);
	}

	void DemainDive(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float RadiusCm, bool bOnGround)
	{
		const FBSVfxRamp& R = Cfg.DemainRamp;
		Sim.FloorZ = static_cast<float>(At.Z);
		for (int32 I = 0; I < 6; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 60.f * static_cast<float>(I) + 25.f * Hash(I, 2));
			FBSVfxSpike S;
			S.Base = At + D * (RadiusCm * (0.22f + 0.08f * static_cast<float>(I % 2)));
			S.Dir = (UpZ + D * 0.3).GetSafeNormal();
			S.HeightCm = RadiusCm * (0.55f + 0.22f * static_cast<float>(I % 3));
			S.Base = S.Base - S.Dir * 24.0; // plantée dans le sol, pas posée dessus
			S.WidthCm = 20.f;
			if (bOnGround)
			{
				FBSVfxSpike Lip;
				Lip.Base = At + D * static_cast<double>(RadiusCm * (0.3f + 0.08f * static_cast<float>(I % 2)));
				Lip.Dir = (UpZ + D * 0.9).GetSafeNormal();
				Lip.HeightCm = FMath::Lerp(24.f, 46.f, Hash(I, 195));
				Lip.WidthCm = Lip.HeightCm * 1.1f;
				Lip.Rise = 0.05f;
				Lip.Hold = 0.28f;
				Lip.Fall = 0.3f;
				Lip.bSolid = true;
				Lip.Color = Cfg.Stone;
				Lip.Seed = I + 3;
				Sim.Add(Lip);
			}
			S.Rise = 0.08f;
			S.Hold = 0.13f + 0.03f * static_cast<float>(I % 3);
			S.Fall = 0.13f;
			S.Energy = 2.2f;
			S.Color = R.Body;
			Sim.Add(S);
		}
		Sim.TimeShards(At + UpZ * 50.0, 14, 6.f, 0.3f, R.Body, &Cfg.DemainSilk);
		if (bOnGround)
		{
			Sim.Burst(Cfg.Bursts.Smoke, Emit(4.f, 1.1f, 0.6f, 0.8f, 0.8f, RadiusCm * 0.5f), At + UpZ * 15.0, UpZ, R.Dust);
			Sim.Burst(Cfg.Bursts.Debris, Emit(6.f, 0.8f), At + UpZ * 10.0, UpZ, Cfg.Stone);
		}
		Light(Sim, At + UpZ * 80.0, R.Body, 2.8f, RadiusCm * 2.f, 0.2f);
	}

	void DemainCharge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, bool bFull)
	{
		const FBSVfxSignal Signal(Sim);
		Sim.TimeShards(Feet + UpZ * 90.0, bFull ? 10 : 5, bFull ? 4.5f : 3.f, 0.25f, Cfg.DemainRamp.Body, &Cfg.DemainSilk);
		Flare(Sim, Cfg, Feet + UpZ * 100.0, Cfg.DemainRamp.Core, bFull ? 1.6f : 0.8f);
	}

	void DemainWindup(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float LifeS)
	{
		constexpr int32 Hours = 7;
		const float Span = FMath::Max(LifeS, 0.3f);
		const int32 Seed = FMath::RoundToInt(static_cast<float>(Feet.X + Feet.Y));
		const float Turn = 50.f * Hash(Seed, 191);
		Sim.FloorZ = static_cast<float>(Feet.Z);
		DemainCharge(Sim, Cfg, Feet, true);
		for (int32 I = 0; I < Hours; ++I)
		{
			const FVector Out = Yaw(FVector(1, 0, 0), Turn + 360.f * (static_cast<float>(I) + 0.3f * Hash(Seed + I, 192)) / static_cast<float>(Hours));
			const float Born = Span * 0.6f * static_cast<float>(I) / static_cast<float>(Hours);
			const float Long = FMath::Lerp(170.f, 280.f, Hash(Seed + I, 193));
			const FVector Down = (UpZ * -1.0 - Out * 0.22).GetSafeNormal(); // toutes penchées vers lui
			FBSVfxSpear Hand;
			Hand.From = Feet + Out * static_cast<double>(FMath::Lerp(190.f, 260.f, Hash(Seed + I, 194))) + UpZ * static_cast<double>(FMath::Lerp(330.f, 440.f, Hash(Seed + I, 195)));
			Hand.Dir = Down;
			Hand.LengthCm = Long;
			Hand.WidthCm = 20.f;
			Hand.NearCm = 620.f; // celle qui passe devant l'objectif s'efface : elle barrait le bord de l'écran
			Hand.Life = (Span - Born) * 1.3f + 0.1f; // encore franche quand la frappe part
			Hand.Sweep = 0.12f;
			Hand.Energy = 1.7f;
			Hand.bStays = true;
			Hand.DelayS = Born;
			Hand.Ramp = Cfg.DemainAt(I % 3);
			Sim.Add(Hand);
			if (I % 2 == 0)
			{
				// Le sol se décolle avant de casser : des pierres basses, lentes, jamais devant lui
				FBSVfxSpike Stone;
				Stone.HeightCm = FMath::Lerp(26.f, 48.f, Hash(Seed + I, 196));
				Stone.WidthCm = Stone.HeightCm * 1.1f;
				Stone.Base = Feet + Out * static_cast<double>(FMath::Lerp(120.f, 190.f, Hash(Seed + I, 197)));
				Stone.Dir = (UpZ + Out * 0.5).GetSafeNormal();
				Stone.DelayS = Born;
				Stone.Rise = Span * 0.4f;
				Stone.Hold = Span - Born;
				Stone.Fall = 0.25f;
				Stone.bSolid = true;
				Stone.Color = Mix(Cfg.Stone, Cfg.DemainRamp.Body, 0.2f);
				Sim.Add(Stone);
			}
		}
		Light(Sim, Feet + UpZ * 220.0, Cfg.DemainRamp.Body, 3.f, 700.f, Span + 0.1f, Span * 0.8f);
	}

	void DemainMark(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Head)
	{
		FBSVfxClock C;
		C.At = Head;
		C.Color = Cfg.DemainRamp.Body;
		Sim.Add(C);
	}

	namespace
	{
		/** Repère d'une exécution : tout se mesure sur le boss. */
		struct FExecution
		{
			FVector Feet, F, Side, Chest, Face;
			float H = 500.f, R = 150.f;
		};

		/** Croissant dressé face à la caméra, de la taille du boss : il passe par At, son ventre tourné vers Out. */
		FBSVfxBlade ExecutionArc(const FBSVfxRamp& Ramp, const FVector& At, const FVector& Out, float RadiusCm, float HalfDeg, float WidthCm, float LifeS, float Energy, float Side)
		{
			FBSVfxBlade B;
			B.Ramp = Ramp;
			B.Dir = Out.GetSafeNormal();
			B.R0 = B.R1 = RadiusCm;
			B.Center = At - B.Dir * static_cast<double>(RadiusCm - WidthCm * 0.5f);
			B.HalfDeg = HalfDeg;
			B.WidthCm = WidthCm;
			B.ThickCm = WidthCm * 0.3f;
			B.TiltDeg = 90.f;
			B.Side = Side;
			B.Life = LifeS;
			B.Sweep = 0.16f;
			B.Energy = Energy;
			B.bStays = true;
			return B;
		}

		/** Fantassin : une seule taille immense, d'une hanche à l'épaule opposée. La plaie reste ouverte, sa ferraille sort dans le sens de la lame. */
		void ExecuteFantassin(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FExecution& E)
		{
			// Lame presque blanche, étincelles de métal chaud : ni l'une ni les autres ne se confondent avec le turquoise du héros
			FBSVfxRamp R = Cfg.FantassinRamp;
			R.Body = Mix(R.Body, R.Core, 0.45f);
			const FVector Cut = (UpZ * 0.72 - E.Side).GetSafeNormal(); // de bas à droite vers haut à gauche : le retour de sa grande épée
			const FVector Belly = (UpZ * 1.0 + E.Side * 0.72).GetSafeNormal();
			FBSVfxBlade Great = ExecutionArc(R, E.Face, Belly, E.H * 0.72f, 46.f, E.H * 0.07f, 0.24f, 1.3f, 1.f);
			Great.NearCm = 420.f; // ce qui frôle l'objectif s'éteint : la lame reste sur le boss, jamais sur le héros
			Sim.Add(Great);
			// La plaie : un trait mince et blanc qui tient, une fois la lame passée
			FBSVfxSpear Wound;
			Wound.Ramp = R;
			Wound.Dir = Cut;
			Wound.LengthCm = E.H * 0.95f;
			Wound.From = E.Face - Cut * static_cast<double>(Wound.LengthCm * 0.5f);
			Wound.WidthCm = E.H * 0.03f;
			Wound.Life = 0.34f; // plus longue, elle restait figée devant le boss après le coup
			Wound.Sweep = 0.14f;
			Wound.Energy = 2.4f;
			Wound.DelayS = 0.05f;
			Wound.bStays = true;
			Sim.Add(Wound);
			// La ferraille s'ouvre le long de la plaie, de la hanche à l'épaule
			for (int32 I = 0; I < 5; ++I)
			{
				const float K = static_cast<float>(I) / 4.f;
				const FVector At = E.Face + Cut * static_cast<double>(E.H * 0.8f * (K - 0.5f));
				const FVector Out = (Cut * 0.9 + Belly * (I % 2 == 0 ? 0.8 : -0.8) - E.F * 0.2).GetSafeNormal();
				Sim.Burst(Cfg.Bursts.Scrap, Emit(5.f, 1.3f, 2.4f, 1.2f, 1.f, 20.f, 0.03f + 0.05f * K), At, Out, Cfg.Metal);
				Sim.Burst(Cfg.Bursts.Sparks, Emit(5.f, 1.5f, 1.3f, 1.f, 1.f, 10.f, 0.03f + 0.05f * K), At, Out, Cfg.Fire.Hot);
			}
			Sim.Burst(Cfg.Bursts.Rock, Emit(5.f, 1.7f, 2.2f, 1.2f, 1.f, 30.f, 0.06f), E.Chest + Cut * static_cast<double>(E.H * 0.3f), Cut + UpZ * 0.4, Mix(Cfg.Metal, Cfg.Stone, 0.5f));
		}

		/** Sévère : une colonne de braises jaillit sous le boss, le traverse de bas en haut, puis l'ouvre en deux. */
		void ExecuteSevere(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FExecution& E)
		{
			const FBSVfxRamp& R = Cfg.SevereRamp;
			const FVector Root = E.Feet - E.F * static_cast<double>(E.R * 0.85f);
			// La colonne : un fût serré de langues, la plus haute au centre
			for (int32 I = 0; I < 7; ++I)
			{
				const float Off = static_cast<float>(I) - 3.f;
				const float K = 1.f - FMath::Abs(Off) / 3.6f;
				Tongue(Sim, R, Root + E.Side * static_cast<double>(Off * E.R * 0.15f) + E.F * static_cast<double>(20.f * Hash(I, 721)), E.H * (0.4f + 1.1f * K) / CmPerM, E.R * (0.2f + 0.16f * K) / CmPerM,
					0.5f + 0.1f * K, 1.7f + 0.8f * K, E.Side * static_cast<double>(0.03f * Off), 0.015f * FMath::Abs(Off));
			}
			// Son cœur, un trait blanc qui perce le crâne
			FBSVfxSpear Core;
			Core.Ramp = R;
			Core.Dir = UpZ;
			Core.From = Root;
			Core.LengthCm = E.H * 1.6f;
			Core.WidthCm = E.R * 0.34f;
			Core.Life = 0.5f;
			Core.Sweep = 0.2f;
			Core.Energy = 2.3f;
			Core.bStays = true;
			Sim.Add(Core);
			// Puis il s'ouvre : le feu sort par les deux flancs, en nappes qui s'écartent comme des vantaux
			for (int32 S = -1; S <= 1; S += 2)
			{
				for (int32 I = 0; I < 4; ++I)
				{
					const float K = static_cast<float>(I) / 3.f;
					const FVector At = E.Feet - E.F * static_cast<double>(E.R * 0.6f) + E.Side * static_cast<double>(static_cast<float>(S) * E.R * 0.08f) + UpZ * static_cast<double>(E.H * FMath::Lerp(0.22f, 0.8f, K));
					const FVector Out = (E.Side * static_cast<double>(S) + UpZ * static_cast<double>(FMath::Lerp(-0.1f, 0.85f, K)) - E.F * 0.1).GetSafeNormal();
					FBSVfxSpear Leaf;
					Leaf.Ramp = R;
					Leaf.From = At;
					Leaf.Dir = Out;
					Leaf.LengthCm = E.H * FMath::Lerp(0.5f, 0.72f, Hash(I + 4 * S, 722));
					Leaf.WidthCm = E.R * 0.3f;
					Leaf.Life = 0.36f;
					Leaf.Sweep = 0.3f;
					Leaf.Energy = 1.5f;
					Leaf.DelayS = 0.11f + 0.025f * K;
					Leaf.bStays = true;
					Sim.Add(Leaf);
				}
				Sim.Burst(Cfg.Bursts.Scrap, Emit(8.f, 1.3f, 2.2f, 1.3f, 1.f, 30.f, 0.12f), E.Chest + E.Side * static_cast<double>(static_cast<float>(S) * E.R * 0.4f), E.Side * static_cast<double>(S) + UpZ * 0.6, Mix(Cfg.Metal, R.Deep, 0.3f));
			}
			for (int32 I = 0; I < 4; ++I)
			{
				Sim.Burst(Cfg.Bursts.Embers, Emit(9.f, 2.6f, 1.7f, 1.1f, 1.f, E.R * 0.5f, 0.03f * static_cast<float>(I)), Root + UpZ * static_cast<double>(E.H * 0.25f * static_cast<float>(I + 1)), UpZ, R.Body);
			}
			Sim.Burst(Cfg.Bursts.Smoke, Emit(5.f, 1.6f, 1.2f, 1.1f, 0.6f, E.R * 0.4f, 0.2f), E.Chest + UpZ * static_cast<double>(E.H * 0.4f), UpZ, Cfg.Soot);
		}

		/** Brèche : un bras de muraille brisée part du sol, sur son flanc gauche, et s'écrase au point touché ; il éclate dans le sens du choc. */
		void ExecuteBreche(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FExecution& E)
		{
			const FBSVfxRamp Edge = RampartEdge(Cfg);
			constexpr float HitS = 0.09f;
			constexpr int32 Courses = 8;
			const FVector Root = FVector(E.Face.X, E.Face.Y, E.Feet.Z) - E.Side * static_cast<double>(E.R * 1.75f) + UpZ * 10.0;
			const FVector Way = (E.Face - Root).GetSafeNormal();
			const FVector Across = FVector::CrossProduct(E.F, Way).GetSafeNormal();
			const float Reach = static_cast<float>((E.Face - Root).Size());
			// Le bras : des moellons inégaux calés les uns sur les autres, chacun de travers, de plus en plus gros vers la tête
			for (int32 I = 0; I < Courses; ++I)
			{
				const float K = static_cast<float>(I) / static_cast<float>(Courses - 1);
				const int32 Row = I % 3 == 1 ? 3 : 2;
				for (int32 J = 0; J < Row; ++J)
				{
					const int32 Pick = 730 + I * 4 + J;
					const float Big = E.R * FMath::Lerp(0.26f, 0.44f, K) * FMath::Lerp(0.7f, 1.3f, Hash(Pick, 733)) * (Row == 3 ? 0.78f : 1.f);
					FBSVfxSpike Stone;
					Stone.Dir = (Way + Across * static_cast<double>(2.2f * (Hash(Pick, 734) - 0.5f)) + E.F * static_cast<double>(0.9f * (Hash(Pick, 735) - 0.5f))).GetSafeNormal();
					Stone.HeightCm = Big * FMath::Lerp(0.8f, 1.2f, Hash(Pick, 736));
					Stone.Base = Root + Way * static_cast<double>((Reach - Big) * K) + Across * static_cast<double>((static_cast<float>(J) - 0.5f * static_cast<float>(Row - 1)) * Big * 0.95f) - E.F * static_cast<double>(Big * 0.5f * Hash(Pick, 742));
					if (Pick % 3 != 0) { Stone.Face = (E.F * -1.0 + Across * static_cast<double>(1.8f * (Hash(Pick, 737) - 0.5f))).GetSafeNormal(); } // un sur trois reste une pierre brute
					Stone.WidthCm = Big;
					Stone.ThickCm = Big * FMath::Lerp(0.7f, 1.1f, Hash(Pick, 738));
					Stone.TopRatio = FMath::Lerp(0.6f, 0.95f, Hash(Pick, 739));
					Stone.Rise = 0.03f;
					Stone.DelayS = HitS * 0.65f * K; // la pierre court du sol jusqu'à lui
					Stone.Hold = HitS + 0.05f - Stone.DelayS - Stone.Rise;
					Stone.Fall = 0.07f;
					Stone.bSolid = true;
					Stone.bMonument = true;
					Stone.Color = Mix(RampartStone(Cfg, Pick), Cfg.Stone, FMath::Lerp(0.25f, 1.f, Hash(Pick, 740))) * FMath::Lerp(0.55f, 1.05f, Hash(Pick, 741));
					Stone.Seed = Pick;
					Sim.Add(Stone);
				}
			}
			// Le choc : un seul grand trait traverse dans le sens du coup, deux courts l'ouvrent
			for (int32 I = -1; I <= 1; ++I)
			{
				const FVector D = (Way + Across * static_cast<double>(0.5f * static_cast<float>(I))).GetSafeNormal();
				Spear(Sim, Edge, E.Face - E.F * 15.0 - D * static_cast<double>(I == 0 ? E.H * 0.12f : 0.f), D, E.H * (I == 0 ? 0.78f : 0.36f), E.R * (I == 0 ? 0.004f : 0.0024f), 0.32f, I == 0 ? 2.5f : 1.8f, 0.2f, HitS);
			}
			// Il éclate : de vrais blocs, lancés en gerbe au-delà du boss, presque rien ne revient
			for (int32 I = 0; I < 7; ++I)
			{
				const float Off = 2.f * (static_cast<float>(I) + 0.5f) / 7.f - 1.f;
				const FVector Out = (Way + Across * static_cast<double>(0.75f * Off) - E.F * 0.15).GetSafeNormal();
				const FVector At = E.Face + Across * static_cast<double>(Off * E.R * 0.35f) + Way * static_cast<double>(E.R * 0.25f);
				Sim.Burst(Cfg.Bursts.Rock, Emit(3.f, 2.1f, 2.7f, 1.3f, 1.f, 20.f, HitS), At, Out, Mix(RampartStone(Cfg, 760 + I), Cfg.Stone, 0.5f));
				Sim.Burst(Cfg.Bursts.Debris, Emit(3.f, 1.9f, 1.8f, 1.1f, 1.f, 20.f, HitS), At, Out, Mix(RampartStone(Cfg, 770 + I), Cfg.Stone, 0.5f));
			}
			Sim.Burst(Cfg.Bursts.Smoke, Emit(4.f, 2.6f, 0.6f, 0.7f, 0.5f, E.R * 0.3f, HitS), E.Face + Way * 60.0, Way, Cfg.BrecheRamp.Dust);
		}

		/** Demain-9 : l'aiguille des heures, pleine et massive, traverse le torse de part en part. Le verre casse à la sortie, puis l'écho rejoue le coup à côté. */
		void ExecuteDemain(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FExecution& E)
		{
			const FBSVfxRamp R = DemainGlow(Cfg.DemainRamp);
			constexpr float OutS = 0.07f, EchoS = 0.17f;
			const FVector Way = (E.F * 0.42 - E.Side * 0.85 + UpZ * 0.34).GetSafeNormal(); // entre par l'épaule droite côté caméra, ressort derrière le flanc gauche
			const float Before = E.H * 0.52f, Length = E.H * 1.6f;
			const FVector From = E.Face - Way * static_cast<double>(Before);
			// Le corps : métal sombre en losange effilé, comme une aiguille d'horloge ; le talon court, la pointe longue
			const auto Steel = [&](const FVector& Base, const FVector& Dir, float Long, int32 Seed)
			{
				FBSVfxSpike N;
				N.Base = Base;
				N.Dir = Dir;
				N.Face = E.F * -1.0;
				N.HeightCm = Long;
				N.WidthCm = E.H * 0.12f;
				N.ThickCm = E.H * 0.07f;
				N.TopRatio = 0.12f;
				N.Rise = 0.045f;
				N.Hold = 0.32f;
				N.Fall = 0.14f;
				N.bSolid = true;
				N.bMonument = true;
				N.Color = Mix(R.Body, Cfg.Metal, 0.62f);
				N.Seed = Seed;
				Sim.Add(N);
			};
			const FVector Heel = From + Way * static_cast<double>(Length * 0.2f);
			Steel(Heel, Way, Length * 0.8f, 780);
			Steel(Heel, Way * -1.0, Length * 0.2f, 781);
			// Sa lumière, collée au métal : une âme étroite et un halo large, qui percent le corps avec lui
			for (int32 I = 0; I < 2; ++I)
			{
				FBSVfxSpear Glow;
				Glow.Ramp = R;
				Glow.From = From - E.F * static_cast<double>(E.H * 0.05f);
				Glow.Dir = Way;
				Glow.LengthCm = Length;
				Glow.WidthCm = E.H * (I == 0 ? 0.07f : 0.2f);
				Glow.Life = I == 0 ? 0.62f : 0.4f;
				Glow.Sweep = 0.12f;
				Glow.Energy = I == 0 ? 2.5f : 0.7f;
				Glow.bStays = true;
				Sim.Add(Glow);
			}
			// Elle ressort : verre et ferraille giclent par l'autre flanc, dans son sens
			const FVector Exit = E.Face + Way * static_cast<double>(E.R * 1.35f);
			Sim.TimeShards(Exit, 14, 7.f, 0.4f, R.Body, &Cfg.DemainSilk);
			Sim.Burst(Cfg.Bursts.Scrap, Emit(14.f, 1.7f, 2.4f, 1.2f, 1.f, E.R * 0.2f, OutS), Exit, Way, Cfg.Metal);
			Sim.Burst(Cfg.Bursts.Sparks, Emit(14.f, 1.9f, 1.3f, 1.f, 1.f, 10.f, OutS), Exit, Way, R.Core);
			// L'écho : la même aiguille, sans matière, un temps plus tard et plus bas ; puis une petite, plus haut
			for (int32 I = 0; I < 2; ++I)
			{
				FBSVfxSpear Echo;
				Echo.Ramp = R;
				Echo.Dir = (Way + UpZ * (I == 0 ? -0.12 : 0.2)).GetSafeNormal();
				Echo.LengthCm = Length * (I == 0 ? 0.8f : 0.5f);
				Echo.From = E.Face + UpZ * static_cast<double>(E.H * (I == 0 ? -0.17f : 0.18f)) - Echo.Dir * static_cast<double>(Echo.LengthCm * 0.42f) - E.F * 20.0;
				Echo.WidthCm = E.H * (I == 0 ? 0.05f : 0.035f);
				Echo.Life = 0.3f;
				Echo.Sweep = 0.25f;
				Echo.Energy = I == 0 ? 1.3f : 0.9f;
				Echo.DelayS = EchoS + 0.07f * static_cast<float>(I);
				Sim.Add(Echo);
			}
		}
	}

	void BossExecution(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, FName HeroId, const FVector& Feet, const FVector& Impact, const FVector& Dir, float HeightCm, float RadiusCm)
	{
		FExecution E;
		E.Feet = Feet;
		E.F = Flat(Dir);
		E.Side = Yaw(E.F, 90.f);
		E.H = FMath::Clamp(HeightCm, 300.f, 620.f); // le boss est à genoux et la caméra tout près : à sa taille debout, le coup blanchissait l'image et cachait le corps
		E.R = RadiusCm;
		// Le point que la lame touche vraiment, sur la peau du torse effondré, côté caméra ; le cœur du corps est derrière lui
		E.Face = Impact;
		E.Chest = Impact + E.F * static_cast<double>(RadiusCm);
		Sim.FloorZ = static_cast<float>(Feet.Z);
		const FBSVfxRamp& R = HeroId == TEXT("severe") ? Cfg.SevereRamp : HeroId == TEXT("breche") ? Cfg.BrecheRamp : HeroId == TEXT("demain_9") ? Cfg.DemainRamp : Cfg.FantassinRamp;
		if (HeroId == TEXT("severe")) { ExecuteSevere(Sim, Cfg, E); }
		else if (HeroId == TEXT("breche")) { ExecuteBreche(Sim, Cfg, E); }
		else if (HeroId == TEXT("demain_9")) { ExecuteDemain(Sim, Cfg, E); }
		else { ExecuteFantassin(Sim, Cfg, E); }
		// Commun aux quatre : un éclat bref, et une lumière qui reste sur le boss au lieu de peindre le sol
		Flare(Sim, Cfg, E.Face, R.Core, E.H * 0.0032f);
		Light(Sim, E.Face - E.F * 40.0, Mix(R.Body, R.Core, 0.6f), 3.2f, E.H * 0.7f, 0.26f);
		// Le sol se lève sur la trace de ses pieds : deux sillons inégaux, derrière lui
		for (int32 I = 0; I < 10; ++I)
		{
			const float Foot = I % 2 == 0 ? -1.f : 1.f;
			const float K = static_cast<float>(I / 2) / 4.f;
			FBSVfxSpike Slab;
			Slab.Base = Feet + E.Side * static_cast<double>(Foot * RadiusCm * FMath::Lerp(0.55f, 1.15f, K)) + E.F * static_cast<double>(RadiusCm * FMath::Lerp(0.5f, 2.3f, K));
			Slab.Dir = (UpZ + E.F * 0.55 + E.Side * static_cast<double>(Foot * 0.35f)).GetSafeNormal();
			Slab.HeightCm = FMath::Lerp(35.f, 75.f, K) * FMath::Lerp(0.75f, 1.2f, Hash(I, 706)); // basses : elles passent entre l'œil et le héros
			Slab.WidthCm = Slab.HeightCm * 0.55f;
			Slab.Rise = 0.06f;
			Slab.Hold = 0.35f + 0.15f * Hash(I, 707);
			Slab.Fall = 0.35f;
			Slab.DelayS = 0.05f * K;
			Slab.bSolid = true;
			Slab.Color = Mix(Cfg.Stone, R.Dust, 0.25f + 0.25f * Hash(I, 708));
			Slab.Seed = 710 + I;
			Sim.Fit(Slab);
			Sim.Add(Slab);
		}
		Sim.Burst(Cfg.Bursts.Debris, Emit(8.f, 1.3f, 1.2f, 1.1f, 1.f, RadiusCm), Feet + UpZ * 15.0, UpZ + E.F * 0.7, Cfg.Stone);
	}

	void DemainUltimate(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float RadiusCm)
	{
		const float R = RadiusCm > 0.f ? RadiusCm : 400.f;
		const FBSVfxRamp& Ramp = Cfg.DemainRamp;
		const float Full = Cfg.Demain9.N(TEXT("aaa.volume_energy"));
		Sim.FloorZ = static_cast<float>(Feet.Z);
		const FBSVfxKeepIn Keep(Sim, Feet, FVector(1, 0, 0), R, 180.f);
		// Premier temps : une seule aiguille immense tombe du ciel, l'heure exacte
		// Son corps garde la couleur : le blanc ne vit qu'au cœur, un halo large fond les bords dans l'air
		const FBSVfxRamp Warm = DemainGlow(Ramp);
		Spear(Sim, Warm, Feet + UpZ * 760.0, UpZ * -1.0, 745.f, 0.44f, 0.26f, Full * 1.35f, 0.22f, 0.f, 560.f);
		Spear(Sim, Warm, Feet + UpZ * 760.0, UpZ * -1.0, 745.f, 1.25f, 0.3f, Full * 0.22f, 0.22f, 0.f, 560.f);
		// Le cadran : douze heures dressées juste en dedans du bord du coup, qui s'allument l'une après l'autre dans le sens de l'horloge.
		// Quatre grandes (midi, trois, six, neuf) et huit courtes : on lit une horloge, jamais un cercle au sol
		constexpr int32 HoursN = 12;
		for (int32 I = 0; I < HoursN; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), 30.f * static_cast<float>(I));
			const bool bQuarter = I % 3 == 0;
			FBSVfxSpear Hour;
			Hour.Ramp = Warm;
			Hour.From = Feet + D * static_cast<double>(R * 0.94f) + UpZ * 12.0;
			Hour.Dir = (UpZ + D * 0.1).GetSafeNormal();
			Hour.LengthCm = bQuarter ? 360.f : 170.f;
			Hour.WidthCm = bQuarter ? 30.f : 15.f;
			Hour.Life = 0.62f - 0.022f * static_cast<float>(I);
			Hour.Sweep = 0.14f;
			Hour.Energy = Full * (bQuarter ? 0.7f : 0.5f);
			Hour.DelayS = 0.05f + 0.022f * static_cast<float>(I);
			Hour.NearCm = 520.f;
			Hour.bStays = true;
			Hour.bRing = true;
			Hour.RingAt = Feet;
			Unveil(Sim, Hour);
			Sim.Add(Hour);
		}
		Flare(Sim, Cfg, Feet + UpZ * 60.0, Ramp.Body, 1.5f);
		// La lumière tient dans le coup : elle dore le pied de l'aiguille, le reste du sol garde sa pierre
		Light(Sim, Feet + UpZ * 110.0, Ramp.Body, 3.2f, R * 0.85f, 0.16f);
		Light(Sim, Feet + UpZ * 190.0, Ramp.Body, 1.8f, R * 1.0f, 0.34f, 0.04f, 0.12f);
		// Deuxième temps : l'instant casse. Le sol se soulève en rayons jusqu'au bord exact, de plus en plus haut
		constexpr float Beat = 0.13f;
		const float Turn = 40.f * Hash(FMath::RoundToInt(static_cast<float>(Feet.X + Feet.Y)), 7);
		for (int32 I = 0; I < 7; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), Turn + 360.f / 7.f * (static_cast<float>(I) + 0.45f * Hash(I, 4)));
			for (int32 K = 0; K < 4; ++K)
			{
				const int32 Pick = I * 5 + K;
				const float Far = 0.3f + 0.22f * static_cast<float>(K);
				FBSVfxSpike Slate;
				Slate.Base = Feet + Yaw(D, 9.f * (Hash(Pick, 8) - 0.5f)) * static_cast<double>(R * Far);
				Slate.Dir = (UpZ + D * static_cast<double>(0.35f + 0.5f * Far)).GetSafeNormal();
				Slate.HeightCm = FMath::Min(R * 0.3f, 130.f) * (0.35f + 0.75f * Far) * FMath::Lerp(0.75f, 1.2f, Hash(Pick, 9));
				Slate.WidthCm = Slate.HeightCm * 0.42f;
				Slate.Rise = 0.05f;
				Slate.Hold = 0.22f + 0.12f * Hash(Pick, 10);
				Slate.Fall = 0.3f;
				Slate.DelayS = Beat + 0.025f * static_cast<float>(K);
				Slate.bSolid = true;
				Slate.Color = Mix(Cfg.Stone, FLinearColor(0.02f, 0.02f, 0.022f), 0.2f + 0.3f * Hash(Pick, 11)); // pierre franche et sombre : teintée, elle virait au kaki
				Slate.Seed = Pick;
				Sim.Fit(Slate);
				Sim.Add(Slate);
				if (K >= 2) { RampartGlint(Sim, Warm, Slate, D); } // l'instant luit dans la cassure, sur les deux rangs du bord
			}
			if (I % 4 == 0) { DemainLance(Sim, Cfg, Feet + D * static_cast<double>(R * 0.3f) + UpZ * static_cast<double>(FMath::Lerp(35.f, 110.f, Hash(I, 5))), D, R * 0.86f, 0.14f, 0.26f, 1.f, Beat); }
		}
		// Trace : l'aiguille reste en éclats suspendus à la verticale, puis lâche
		for (int32 I = 0; I < 7; ++I)
		{
			FBSVfxSpear Left;
			const float H = Hash(I, 12);
			Left.From = Feet + UpZ * static_cast<double>(60.f + 78.f * static_cast<float>(I)) + Yaw(FVector(1, 0, 0), 137.f * static_cast<float>(I)) * static_cast<double>(16.f + 26.f * H);
			Left.Dir = (UpZ + Yaw(FVector(1, 0, 0), 137.f * static_cast<float>(I)) * static_cast<double>(0.15f + 0.4f * H)).GetSafeNormal();
			Left.LengthCm = 46.f + 40.f * H;
			Left.WidthCm = 13.f;
			Left.Life = 0.36f + 0.24f * H;
			Left.Sweep = 0.08f;
			Left.Energy = Full * 0.8f;
			Left.bStays = true;
			Left.DelayS = Beat + 0.05f;
			Left.Ramp = Warm;
			Sim.Add(Left);
		}
		Sim.TimeShards(Feet + UpZ * 90.0, 16, 6.f, 0.5f, Ramp.Body, &Cfg.DemainSilk);
		FBSVfxEmit Dust = Emit(6.f, 1.6f, 0.75f, 0.9f, 0.55f, R * 0.4f);
		Dust.DelayS = Beat;
		Sim.Burst(Cfg.Bursts.Smoke, Dust, Feet + UpZ * 15.0, UpZ * 0.3, Ramp.Dust);
		FBSVfxEmit Chips = Emit(14.f, 1.2f, 1.1f, 1.f, 1.f, R * 0.35f);
		Chips.DelayS = Beat;
		Sim.Burst(Cfg.Bursts.Debris, Chips, Feet + UpZ * 12.0, UpZ, Cfg.Stone);
	}

	namespace
	{
		/** Dégradé d'un effet d'objet : cœur clair, corps à la couleur de l'effet, bord sombre. Chaque famille (Form) a son
		 *  cœur (<forme>.white) : lame très claire, garde presque mate, soin doux ; sinon la valeur commune. */
		FBSVfxRamp ItemRamp(const FBSVfxSheet& S, const FLinearColor& Color, const TCHAR* Form = TEXT("common"))
		{
			FBSVfxRamp R;
			R.Core = Mix(Color, FLinearColor(1.f, 1.f, 1.f), S.Json.NumberOr(FString(Form) + TEXT(".white"), S.N(TEXT("white"))));
			R.Body = Color;
			R.Deep = Mix(Color, FLinearColor(0.f, 0.f, 0.f), S.N(TEXT("deep")));
			R.Dust = R.Deep;
			return R;
		}

		/** Angle de départ propre à l'endroit : deux explosions voisines ne se ressemblent pas. */
		float ItemTurn(const FVector& At) { return 360.f * Hash(FMath::RoundToInt(static_cast<float>(At.X * 0.31 + At.Y * 0.17)), 5); }
	}

	void ItemBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color, float Density)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("burst"));
		const float M = FMath::Clamp(RadiusCm / CmPerM, 0.5f, S.N(TEXT("max_radius")));
		const float Turn = ItemTurn(Center);
		// En foule, chaque éclat baisse d'un ton et n'éclaire plus le sol : les ennemis restent lisibles dessous
		const bool bCrowd = Density < 0.7f;
		const float Energy = S.N(TEXT("burst.energy")) * (bCrowd ? 0.5f : 1.f);
		// Éclats de fer : le corps vole en morceaux, plantés un instant jusqu'au rayon qui frappe. Aucune goutte, aucun croissant
		const int32 Shards = bCrowd ? 2 : S.I(TEXT("burst.shards"));
		for (int32 I = 0; I < Shards; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), Turn + 360.f * (static_cast<float>(I) + 0.6f * Hash(I, 22)) / static_cast<float>(FMath::Max(Shards, 1)));
			const float Far = I % 3 == 2 ? FMath::Lerp(0.35f, 0.6f, Hash(I, 23)) : FMath::Lerp(0.8f, 0.96f, Hash(I, 23));
			FBSVfxSpike P;
			P.HeightCm = S.N(TEXT("burst.shard_height")) * CmPerM * FMath::Lerp(0.5f, 1.2f, Hash(I, 24)) * (bCrowd ? 0.75f : 1.f);
			P.WidthCm = P.HeightCm * FMath::Lerp(0.22f, 0.42f, Hash(I, 25));
			P.Base = Center + D * static_cast<double>(RadiusCm * Far - P.HeightCm * 0.55f);
			P.Dir = (UpZ + D * static_cast<double>(FMath::Lerp(0.6f, 1.3f, Hash(I, 21)))).GetSafeNormal();
			P.Rise = 0.05f;
			P.Hold = bCrowd ? 0.09f : S.N(TEXT("burst.hold_s"), 0.09f);
			P.Fall = 0.24f;
			P.DelayS = 0.05f * Far;
			P.bSolid = true;
			P.Color = Mix(Color, Cfg.Metal, 0.35f + 0.45f * Hash(I, 26));
			P.Seed = I + FMath::RoundToInt(Turn);
			Sim.Add(P);
		}
		// Le souffle qui les lance : quelques entailles droites, du cœur vers le bord
		const int32 Cuts = bCrowd ? 2 : FMath::Clamp(FMath::RoundToInt(2.f + M), 4, 7);
		for (int32 I = 0; I < Cuts; ++I)
		{
			const FVector D = (Yaw(FVector(1, 0, 0), Turn + 40.f + 137.5f * static_cast<float>(I)) + UpZ * static_cast<double>(FMath::Lerp(0.05f, 0.5f, Hash(I, 27)))).GetSafeNormal();
			Spear(Sim, R, Center + UpZ * 60.0 + D * 25.0, D, RadiusCm * FMath::Lerp(0.55f, 0.85f, Hash(I, 28)), 0.16f, S.N(TEXT("burst.slab_s")) * 0.75f, Energy * 1.2f, 0.3f);
		}
		// En foule, aucun éclair : une dizaine d'étoiles blanches cachait les corps qui tombent
		if (!bCrowd) { Flare(Sim, Cfg, Center + UpZ * 55.0, Color, S.N(TEXT("burst.flare")) + 0.1f * M); }
		// Semées sur la moitié du rayon et ternies : nées au même point, elles faisaient une étoile blanche
		Sim.Burst(Cfg.Bursts.Sparks, Emit((S.N(TEXT("burst.sparks")) + 3.f * M) * Density * (bCrowd ? 0.4f : 1.f), 0.9f, 0.8f, 1.f, 0.3f, RadiusCm * 0.5f), Center + UpZ * 25.0, UpZ, Mix(Color, R.Deep, 0.35f));
		Sim.Burst(Cfg.Bursts.Debris, Emit(S.N(TEXT("burst.debris"))), Center + UpZ * 10.0, UpZ, Cfg.Stone);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(S.N(TEXT("burst.smoke")), 1.f, 0.6f, 0.8f, 0.55f, RadiusCm * 0.4f), Center + UpZ * 15.0, UpZ, Cfg.Soot);
		if (!bCrowd) { Light(Sim, Center + UpZ * 80.0, Color, S.N(TEXT("burst.light")), RadiusCm * 1.5f, 0.18f); }
	}

	void ItemSlash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, float HalfCm, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FVector Way(To.X - From.X, To.Y - From.Y, 0.0);
		const float Dist = static_cast<float>(Way.Size());
		if (Dist < 20.f)
		{
			return;
		}
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("slash"));
		const FVector F = Flat(Way);
		const FVector Side = Yaw(F, 90.f);
		const float Life = S.N(TEXT("slash.life_s"));
		const float Energy = S.N(TEXT("slash.energy"));
		// Un seul grand croissant couché, large comme le coup, qui file ; un second plus pâle le suit
		const float R0 = FMath::Max(HalfCm * 1.35f, 55.f);
		for (int32 I = 0; I < 2; ++I)
		{
			FBSVfxBlade B;
			B.Ramp = R;
			B.Center = From - F * (static_cast<double>(R0) * 0.6);
			B.Dir = F;
			B.R0 = B.R1 = R0;
			B.HalfDeg = I == 0 ? 64.f : 42.f;
			B.WidthCm = S.N(TEXT("slash.width")) * CmPerM * (I == 0 ? 1.f : 0.6f);
			B.ThickCm = B.WidthCm * 0.5f;
			B.Side = 0.f;
			B.TiltDeg = 34.f; // dressée en travers de la course : une vague de lame, pas un arc d'épée
			B.Life = Life;
			B.Energy = Energy * (I == 0 ? 1.f : 0.4f);
			B.TravelCm = Dist;
			B.TravelS = S.N(TEXT("slash.travel_s"));
			B.DelayS = 0.04f * static_cast<float>(I);
			Sim.Add(B);
		}
		// Les deux bords du couloir tranché restent un instant : longueur et largeur se lisent d'un coup d'œil
		for (int32 J = -1; J <= 1; J += 2)
		{
			Spear(Sim, R, From + Side * static_cast<double>(static_cast<float>(J) * HalfCm) - UpZ * 45.0, F, Dist, S.N(TEXT("slash.edge")), Life * 1.15f, Energy * 0.55f, 0.55f, 0.03f);
		}
		// Copeaux soulevés le long de la course, d'un bord à l'autre
		const int32 Lifts = FMath::Clamp(FMath::RoundToInt(Dist / 150.f), 2, 7);
		for (int32 I = 0; I < Lifts; ++I)
		{
			const float T = (static_cast<float>(I) + 0.6f) / static_cast<float>(Lifts);
			const float Off = (Hash(I, 61) * 1.6f - 0.8f) * HalfCm;
			Tongue(Sim, R, From + F * (Dist * T) + Side * static_cast<double>(Off) - UpZ * 80.0, FMath::Lerp(0.5f, 0.9f, Hash(I, 62)), 0.09f, 0.24f, Energy * 0.5f, F * 0.4, S.N(TEXT("slash.travel_s")) * T);
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(4.f + 2.f * Dist / CmPerM, 0.8f), From + F * (Dist * 0.85f), F + UpZ * 0.3, Mix(Color, R.Core, 0.5f));
		Light(Sim, From + F * (Dist * 0.5f), Color, S.N(TEXT("slash.light")), Dist * 0.6f + 200.f, Life * 0.7f);
	}

	void ItemDart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, float HalfCm, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FVector Way(To.X - From.X, To.Y - From.Y, 0.0);
		const float Dist = static_cast<float>(Way.Size());
		if (Dist < 20.f)
		{
			return;
		}
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("dart"));
		const FVector F = Flat(Way), Side = Yaw(F, 90.f);
		const float Life = S.N(TEXT("dart.life_s")), Energy = S.N(TEXT("dart.energy")), Width = S.N(TEXT("dart.width"));
		// Une volée de fers fins qui remplit la largeur du coup : le premier au centre, les autres en retard sur les bords
		for (int32 I = 0; I < 5; ++I)
		{
			const float Off = (I == 0 ? 0.f : (I % 2 == 0 ? 1.f : -1.f) * (I < 3 ? 0.5f : 0.95f)) * HalfCm;
			const float Start = Dist * 0.09f * static_cast<float>((I + 1) / 2);
			Spear(Sim, R, From + F * static_cast<double>(Start) + Side * static_cast<double>(Off) + UpZ * static_cast<double>(16.f * (Hash(I, 97) - 0.5f)), F, Dist - Start,
				Width * (I == 0 ? 1.7f : 1.f), Life, Energy * (I == 0 ? 1.f : 0.7f), 0.5f, 0.025f * static_cast<float>(I));
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(5.f, 0.8f), To, F * -0.6 + UpZ, Mix(Color, R.Core, 0.4f));
	}

	void ItemArc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FVector Way = To - From;
		const float Dist = static_cast<float>(Way.Size());
		if (Dist < 20.f)
		{
			return;
		}
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("arc"));
		const FVector F = Way.GetSafeNormal();
		const FVector Across = Yaw(Flat(Way), 90.f);
		const int32 Seed = FMath::RoundToInt(static_cast<float>(From.X + To.Y));
		const float Energy = S.N(TEXT("arc.energy"));
		const float Life = S.N(TEXT("arc.life_s"));
		const float Swing = FMath::Min(S.N(TEXT("arc.swing")) * CmPerM, Dist * 0.16f);
		// Trait brisé tendu en l'air de corps à corps : jamais au sol, jamais en racines
		const int32 Links = FMath::Clamp(FMath::RoundToInt(Dist / 110.f), 3, 6);
		FVector Last = From;
		for (int32 I = 1; I <= Links; ++I)
		{
			const float T = static_cast<float>(I) / static_cast<float>(Links);
			const float Flip = (I % 2 == 0 ? 1.f : -1.f) * FMath::Lerp(0.6f, 1.f, Hash(I + Seed, 63));
			const FVector Next = I == Links ? To : From + Way * static_cast<double>(T) + Across * static_cast<double>(Swing * Flip) + UpZ * static_cast<double>(Swing * (Hash(I + Seed, 64) * 1.4f - 0.3f));
			const FVector Leg = Next - Last;
			// Les segments se chevauchent et meurent ensemble : une ligne brisée qui s'amincit, jamais un pointillé
			const float Start = 0.006f * static_cast<float>(I);
			Spear(Sim, R, Last - Leg * 0.22, Leg.GetSafeNormal(), static_cast<float>(Leg.Size()) * 1.44f, S.N(TEXT("arc.width")), Life - Start, Energy, 0.12f, Start);
			Last = Next;
		}
		Flare(Sim, Cfg, To, R.Core, S.N(TEXT("arc.flare")));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("arc.sparks")), 0.9f, 0.9f), To, F + UpZ * 0.4, Mix(Color, R.Core, 0.6f));
		Light(Sim, To, Color, S.N(TEXT("arc.light")), 380.f, Life);
	}

	void ItemRail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FVector Way = To - From;
		const float Dist = static_cast<float>(Way.Size());
		if (Dist < 20.f)
		{
			return;
		}
		ItemArc(Sim, Cfg, From, To, Color);
		// Colonnes de foudre dressées le long du passage, du départ à l'arrivée
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("arc"));
		const int32 Posts = FMath::Clamp(FMath::RoundToInt(Dist / 110.f), 2, 6);
		const FVector Across = Yaw(Flat(Way), 90.f);
		for (int32 I = 0; I < Posts; ++I)
		{
			const float T = (static_cast<float>(I) + 0.5f) / static_cast<float>(Posts);
			const FVector Foot = From + Way * static_cast<double>(T) + Across * static_cast<double>((I % 2 == 0 ? 35.f : -35.f)) - UpZ * 85.0;
			Spear(Sim, R, Foot, (UpZ + Across * (I % 2 == 0 ? 0.25 : -0.25)).GetSafeNormal(), FMath::Lerp(130.f, 200.f, Hash(I, 65)), S.N(TEXT("arc.width")) * 0.9f, 0.28f, S.N(TEXT("arc.energy")) * 0.8f, 0.2f, 0.03f * static_cast<float>(I));
		}
	}

	void ItemShard(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FVector Way = To - From;
		const float Dist = static_cast<float>(Way.Size());
		if (Dist < 20.f)
		{
			return;
		}
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("shard"));
		const FVector F = Way.GetSafeNormal();
		const float Life = S.N(TEXT("shard.life_s"));
		// Un éclat épais qui part, sa traîne fine derrière lui, et trois pointes à l'impact
		Spear(Sim, R, From, F, Dist, S.N(TEXT("shard.width")), Life, S.N(TEXT("shard.energy")), 0.4f);
		Spear(Sim, R, From, F, Dist * 0.85f, S.N(TEXT("shard.width")) * 0.35f, Life * 1.5f, S.N(TEXT("shard.energy")) * 0.5f, 0.3f);
		for (int32 I = -1; I <= 1; ++I)
		{
			const FVector D = (Yaw(Flat(Way), 38.f * static_cast<float>(I)) + UpZ * 0.45).GetSafeNormal();
			Spear(Sim, R, To, D, 70.f, S.N(TEXT("shard.width")) * 0.7f, 0.2f, S.N(TEXT("shard.energy")) * 0.8f, 0.3f, Life * 0.4f);
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(5.f, 0.8f, 0.8f, 1.f, 0.35f, 30.f), To, F * -1.0 + UpZ * 0.6, Color);
	}

	void ItemWhirl(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("whirl"));
		const float Turn = ItemTurn(Center);
		// Deux lames opposées, très penchées et à deux hauteurs : une croix qui tourne, jamais un cercle
		for (int32 I = 0; I < 2; ++I)
		{
			const float K = static_cast<float>(I);
			FBSVfxBlade B;
			B.Ramp = R;
			B.Center = Center + UpZ * static_cast<double>(64.f + 84.f * K);
			B.Dir = Yaw(FVector(1, 0, 0), Turn + 172.f * K);
			B.R0 = RadiusCm * 0.55f;
			B.R1 = RadiusCm * FMath::Lerp(1.f, 0.82f, K * 0.5f);
			B.HalfDeg = S.N(TEXT("whirl.half_deg")) * 0.72f;
			B.WidthCm = S.N(TEXT("whirl.width")) * CmPerM;
			B.ThickCm = B.WidthCm * 0.35f;
			B.Side = 1.f;
			B.Sweep = 0.55f;
			B.TiltDeg = I == 1 ? -30.f : 24.f;
			B.NearCm = 280.f;
			B.Life = S.N(TEXT("whirl.life_s"));
			B.Energy = S.N(TEXT("whirl.energy"));
			B.DelayS = 0.05f * K;
			Sim.Add(B);
		}
		// Le tour soulève la poussière au ras du sol, dans le sens de la lame
		for (int32 I = 0; I < 6; ++I)
		{
			const FVector D = Yaw(FVector(1, 0, 0), Turn + 60.f * static_cast<float>(I) + 25.f * Hash(I, 79));
			Sim.Burst(Cfg.Bursts.Smoke, Emit(1.f, 1.3f, 0.55f, 0.6f, 0.5f, 10.f, 0.02f * static_cast<float>(I)), Center + D * static_cast<double>(RadiusCm * 0.7f) + UpZ * 12.0, Yaw(D, 65.f) + UpZ * 0.15, Cfg.Soot);
		}
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("whirl.sparks")), 1.1f, 0.9f, 0.8f, 0.35f, RadiusCm * 0.5f), Center + UpZ * 90.0, UpZ, Color);
		Light(Sim, Center + UpZ * 110.0, Color, S.N(TEXT("whirl.light")), RadiusCm * 1.8f, 0.25f);
	}

	void ItemRampart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("rampart"));
		const float Turn = ItemTurn(Center);
		// Plaques dressées qui poussent vers l'extérieur en deux rangs décalés, avec des brèches entre elles
		const int32 PerRow = S.I(TEXT("rampart.plates"));
		for (int32 Row = 0; Row < 2; ++Row)
		{
			for (int32 I = 0; I < PerRow; ++I)
			{
				const int32 Id = Row * PerRow + I;
				const float Deg = Turn + 360.f * (static_cast<float>(I) + 0.5f * static_cast<float>(Row) + 0.35f * Hash(Id, 66)) / static_cast<float>(FMath::Max(PerRow, 1));
				const FVector Out = Yaw(FVector(1, 0, 0), Deg);
				FBSVfxSpike P;
				P.Base = Center + Out * static_cast<double>(RadiusCm * (Row == 0 ? 0.45f : 0.86f));
				P.Dir = (UpZ + Out * 0.55).GetSafeNormal();
				P.HeightCm = S.N(TEXT("rampart.height")) * CmPerM * FMath::Lerp(0.75f, 1.15f, Hash(Id, 67)) * (Row == 0 ? 0.8f : 1.f);
				P.WidthCm = S.N(TEXT("rampart.width")) * CmPerM;
				P.Rise = 0.07f;
				P.Hold = S.N(TEXT("rampart.hold_s"));
				P.Fall = 0.14f;
				P.DelayS = 0.05f * static_cast<float>(Row);
				P.Energy = S.N(TEXT("rampart.energy"));
				P.Color = Mix(Cfg.Metal, Color, 0.45f);
				P.bSolid = true;
				Sim.Add(P);
				// Arête usée qui accroche la lumière, et poussière au pied
				const FVector Lat = Yaw(Out, 90.f);
				Spear(Sim, R, P.Base + Lat * static_cast<double>(P.WidthCm * 0.42f), P.Dir, P.HeightCm * 0.92f, 0.055f, P.Rise + P.Hold + P.Fall, 1.5f, 0.2f, P.DelayS);
				if (Id % 2 == 0) { Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 0.7f, 0.45f, 0.7f, 0.6f, 18.f, P.DelayS), P.Base + UpZ * 10.0, Out + UpZ * 0.5, Cfg.Soot); }
			}
		}
		Sim.Burst(Cfg.Bursts.Debris, Emit(S.N(TEXT("rampart.debris")), 1.1f, 1.f, 1.f, 1.f, RadiusCm * 0.5f), Center + UpZ * 10.0, UpZ, Cfg.Stone);
		Sim.Burst(Cfg.Bursts.Smoke, Emit(4.f, 1.2f, 0.7f, 0.8f, 0.5f, RadiusCm * 0.6f), Center + UpZ * 15.0, UpZ, Cfg.Soot);
		Light(Sim, Center + UpZ * 80.0, Color, S.N(TEXT("rampart.light")), RadiusCm * 2.f, 0.22f);
	}

	void ItemStar(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color, float Density)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("star"));
		const float Turn = ItemTurn(Center);
		const FVector Heart = Center + UpZ * 75.0;
		// Rayons lancés du cœur jusqu'au bord qui frappe, longs et courts en alternance
		const int32 Rays = FMath::Max(FMath::RoundToInt(static_cast<float>(S.I(TEXT("star.rays"))) * Density), 4);
		for (int32 I = 0; I < Rays; ++I)
		{
			const FVector Out = Yaw(FVector(1, 0, 0), Turn + 360.f * (static_cast<float>(I) + 0.4f * Hash(I, 68)) / static_cast<float>(Rays));
			const FVector D = (Out + UpZ * static_cast<double>(FMath::Lerp(-0.08f, 0.3f, Hash(I, 69)))).GetSafeNormal();
			const bool bLong = I % 2 == 0;
			Spear(Sim, R, Heart + D * 30.0, D, RadiusCm * (bLong ? 1.f : 0.6f) - 30.f, S.N(TEXT("star.width")) * (bLong ? 1.f : 0.65f), S.N(TEXT("star.life_s")), S.N(TEXT("star.energy")), 0.4f, bLong ? 0.f : 0.035f);
		}
		Flare(Sim, Cfg, Heart, Color, S.N(TEXT("star.flare")));
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("star.embers")) * Density, 1.f, 0.9f, 0.9f, 0.6f, RadiusCm * 0.4f), Heart, UpZ, Color);
		Light(Sim, Heart, Color, S.N(TEXT("star.light")), RadiusCm * 2.f, 0.22f);
	}

	void ItemCross(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("cross"));
		const FVector Heart = Center + UpZ * 95.0;
		const float Turn = ItemTurn(Center);
		// Sentence : deux entailles en croix qui traversent la zone, l'une après l'autre
		for (int32 I = 0; I < 2; ++I)
		{
			const float Sign = I == 0 ? 1.f : -1.f;
			const FVector D = (Yaw(FVector(0, 1, 0), 25.f * (Hash(I, 70) - 0.5f) + 0.1f * Turn) * static_cast<double>(Sign) + UpZ * -0.75).GetSafeNormal();
			Spear(Sim, R, Heart - D * static_cast<double>(RadiusCm * 0.95f), D, RadiusCm * 1.9f, S.N(TEXT("cross.width")), S.N(TEXT("cross.life_s")), S.N(TEXT("cross.energy")), 0.35f, 0.07f * static_cast<float>(I));
		}
		Flare(Sim, Cfg, Heart, Color, S.N(TEXT("cross.flare")));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("cross.sparks")) * 0.7f, 1.2f, 0.8f, 1.f, 0.35f, RadiusCm * 0.4f), Heart, UpZ, Color);
		Light(Sim, Heart, Color, S.N(TEXT("cross.light")), RadiusCm * 2.f, 0.22f);
	}

	void ItemBloom(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("bloom"));
		const float Turn = ItemTurn(Center);
		// Vie partagée : des filets partent du bord exact de la zone et rentrent dans le héros en s'enroulant
		const int32 N = S.I(TEXT("bloom.flames"));
		for (int32 I = 0; I < N; ++I)
		{
			const float Deg = Turn + 360.f * (static_cast<float>(I) + 0.5f * Hash(I, 70)) / static_cast<float>(FMath::Max(N, 1));
			const FVector Out = Yaw(FVector(1, 0, 0), Deg);
			FBSVfxWisp W;
			W.From = Center + Out * static_cast<double>(RadiusCm * FMath::Lerp(0.8f, 0.97f, Hash(I, 71))) + UpZ * 10.0;
			W.To = Center + Out * 12.0 + UpZ * 105.0;
			W.Lift = Yaw(Out, 80.f) * static_cast<double>(RadiusCm * 0.5f) + UpZ * static_cast<double>(S.N(TEXT("bloom.height")) * CmPerM * FMath::Lerp(0.5f, 1.3f, Hash(I, 74)));
			W.Life = S.N(TEXT("bloom.life_s")) * FMath::Lerp(0.8f, 1.2f, Hash(I, 75));
			W.Tail = 0.5f;
			W.RadiusCm = FMath::Lerp(4.f, 8.f, Hash(I, 76));
			W.Energy = S.N(TEXT("bloom.energy")) * 1.5f;
			W.DelayS = S.N(TEXT("bloom.open_s")) * Hash(I, 77);
			W.bFree = true;
			W.Ramp = R;
			Sim.Add(W);
			if (I % 3 == 0) { Sim.Burst(Cfg.Bursts.Embers, Emit(2.f, 0.6f, 0.8f, 0.7f, 1.f, 12.f), W.From, UpZ, Mix(Color, R.Core, 0.3f)); }
		}
		ItemPulse(Sim, Cfg, Center, Color);
	}

	namespace
	{
		/** Fumée des gestes : la suie sans son brun, qui tirait vers l'orange réservé au feu. */
		FLinearColor AshDust(const FBSVfxConfig& Cfg) { return Mix(Cfg.Soot, FLinearColor(0.055f, 0.058f, 0.062f), 0.85f); }

		/** Tige qui sort de Base le long de Dir, tient HoldS, puis rentre : la matière des objets posés. bSolid : fer ou pierre, sinon lumière. */
		void Stick(FBSVfxSim& Sim, const FVector& Base, const FVector& Dir, float LengthCm, float WidthCm, float HoldS, const FLinearColor& Color, float Energy, bool bSolid, float DelayS = 0.f, int32 Seed = 0)
		{
			FBSVfxSpike P;
			P.Base = Base;
			P.Dir = Dir.GetSafeNormal();
			P.HeightCm = LengthCm;
			P.WidthCm = WidthCm;
			P.Rise = 0.07f;
			P.Hold = FMath::Max(HoldS - P.Rise - DelayS, 0.03f); // l'objet rentre au moment où il part, pas après
			P.Fall = 0.12f;
			P.DelayS = DelayS;
			P.Energy = Energy;
			P.bSolid = bSolid;
			P.Color = Color;
			P.Seed = Seed;
			Sim.Add(P);
		}

		/** Pièce ouvrée (fer, verre) : une plaque nette, tournée vers Face, qui monte, tient et rentre comme une tige. */
		void Plate(FBSVfxSim& Sim, const FVector& Base, const FVector& Dir, const FVector& Face, const FVector& SizeCm, float TopRatio, float HoldS, const FLinearColor& Color, float DelayS = 0.f)
		{
			FBSVfxSpike P;
			P.Base = Base;
			P.Dir = Dir.GetSafeNormal();
			P.WidthCm = static_cast<float>(SizeCm.X);
			P.ThickCm = static_cast<float>(SizeCm.Y);
			P.HeightCm = static_cast<float>(SizeCm.Z);
			P.Face = Face;
			P.TopRatio = TopRatio;
			P.Rise = 0.06f;
			P.Hold = FMath::Max(HoldS - P.Rise - DelayS, 0.03f);
			P.Fall = 0.12f;
			P.DelayS = DelayS;
			P.bSolid = true;
			P.Color = Color;
			Sim.Add(P);
		}

		/** Une moitié de sablier : son verre noir, large à Base, serré au bout de Dir, et ses quatre arêtes qui luisent. */
		void Bulb(FBSVfxSim& Sim, const FBSVfxRamp& R, const FVector& Base, const FVector& Dir, const FVector& Face, float HighCm, float HoldS, const FLinearColor& Metal, float Energy)
		{
			constexpr float Wide = 118.f;
			const FVector D = Dir.GetSafeNormal(), Lat = FVector::CrossProduct(D, Face).GetSafeNormal(), Out = FVector::CrossProduct(Lat, D).GetSafeNormal();
			Plate(Sim, Base - D * 12.0, D, Face, FVector(Wide * 1.18f, Wide * 1.18f, 13.f), 0.94f, HoldS, Metal);
			Plate(Sim, Base, D, Face, FVector(Wide, Wide, HighCm), 0.1f, HoldS, FLinearColor(0.018f, 0.016f, 0.024f));
			for (int32 I = 0; I < 4; ++I)
			{
				const FVector Corner = (Lat * (I % 2 == 0 ? 0.52 : -0.52) + Out * (I < 2 ? 0.52 : -0.52)) * static_cast<double>(Wide);
				const FVector Way = D * static_cast<double>(HighCm) - Corner * 0.88;
				Stick(Sim, Base + Corner, Way, static_cast<float>(Way.Size()), 7.f, HoldS, I % 2 == 0 ? R.Core : R.Body, Energy, false);
			}
		}

		/** Fil libre d'un point à l'autre, en courbe. */
		void Thread(FBSVfxSim& Sim, const FBSVfxRamp& R, const FVector& From, const FVector& To, const FVector& Lift, float LifeS, float RadiusCm, float Energy, float DelayS = 0.f, float EndFlareM = 0.f)
		{
			FBSVfxWisp W;
			W.From = From;
			W.To = To;
			W.Lift = Lift;
			W.Life = LifeS;
			W.Tail = 0.55f;
			W.RadiusCm = RadiusCm;
			W.Energy = Energy;
			W.DelayS = DelayS;
			W.EndFlareM = EndFlareM;
			W.bFree = true;
			W.Ramp = R;
			Sim.Add(W);
		}

		/** Aiguille d'horloge : deux tiges bout à bout, la pointe plus fine. */
		void ClockHand(FBSVfxSim& Sim, const FVector& Hub, const FVector& Dir, float LengthCm, float WidthCm, float HoldS, const FLinearColor& Color, float Energy)
		{
			Stick(Sim, Hub, Dir, LengthCm, WidthCm, HoldS, Color, Energy, false);
			Stick(Sim, Hub, Dir * -1.0, LengthCm * 0.28f, WidthCm * 1.3f, HoldS, Color, Energy, false);
		}
	}

	bool ItemLaid(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FString& Form, const FVector& At, float RadiusCm, const FLinearColor& Color, float HoldS)
	{
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("forms"));
		const float Energy = S.N(TEXT("forms.energy"));
		const float Turn = ItemTurn(At);
		const FVector F = Yaw(FVector(1, 0, 0), Turn);
		const FVector Side = Yaw(F, 90.f);
		Sim.FloorZ = static_cast<float>(At.Z);
		if (Form == TEXT("nest"))
		{
			// Un nid de ferraille : brins couchés de travers qui se croisent, trois œufs de braise pâle au creux
			const int32 Twigs = S.I(TEXT("forms.nest_twigs"));
			for (int32 I = 0; I < Twigs; ++I)
			{
				const FVector Out = Yaw(F, 360.f * (static_cast<float>(I) + 0.5f * Hash(I, 201)) / static_cast<float>(FMath::Max(Twigs, 1)));
				const FVector Lay = Yaw(Out, I % 2 == 0 ? 100.f : -78.f) + UpZ * static_cast<double>(FMath::Lerp(0.18f, 0.75f, Hash(I, 202)));
				const float L = FMath::Lerp(95.f, 160.f, Hash(I, 203));
				Stick(Sim, At + Out * static_cast<double>(FMath::Lerp(55.f, 85.f, Hash(I, 204))) - Lay.GetSafeNormal() * static_cast<double>(L * 0.35f) + UpZ * 12.0, Lay, L, 9.f, HoldS, Mix(Color, Cfg.Metal, 0.6f * Hash(I, 205)), 0.4f, true, 0.02f * static_cast<float>(I), I);
			}
			for (int32 I = 0; I < 3; ++I)
			{
				const FVector Egg = At + Yaw(F, 120.f * static_cast<float>(I)) * 30.0 + UpZ * 8.0;
				Stick(Sim, Egg, UpZ + Yaw(F, 120.f * static_cast<float>(I)) * 0.25, 88.f, 46.f, HoldS, R.Core, Energy, false, 0.05f * static_cast<float>(I), I);
			}
			Light(Sim, At + UpZ * 50.0, R.Core, S.N(TEXT("forms.light")), 260.f, HoldS, 0.2f);
			Sim.Burst(Cfg.Bursts.Debris, Emit(5.f, 0.7f, 0.8f), At + UpZ * 10.0, UpZ, Cfg.Stone);
			return true;
		}
		if (Form == TEXT("figure"))
		{
			// Une grande silhouette de cendre claire reste où il était, plus haute que la foule : jambes écartées, buste large,
			// bras ouverts, tête ; un liseré pâle la détoure et la cendre en tombe
			constexpr double Big = 1.4;
			const FLinearColor Ash = Mix(Mix(AshDust(Cfg), Cfg.Metal, 0.55f), FLinearColor(1.f, 1.f, 1.f), 0.3f);
			const auto Limb = [&](double Across, double Height, const FVector& Way, float Length, float Width, float Late, int32 Seed)
			{
				Stick(Sim, At + Side * (Across * Big) + UpZ * (Height * Big), Way, Length * static_cast<float>(Big), Width * static_cast<float>(Big), HoldS, Ash, 0.4f, true, Late, Seed);
			};
			for (int32 J = -1; J <= 1; J += 2)
			{
				const double K = static_cast<double>(J);
				Limb(K * 12.0, 96.0, UpZ * -1.0 + Side * (K * 0.24), 100.f, 27.f, 0.f, J + 3);
				Limb(K * 27.0, 148.0, UpZ * -1.0 + Side * (K * 0.75), 80.f, 18.f, 0.03f, J + 7);
				// Liseré : de l'épaule à la hanche, puis le long du bras
				Stick(Sim, At + Side * (K * 36.0 * Big) + UpZ * (152.0 * Big), UpZ * -1.0 - Side * (K * 0.2), 112.f, 7.f, HoldS, R.Core, Energy, false, 0.05f, J + 21);
				Stick(Sim, At + Side * (K * 38.0 * Big) + UpZ * (150.0 * Big), UpZ * -1.0 + Side * (K * 0.75), 108.f, 6.f, HoldS, R.Body, Energy, false, 0.07f, J + 24);
			}
			Limb(0.0, 154.0, UpZ * -1.0, 78.f, 62.f, 0.f, 11);
			Limb(0.0, 82.0, UpZ, 64.f, 42.f, 0.f, 10);
			Limb(0.0, 156.0, UpZ + F * 0.12, 36.f, 30.f, 0.02f, 12);
			// Le cœur couve encore sous la cendre
			Stick(Sim, At + UpZ * (100.0 * Big) + F * 24.0, UpZ + Side * 0.35, 58.f, 14.f, HoldS, R.Core, Energy * 1.3f, false, 0.05f, 13);
			for (int32 I = 0; I < 4; ++I)
			{
				Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 0.45f, 0.4f, 0.9f, 0.5f, 22.f, HoldS * 0.22f * static_cast<float>(I)), At + UpZ * static_cast<double>(150.f - 35.f * static_cast<float>(I)), UpZ * -0.3 + F * 0.2, AshDust(Cfg));
			}
			Sim.Burst(Cfg.Bursts.Embers, Emit(8.f, 0.5f, 0.8f, 1.2f, 0.8f, 26.f), At + UpZ * 100.0, UpZ, Color);
			return true;
		}
		if (Form == TEXT("gash"))
		{
			// L'air fendu ne se referme pas : deux lèvres inégales qui s'écartent, du noir entre elles, des fils arrachés aux bords
			const int32 N = S.I(TEXT("forms.gash_steps"));
			const float H = S.N(TEXT("forms.gash_height")) * CmPerM;
			const FVector Lean = (UpZ + Side * 0.32).GetSafeNormal();
			const FVector Wide = FVector::CrossProduct(Lean, F).GetSafeNormal();
			for (int32 J = -1; J <= 1; J += 2)
			{
				FVector Last = At + UpZ * 18.0;
				for (int32 I = 1; I <= N; ++I)
				{
					const float K = static_cast<float>(I) / static_cast<float>(FMath::Max(N, 1));
					const float Open = FMath::Sin(PI * K) * H * 0.17f * FMath::Lerp(0.8f, 1.2f, Hash(I + J, 211));
					const FVector Next = At + UpZ * 18.0 + Lean * static_cast<double>(H * K) + Wide * static_cast<double>(Open * static_cast<float>(J));
					const FVector Step = Next - Last;
					const float L = static_cast<float>(Step.Size());
					Stick(Sim, Last - Step * 0.12, Step, L * 1.5f, FMath::Lerp(8.f, 17.f, FMath::Sin(PI * K)), HoldS, J < 0 ? R.Core : R.Body, Energy, false, 0.012f * static_cast<float>(I), I);
					if (I < N) { Stick(Sim, Next, Wide * static_cast<double>(J) + UpZ * static_cast<double>(Hash(I, 212) - 0.4f), FMath::Lerp(14.f, 44.f, Hash(I + J, 213)), 5.f, HoldS * 0.9f, R.Body, Energy * 0.8f, false, 0.05f, I); }
					Last = Next;
				}
			}
			for (int32 J = -1; J <= 1; J += 2) { Stick(Sim, At + UpZ * 18.0 + Lean * static_cast<double>(H * 0.5f), Lean * static_cast<double>(J), H * 0.43f, H * 0.16f, HoldS, FLinearColor(0.006f, 0.005f, 0.008f), 0.f, true, 0.03f, 5); }
			Light(Sim, At + UpZ * 120.0, Color, S.N(TEXT("forms.light")), 300.f, HoldS, 0.08f);
			return true;
		}
		if (Form == TEXT("seals"))
		{
			// Deux losanges debout, dos à dos : le second sceau attend son tour
			for (int32 J = -1; J <= 1; J += 2)
			{
				const FVector Hub = At + Side * static_cast<double>(static_cast<float>(J) * 58.f) + UpZ * 105.0;
				const FVector Wide = Yaw(Side, 35.f * static_cast<float>(J));
				const FVector Up = UpZ * 78.0;
				const FVector Lat = Wide * 40.0;
				const FVector Corner[5] = {Hub + Up, Hub + Lat, Hub - Up, Hub - Lat, Hub + Up};
				for (int32 I = 0; I < 4; ++I)
				{
					const FVector Way = Corner[I + 1] - Corner[I];
					Stick(Sim, Corner[I], Way, static_cast<float>(Way.Size()) * 1.18f, 10.f, HoldS, J < 0 ? R.Core : R.Body, Energy, false, 0.03f * static_cast<float>(I), I);
				}
				Stick(Sim, Hub - UpZ * 26.0, UpZ, 60.f, 13.f, HoldS, R.Core, Energy, false, 0.1f, 9);
			}
			Light(Sim, At + UpZ * 105.0, Color, S.N(TEXT("forms.light")), 280.f, HoldS, 0.1f);
			return true;
		}
		if (Form == TEXT("hourglass"))
		{
			// Un vrai sablier, plus haut que le héros : deux cônes de verre noir pointe à pointe, et le sable qui remonte
			Bulb(Sim, R, At + UpZ * 12.0, UpZ, F, 104.f, HoldS * 0.8f, Cfg.Metal, Energy);
			Bulb(Sim, R, At + UpZ * 216.0, UpZ * -1.0, F, 104.f, HoldS * 0.8f, Cfg.Metal, Energy);
			Stick(Sim, At + UpZ * 28.0, UpZ, 170.f, 13.f, HoldS, R.Core, Energy * 1.6f, false, 0.03f);
			Light(Sim, At + UpZ * 110.0, Color, S.N(TEXT("forms.light")), 280.f, HoldS, 0.1f);
			return true;
		}
		if (Form == TEXT("kindling"))
		{
			// Petit bois dressé en faisceau : le bûcher avant la flamme
			for (int32 I = 0; I < 6; ++I)
			{
				const FVector Out = Yaw(F, 60.f * static_cast<float>(I) + 18.f * Hash(I, 221));
				Stick(Sim, At + Out * 58.0, UpZ - Out * 0.42, FMath::Lerp(105.f, 150.f, Hash(I, 222)), 12.f, HoldS, Mix(Color, Cfg.Metal, 0.4f), 0.4f, true, 0.02f * static_cast<float>(I), I);
			}
			Tongue(Sim, R, At, 1.1f, 0.2f, HoldS, Energy);
			return true;
		}
		if (Form == TEXT("ghost"))
		{
			// Le coup déjà donné reste en l'air : trois larges croissants de lame, l'un derrière l'autre, qui attendent de repasser
			for (int32 I = 0; I < 3; ++I)
			{
				const FVector Hub = At + UpZ * 105.0 + F * static_cast<double>(46.f * static_cast<float>(I - 1));
				const double Reach = static_cast<double>(I == 1 ? 125.f : 98.f);
				const auto Arc = [&](float Deg) { const double A = static_cast<double>(FMath::DegreesToRadians(Deg)); return Hub + (Side * FMath::Cos(A) + UpZ * FMath::Sin(A)) * Reach; };
				for (int32 K = 0; K < 6; ++K)
				{
					// Épais au milieu, effilé aux bouts
					const float From = -35.f + 27.f * static_cast<float>(K);
					const FVector A = Arc(From), Way = Arc(From + 27.f) - A;
					const float Fat = (I == 1 ? 34.f : 22.f) * FMath::Sin(PI * (static_cast<float>(K) + 0.7f) / 6.4f);
					Stick(Sim, A - Way * 0.15, Way, static_cast<float>(Way.Size()) * 1.45f, FMath::Max(Fat, 7.f), HoldS, I == 1 ? R.Core : R.Body, Energy * (I == 1 ? 0.9f : 0.7f), false, 0.03f * static_cast<float>(I), I * 6 + K);
				}
			}
			Light(Sim, At + UpZ * 105.0, Color, S.N(TEXT("forms.light")), 260.f, HoldS, 0.1f);
			return true;
		}
		if (Form == TEXT("sun"))
		{
			// Un soleil pâle suspendu au bout de la lame, avant qu'elle ne revienne
			for (int32 I = 0; I < 9; ++I)
			{
				const float A = 2.f * PI * static_cast<float>(I) / 9.f;
				const FVector D = Side * static_cast<double>(FMath::Cos(A)) + UpZ * static_cast<double>(FMath::Sin(A)) + F * static_cast<double>(0.5f * Hash(I, 231) - 0.25f);
				Stick(Sim, At + UpZ * 120.0 + D * 24.0, D, I % 2 == 0 ? 96.f : 58.f, 13.f, HoldS, I % 2 == 0 ? R.Core : R.Body, Energy, false, 0.01f * static_cast<float>(I), I);
			}
			Light(Sim, At + UpZ * 120.0, R.Core, S.N(TEXT("forms.light")), 320.f, HoldS, 0.1f);
			return true;
		}
		return false;
	}

	bool ItemZone(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FString& Form, const FVector& At, float RadiusCm, const FLinearColor& Color, float Density, float HoldS)
	{
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("forms"));
		const float Energy = S.N(TEXT("forms.energy")) * (Density < 0.7f ? 0.6f : 1.f);
		const float Turn = ItemTurn(At);
		const FVector F = Yaw(FVector(1, 0, 0), Turn);
		const FVector Side = Yaw(F, 90.f);
		const auto Many = [Density](int32 Full) { return FMath::Max(FMath::RoundToInt(static_cast<float>(Full) * Density), 2); };
		if (Form == TEXT("hatch"))
		{
			// Le nid éclôt : les brins partent en gerbe, des fils crachés retombent jusqu'au bord qui frappe
			const int32 N = Many(11);
			for (int32 I = 0; I < N; ++I)
			{
				const FVector Out = Yaw(F, 360.f * (static_cast<float>(I) + 0.5f * Hash(I, 241)) / static_cast<float>(N));
				Thread(Sim, R, At + UpZ * 30.0, At + Out * static_cast<double>(RadiusCm * FMath::Lerp(0.7f, 0.96f, Hash(I, 242))) + UpZ * 8.0, UpZ * static_cast<double>(FMath::Lerp(120.f, 240.f, Hash(I, 243))) + Out * 40.0, FMath::Lerp(0.28f, 0.42f, Hash(I, 244)), FMath::Lerp(7.f, 12.f, Hash(I, 245)), Energy * 1.3f, 0.f, 0.16f);
			}
			Sim.Burst(Cfg.Bursts.Debris, Emit(16.f * Density, 1.5f, 1.4f), At + UpZ * 25.0, UpZ, Mix(Color, Cfg.Metal, 0.5f));
			Sim.Burst(Cfg.Bursts.Smoke, Emit(5.f * Density, 1.2f, 0.7f, 0.8f, 0.55f, 40.f), At + UpZ * 20.0, UpZ, AshDust(Cfg));
			Light(Sim, At + UpZ * 80.0, R.Core, 2.2f, RadiusCm * 1.8f, 0.22f);
			return true;
		}
		if (Form == TEXT("bastion"))
		{
			// Quatre grands boucliers en pointe se plantent au bord de la zone : une place forte à quatre pans, ouverte aux coins
			const float Hold = S.N(TEXT("forms.bastion_s"));
			const float High = S.N(TEXT("forms.bastion_height")) * CmPerM;
			const float Half = RadiusCm * 0.42f;
			for (int32 I = 0; I < 4; ++I)
			{
				const FVector Out = Yaw(F, 90.f * static_cast<float>(I)), Lat = Yaw(Out, 90.f);
				const FVector Nose = At + Out * static_cast<double>(RadiusCm * 0.94f);
				const float Late = 0.02f * static_cast<float>(I);
				for (int32 J = -1; J <= 1; J += 2)
				{
					// Deux pans repliés vers l'arrière : l'arête du milieu pointe vers l'ennemi
					const FVector Back = (Lat * static_cast<double>(J) - Out * 0.45).GetSafeNormal();
					const FVector Face = Yaw(Back, J > 0 ? -90.f : 90.f);
					for (int32 K = 0; K < 3; ++K)
					{
						// Trois lames de fer par pan, de plus en plus basses vers le coin et jamais du même ton
						const int32 Id = I * 6 + (J + 1) * 3 / 2 + K;
						const float Tone = FMath::Lerp(0.3f, 0.75f, Hash(Id, 285));
						Plate(Sim, Nose + Back * static_cast<double>(Half * (static_cast<float>(K) + 0.5f) / 3.f), UpZ + Out * static_cast<double>(FMath::Lerp(0.08f, 0.22f, Hash(Id, 286))), Face,
							FVector(Half * 0.31f, 11.f, High * (1.f - 0.17f * static_cast<float>(K)) * FMath::Lerp(0.88f, 1.05f, Hash(Id, 287))), 0.8f, Hold, Mix(FLinearColor(0.f, 0.f, 0.f), Mix(Cfg.Metal, Color, 0.65f), Tone), Late);
					}
					Stick(Sim, Nose + Back * static_cast<double>(Half * 0.97f) + Out * 6.0, UpZ + Out * 0.16, High * 0.62f, 6.f, Hold, R.Body, Energy, false, Late, I);
				}
				Stick(Sim, Nose + Out * 8.0, UpZ + Out * 0.16, High * 1.12f, 13.f, Hold, R.Core, Energy * 1.2f, false, Late, I);
				Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 1.1f, 0.6f, 0.7f, 0.5f, 25.f, Late), Nose + UpZ * 10.0, Out + UpZ * 0.2, AshDust(Cfg));
			}
			Light(Sim, At + UpZ * 90.0, Color, S.N(TEXT("forms.light")), RadiusCm * 1.6f, Hold, 0.05f);
			return true;
		}
		if (Form == TEXT("lances"))
		{
			// Le sol crache une gerbe de longues lances de fer, du cœur jusqu'au bord : bien plus haute que la mort d'un ennemi
			const int32 N = Many(S.I(TEXT("forms.lances")));
			const float Hold = S.N(TEXT("forms.lances_s"));
			for (int32 I = 0; I < N; ++I)
			{
				const FVector Out = Yaw(F, 360.f * (static_cast<float>(I) + 0.45f * Hash(I, 281)) / static_cast<float>(N));
				const bool bLow = I % 2 == 1; // une sur deux est couchée et va jusqu'au bord qui frappe
				const FVector D = (Out + UpZ * static_cast<double>(bLow ? 0.34f : FMath::Lerp(1.3f, 2.1f, Hash(I, 282)))).GetSafeNormal();
				const float Long = bLow ? RadiusCm * 0.98f : FMath::Lerp(200.f, 290.f, Hash(I, 283));
				const FVector Foot = At + Out * 22.0 - UpZ * 10.0;
				Plate(Sim, Foot, D, Yaw(Out, 90.f), FVector(bLow ? 26.f : 34.f, bLow ? 18.f : 24.f, Long), 0.08f, Hold, Mix(FLinearColor(0.f, 0.f, 0.f), Mix(Cfg.Metal, Color, 0.5f), 0.3f + 0.35f * Hash(I, 284)), 0.012f * static_cast<float>(I));
				Spear(Sim, R, Foot + D * static_cast<double>(Long * 0.45f) + UpZ * 14.0, D, Long * 0.55f, 0.07f, Hold * 0.8f, Energy, 0.4f, 0.012f * static_cast<float>(I));
			}
			Flare(Sim, Cfg, At + UpZ * 60.0, Color, 0.22f);
			Sim.Burst(Cfg.Bursts.Debris, Emit(16.f * Density, 1.6f, 1.3f), At + UpZ * 15.0, UpZ, Cfg.Stone);
			Sim.Burst(Cfg.Bursts.Smoke, Emit(6.f * Density, 1.4f, 0.8f, 0.9f, 0.55f, 60.f), At + UpZ * 15.0, UpZ * 0.5, AshDust(Cfg));
			Light(Sim, At + UpZ * 110.0, Color, S.N(TEXT("forms.light")) * 1.8f, RadiusCm * 1.6f, 0.24f);
			return true;
		}
		if (Form == TEXT("spit"))
		{
			// À chaque battement, la fente crache quelques traits vers le bord
			const int32 N = Many(6);
			for (int32 I = 0; I < N; ++I)
			{
				const FVector Out = Yaw(F, 137.5f * static_cast<float>(I) + 60.f * Hash(I + FMath::RoundToInt(HoldS * 100.f), 246));
				const FVector From = At + UpZ * static_cast<double>(FMath::Lerp(60.f, 190.f, Hash(I, 247)));
				const FVector Way = At + Out * static_cast<double>(RadiusCm * 0.92f) + UpZ * 40.0 - From;
				Spear(Sim, R, From, Way.GetSafeNormal(), static_cast<float>(Way.Size()), 0.13f, 0.24f, Energy, 0.4f, 0.02f * static_cast<float>(I), 220.f);
			}
			Sim.Burst(Cfg.Bursts.Sparks, Emit(8.f * Density, 1.f, 0.8f, 0.9f, 0.5f, 20.f), At + UpZ * 110.0, UpZ, Color);
			return true;
		}
		if (Form == TEXT("scatter"))
		{
			// La silhouette se défait : la cendre alentour est aspirée dans son buste, puis tout s'effondre
			const int32 N = Many(9);
			for (int32 I = 0; I < N; ++I)
			{
				const FVector Out = Yaw(F, 360.f * (static_cast<float>(I) + 0.4f * Hash(I, 248)) / static_cast<float>(N));
				Thread(Sim, R, At + Out * static_cast<double>(RadiusCm * FMath::Lerp(0.75f, 0.97f, Hash(I, 249))) + UpZ * 20.0, At + UpZ * static_cast<double>(FMath::Lerp(70.f, 140.f, Hash(I, 250))), Yaw(Out, 70.f) * 90.0 + UpZ * 60.0, 0.3f, FMath::Lerp(6.f, 11.f, Hash(I, 251)), Energy, 0.03f * Hash(I, 252));
			}
			Sim.Burst(Cfg.Bursts.Smoke, Emit(6.f * Density, 1.1f, 0.6f, 0.9f, 0.6f, 35.f), At + UpZ * 70.0, UpZ * 0.4, AshDust(Cfg));
			Sim.Burst(Cfg.Bursts.Embers, Emit(12.f * Density, 1.f, 1.f, 1.f, 0.9f, 40.f), At + UpZ * 90.0, UpZ, Color);
			return true;
		}
		if (Form == TEXT("hammer"))
		{
			// Un pilier de fer tombe du ciel et s'enfonce : la tête carrée, la poussière chassée, rien d'autre
			const FVector Lean = Yaw(F, 200.f) * 0.12;
			Stick(Sim, At + UpZ * 330.0 - Lean * 330.0, UpZ * -1.0 + Lean, 330.f, 62.f, 0.17f, Mix(Cfg.Metal, Color, 0.5f), 0.4f, true, 0.f, 3);
			Spear(Sim, R, At + UpZ * 420.0 - Lean * 420.0, (UpZ * -1.0 + Lean).GetSafeNormal(), 400.f, 0.2f, 0.16f, Energy, 0.5f);
			const int32 N = Many(7);
			for (int32 I = 0; I < N; ++I)
			{
				const FVector Out = Yaw(F, 360.f * (static_cast<float>(I) + 0.6f * Hash(I, 253)) / static_cast<float>(N));
				Stick(Sim, At + Out * static_cast<double>(RadiusCm * FMath::Lerp(0.45f, 0.8f, Hash(I, 254))), UpZ + Out * 0.9, FMath::Lerp(28.f, 62.f, Hash(I, 255)), 26.f, 0.16f, Cfg.Stone, 0.4f, true, 0.05f, I);
				Sim.Burst(Cfg.Bursts.Smoke, Emit(1.f, 1.6f, 0.6f, 0.7f, 0.5f, 10.f, 0.05f), At + Out * 45.0 + UpZ * 10.0, Out + UpZ * 0.2, AshDust(Cfg));
			}
			Sim.Burst(Cfg.Bursts.Debris, Emit(12.f * Density, 1.2f, 1.1f), At + UpZ * 10.0, UpZ, Cfg.Stone);
			return true;
		}
		if (Form == TEXT("hooks"))
		{
			// Chaînes tirées : des traits droits du bord au héros, un croc de fer traîné au bout de chacun
			const int32 N = Many(7);
			for (int32 I = 0; I < N; ++I)
			{
				const FVector Out = Yaw(F, 360.f * (static_cast<float>(I) + 0.5f * Hash(I, 256)) / static_cast<float>(N));
				const FVector Tip = At + Out * static_cast<double>(RadiusCm * FMath::Lerp(0.8f, 0.96f, Hash(I, 257))) + UpZ * static_cast<double>(FMath::Lerp(35.f, 110.f, Hash(I, 258)));
				const FVector Way = At + UpZ * 100.0 - Tip;
				Spear(Sim, R, Tip, Way.GetSafeNormal(), static_cast<float>(Way.Size()) - 40.f, 0.075f, 0.34f, Energy * 1.1f, 0.5f, 0.f, 200.f);
				for (int32 J = -1; J <= 1; J += 2) { Stick(Sim, Tip, Way.GetSafeNormal() * -0.4 + Yaw(Out, 90.f) * static_cast<double>(J) + UpZ * 0.3, 40.f, 11.f, 0.12f, Mix(Cfg.Metal, Color, 0.4f), 0.4f, true, 0.f, I); }
				Sim.Burst(Cfg.Bursts.Smoke, Emit(1.f, 1.f, 0.45f, 0.6f, 0.4f, 8.f), FVector(Tip.X, Tip.Y, At.Z + 10.0), Out * -1.0, AshDust(Cfg));
			}
			return true;
		}
		if (Form == TEXT("magnet"))
		{
			// La lame tourne sur place et tout le fer alentour s'enroule vers elle
			const int32 N = Many(10);
			for (int32 I = 0; I < N; ++I)
			{
				const FVector Out = Yaw(F, 360.f * (static_cast<float>(I) + 0.4f * Hash(I, 259)) / static_cast<float>(N));
				Thread(Sim, R, At + Out * static_cast<double>(RadiusCm * FMath::Lerp(0.7f, 0.96f, Hash(I, 260))) + UpZ * static_cast<double>(FMath::Lerp(15.f, 120.f, Hash(I, 261))), At + Out * 14.0 + UpZ * 95.0, Yaw(Out, 85.f) * static_cast<double>(RadiusCm * 0.45f), 0.3f, FMath::Lerp(5.f, 9.f, Hash(I, 262)), Energy * 1.2f, 0.05f * Hash(I, 263));
			}
			for (int32 I = 0; I < 3; ++I) { Stick(Sim, At + UpZ * 95.0, Yaw(F, 120.f * static_cast<float>(I)) + UpZ * 0.25, 74.f, 20.f, 0.16f, Cfg.Metal, 0.4f, true, 0.02f, I); }
			Sim.Burst(Cfg.Bursts.Sparks, Emit(8.f * Density, 0.8f, 0.8f, 0.8f, 0.4f, 60.f), At + UpZ * 95.0, UpZ, Color);
			return true;
		}
		if (Form == TEXT("dial"))
		{
			// Une horloge debout s'arrête sur la cible : deux aiguilles, des graduations brisées, tenues le temps de l'arrêt
			const FVector Hub = At + UpZ * 135.0;
			ClockHand(Sim, Hub, UpZ + Side * 0.22, 118.f, 13.f, HoldS, R.Core, Energy);
			ClockHand(Sim, Hub, Side + UpZ * -0.35, 80.f, 17.f, HoldS, R.Body, Energy);
			const int32 N = Many(9);
			for (int32 I = 0; I < N; ++I)
			{
				const float A = 2.f * PI * static_cast<float>(I + (I > N / 2 ? 1 : 0)) / static_cast<float>(N + 2);
				const FVector D = Side * static_cast<double>(FMath::Cos(A)) + UpZ * static_cast<double>(FMath::Sin(A));
				Stick(Sim, Hub + D * static_cast<double>(FMath::Lerp(124.f, 140.f, Hash(I, 264))), D, I % 3 == 0 ? 46.f : 26.f, 11.f, HoldS * FMath::Lerp(0.6f, 1.f, Hash(I, 265)), R.Body, Energy * 0.8f, false, 0.015f * static_cast<float>(I), I);
			}
			Light(Sim, Hub, Color, S.N(TEXT("forms.light")), RadiusCm * 1.4f, HoldS, 0.05f);
			return true;
		}
		if (Form == TEXT("standstill"))
		{
			// L'horloge couchée autour de lui s'arrête : douze heures de fer dressées au bord exact de la zone, et l'aiguille
			// figée en plein tour, ses positions d'avant encore visibles derrière elle
			const float Edge = RadiusCm * 0.94f;
			for (int32 I = 0; I < 12; ++I)
			{
				const FVector Out = Yaw(F, 30.f * static_cast<float>(I));
				const bool bQuarter = I % 3 == 0;
				const FVector Foot = At + Out * static_cast<double>(Edge);
				const float Late = 0.008f * static_cast<float>(I);
				Plate(Sim, Foot, UpZ, Out, FVector(bQuarter ? 34.f : 20.f, bQuarter ? 20.f : 14.f, bQuarter ? 135.f : 62.f), 0.72f, HoldS, Mix(Cfg.Metal, Color, 0.35f), Late);
				Stick(Sim, Foot - Out * 14.0 + UpZ * 6.0, UpZ, bQuarter ? 120.f : 50.f, bQuarter ? 9.f : 6.f, HoldS, bQuarter ? R.Core : R.Body, Energy, false, Late, I);
			}
			const FVector Hub = At + UpZ * 58.0;
			const FVector Hand = Yaw(F, 47.f), Short = Yaw(F, 196.f);
			for (const bool bLong : {true, false})
			{
				const FVector Way = bLong ? Hand : Short;
				const float Long = Edge * (bLong ? 0.88f : 0.5f);
				Plate(Sim, Hub - Way * static_cast<double>(Edge * 0.16f), Way, UpZ, FVector(bLong ? 26.f : 38.f, 9.f, Long + Edge * 0.16f), 0.3f, HoldS, Mix(Cfg.Metal, Color, 0.35f));
				Stick(Sim, Hub + UpZ * 7.0, Way, Long, bLong ? 17.f : 24.f, HoldS, R.Core, Energy * 1.5f, false);
			}
			for (int32 I = 1; I <= 4; ++I)
			{
				Stick(Sim, Hub, Yaw(Hand, -11.f * static_cast<float>(I)), Edge * 0.82f, 15.f - 2.f * static_cast<float>(I), FMath::Max(HoldS * (0.55f - 0.1f * static_cast<float>(I)), 0.12f), R.Body, Energy * (0.7f - 0.13f * static_cast<float>(I)), false, 0.f, I);
			}
			// Ce qui volait reste pendu en l'air tout le temps de l'arrêt
			const int32 N = Many(S.I(TEXT("forms.rain_drops")));
			for (int32 I = 0; I < N; ++I)
			{
				const float Far = Edge * FMath::Sqrt((static_cast<float>(I) + 1.5f) / static_cast<float>(N + 1)) * 0.9f;
				Stick(Sim, At + Yaw(F, 137.5f * static_cast<float>(I)) * static_cast<double>(Far) + UpZ * static_cast<double>(FMath::Lerp(120.f, 225.f, Hash(I, 266))), UpZ * -1.0, FMath::Lerp(16.f, 30.f, Hash(I, 267)), 7.f, HoldS, R.Core, Energy, false, 0.02f, I);
			}
			Light(Sim, Hub, Color, S.N(TEXT("forms.light")), RadiusCm * 1.5f, HoldS, 0.05f);
			return true;
		}
		if (Form == TEXT("shatter"))
		{
			// Le sablier casse à la taille : les deux moitiés partent en sens contraires, l'une au sol, l'autre au ciel
			const int32 N = Many(8);
			for (int32 I = 0; I < N; ++I)
			{
				const FVector Out = Yaw(F, 360.f * (static_cast<float>(I) + 0.4f * Hash(I, 271)) / static_cast<float>(N));
				const bool bUp = I % 2 == 0;
				const FVector Way = Out * static_cast<double>(RadiusCm * (bUp ? 0.55f : 0.92f)) + UpZ * (bUp ? 190.0 : -90.0);
				Spear(Sim, R, At + UpZ * 110.0, Way.GetSafeNormal(), static_cast<float>(Way.Size()), bUp ? 0.12f : 0.2f, 0.3f, Energy, 0.4f, bUp ? 0.05f : 0.f, 220.f);
			}
			// Les deux moitiés du sablier basculent, une de chaque côté
			Bulb(Sim, R, At + Side * 46.0 + UpZ * 14.0, UpZ + Side * 0.75, F, 104.f, 0.12f, Cfg.Metal, Energy);
			Bulb(Sim, R, At - Side * 62.0 + UpZ * 236.0, UpZ * -1.0 + Side * 0.6, F, 104.f, 0.1f, Cfg.Metal, Energy);
			Flare(Sim, Cfg, At + UpZ * 110.0, Color, 0.35f);
			Sim.Burst(Cfg.Bursts.Sparks, Emit(12.f * Density, 1.f, 0.8f, 1.f, 0.45f, RadiusCm * 0.3f), At + UpZ * 110.0, UpZ, Color);
			return true;
		}
		if (Form == TEXT("again"))
		{
			// Le même coup, une seconde fois : trois lames debout, décalées, chacune plus pâle
			for (int32 I = 0; I < 3; ++I)
			{
				FBSVfxBlade B;
				B.Ramp = R;
				B.Center = At + UpZ * 95.0 - F * static_cast<double>(RadiusCm * 0.5f) + Side * static_cast<double>(24.f * static_cast<float>(I - 1));
				B.Dir = F;
				B.R0 = B.R1 = RadiusCm * (0.95f - 0.12f * static_cast<float>(I));
				B.HalfDeg = 58.f;
				B.WidthCm = 26.f - 6.f * static_cast<float>(I);
				B.ThickCm = B.WidthCm * 0.4f;
				B.Side = I % 2 == 0 ? 1.f : -1.f;
				B.TiltDeg = 62.f;
				B.NearCm = 260.f;
				B.Life = 0.28f;
				B.Energy = Energy * (1.f - 0.25f * static_cast<float>(I));
				B.DelayS = 0.055f * static_cast<float>(I);
				Sim.Add(B);
			}
			Sim.Burst(Cfg.Bursts.Sparks, Emit(10.f * Density, 1.1f, 0.8f, 0.9f, 0.4f, 30.f), At + UpZ * 90.0, F + UpZ * 0.4, Color);
			return true;
		}
		if (Form == TEXT("pyre"))
		{
			// Bûcher : une gerbe de langues serrées, haute au cœur, basse au bord qui frappe
			const int32 N = Many(S.I(TEXT("forms.pyre_tongues")));
			for (int32 I = 0; I < N; ++I)
			{
				const float K = FMath::Sqrt((static_cast<float>(I) + 0.3f) / static_cast<float>(N));
				const FVector Out = Yaw(F, 137.5f * static_cast<float>(I));
				Tongue(Sim, R, At + Out * static_cast<double>(RadiusCm * 0.88f * K), FMath::Lerp(1.9f, 0.45f, K) * FMath::Lerp(0.8f, 1.15f, Hash(I, 272)), FMath::Lerp(0.26f, 0.13f, K), FMath::Lerp(0.42f, 0.26f, K), Energy * 1.1f, Out * 0.35, 0.09f * K);
			}
			Sim.Burst(Cfg.Bursts.Embers, Emit(16.f * Density, 1.4f, 1.f, 1.1f, 0.9f, RadiusCm * 0.35f), At + UpZ * 50.0, UpZ, Mix(Color, R.Core, 0.4f));
			Sim.Burst(Cfg.Bursts.Smoke, Emit(4.f * Density, 1.3f, 0.7f, 0.9f, 0.5f, RadiusCm * 0.3f), At + UpZ * 70.0, UpZ, AshDust(Cfg));
			Light(Sim, At + UpZ * 90.0, Color, 2.2f, RadiusCm * 1.7f, 0.3f);
			return true;
		}
		return false;
	}

	bool ItemWay(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FString& Form, const FVector& From, const FVector& To, float HalfCm, const FLinearColor& Color)
	{
		const FVector Way(To.X - From.X, To.Y - From.Y, 0.0);
		const float Dist = static_cast<float>(Way.Size());
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("forms"));
		const float Energy = S.N(TEXT("forms.energy"));
		const FVector F = Dist > 1.f ? Flat(Way) : FVector(1, 0, 0);
		const FVector Side = Yaw(F, 90.f);
		const FVector Floor = From - UpZ * 90.0;
		if (Form == TEXT("march"))
		{
			// Le mur marche : un rang plein de pavois, épaule contre épaule sur toute la largeur qui frappe, cerclé de fer.
			// Trois rangs se tiennent à la fois : celui qui se lève, celui qui frappe, celui qui retombe
			const int32 Rows = FMath::Clamp(FMath::RoundToInt(Dist / 145.f), 2, 9);
			constexpr int32 Across = 4;
			const float Wide = 2.f * HalfCm / static_cast<float>(Across);
			const FVector Up = (UpZ + F * 0.2).GetSafeNormal();
			for (int32 I = 0; I < Rows; ++I)
			{
				const float K = (static_cast<float>(I) + 0.6f) / static_cast<float>(Rows);
				const float Late = 0.48f * K;
				const FVector Row = Floor + F * static_cast<double>(Dist * K);
				const auto Rank = [&Sim, Late, &F](const FVector& Base, const FVector& Dir, const FVector& Size, float Top, const FLinearColor& Tint) { Plate(Sim, Base, Dir, F, Size, Top, 0.16f + Late, Tint, Late); };
				for (int32 J = 0; J < Across; ++J)
				{
					const float Off = (static_cast<float>(J) + 0.5f) * Wide - HalfCm;
					const float High = 148.f + 22.f * static_cast<float>((I + J) % 2);
					Rank(Row + Side * static_cast<double>(Off), Up, FVector(Wide * 0.97f, 20.f, High), 0.86f, Mix(Mix(Cfg.Metal, Color, 0.5f), Cfg.Stone, FMath::Lerp(0.45f, 0.8f, Hash(I * 5 + J, 281))));
				}
				for (const double Z : {42.0, 112.0}) { Rank(Row + Up * Z - F * 15.0 - Side * static_cast<double>(HalfCm), Side, FVector(20.f, 12.f, 2.f * HalfCm), 1.f, Mix(Cfg.Metal, FLinearColor(0.75f, 0.76f, 0.74f), 0.35f)); }
				for (int32 J = -1; J <= 1; J += 2) { Sim.Burst(Cfg.Bursts.Smoke, Emit(1.f, 1.1f, 0.5f, 0.7f, 0.5f, 14.f, Late), Row + Side * static_cast<double>(HalfCm * static_cast<float>(J)) + UpZ * 10.0, Side * static_cast<double>(J) + UpZ * 0.4, AshDust(Cfg)); }
			}
			return true;
		}
		if (Form == TEXT("trail"))
		{
			// Sillage : des langues basses et couchées tout le long, serrées, sans bord tracé
			const int32 N = FMath::Clamp(FMath::RoundToInt(Dist / 38.f), 3, 20);
			for (int32 I = 0; I < N; ++I)
			{
				const float K = (static_cast<float>(I) + Hash(I, 282)) / static_cast<float>(N);
				const float Off = (Hash(I, 283) * 1.7f - 0.85f) * HalfCm;
				Tongue(Sim, R, Floor + F * static_cast<double>(Dist * K) + Side * static_cast<double>(Off), FMath::Lerp(0.4f, 1.05f, Hash(I, 284)), FMath::Lerp(0.1f, 0.19f, Hash(I, 285)), FMath::Lerp(0.26f, 0.42f, Hash(I, 286)), Energy, F * -0.45, 0.06f * Hash(I, 287));
			}
			Sim.Burst(Cfg.Bursts.Embers, Emit(6.f, 0.7f, 0.9f, 1.f, 0.8f, Dist * 0.35f), Floor + F * static_cast<double>(Dist * 0.5f) + UpZ * 30.0, UpZ, Color);
			return true;
		}
		if (Form == TEXT("stitch"))
		{
			// Couture : une ligne droite, et des agrafes de lame penchées tour à tour d'un bord et de l'autre
			Spear(Sim, R, From, F, Dist, 0.11f, 0.34f, Energy * 1.2f, 0.35f, 0.f, 220.f);
			const int32 N = FMath::Clamp(FMath::RoundToInt(Dist / 75.f), 3, 12);
			for (int32 I = 0; I < N; ++I)
			{
				const float K = (static_cast<float>(I) + 0.5f) / static_cast<float>(N);
				const double J = I % 2 == 0 ? 1.0 : -1.0;
				Stick(Sim, Floor + F * static_cast<double>(Dist * K) - Side * (J * static_cast<double>(HalfCm * 0.5f)) + UpZ * 20.0, UpZ + Side * (J * 0.75), FMath::Lerp(120.f, 165.f, Hash(I, 288)), 10.f, 0.12f, I % 2 == 0 ? R.Core : R.Body, Energy, false, 0.14f * K, I);
			}
			Sim.Burst(Cfg.Bursts.Sparks, Emit(10.f, 1.f, 0.8f, 0.9f, 0.4f, HalfCm), From + F * static_cast<double>(Dist * 0.5f), UpZ, Color);
			return true;
		}
		if (Form == TEXT("feints"))
		{
			// Contre-pied : il n'est plus là, ses coups si. Des lames debout, alternées à gauche et à droite du passage
			const int32 N = FMath::Clamp(FMath::RoundToInt(Dist / 130.f), 2, 5);
			for (int32 I = 0; I < N; ++I)
			{
				const float K = (static_cast<float>(I) + 0.5f) / static_cast<float>(N);
				const float J = I % 2 == 0 ? 1.f : -1.f;
				FBSVfxBlade B;
				B.Ramp = R;
				B.Center = From + F * static_cast<double>(Dist * K) - Side * static_cast<double>(J * HalfCm * 0.8f);
				B.Dir = Yaw(Side, 18.f * J) * static_cast<double>(J);
				B.R0 = B.R1 = HalfCm * 1.35f;
				B.HalfDeg = 66.f;
				B.WidthCm = 26.f;
				B.ThickCm = 11.f;
				B.Side = J;
				B.TiltDeg = 70.f * J;
				B.NearCm = 240.f;
				B.Life = 0.26f;
				B.Energy = Energy;
				B.DelayS = 0.07f * static_cast<float>(I);
				Sim.Add(B);
				Sim.Burst(Cfg.Bursts.Smoke, Emit(1.f, 1.f, 0.45f, 0.6f, 0.4f, 12.f, B.DelayS), Floor + F * static_cast<double>(Dist * K) + UpZ * 10.0, UpZ, AshDust(Cfg));
			}
			return true;
		}
		if (Form == TEXT("comet"))
		{
			// Le soleil froid rentre : une tresse de fils pâles qui finit dans sa main
			for (int32 I = 0; I < 6; ++I)
			{
				const float A = 2.f * PI * static_cast<float>(I) / 6.f;
				const FVector Off = Side * static_cast<double>(FMath::Cos(A) * HalfCm * 0.8f) + UpZ * static_cast<double>(FMath::Sin(A) * 55.f);
				Thread(Sim, R, From + Off, To, Off * -1.6, 0.3f + 0.02f * static_cast<float>(I), I % 2 == 0 ? 11.f : 7.f, Energy * 1.2f, 0.012f * static_cast<float>(I), I == 0 ? 0.4f : 0.f);
			}
			Spear(Sim, R, From, F, Dist, 0.24f, 0.3f, Energy, 0.45f, 0.f, 240.f);
			Light(Sim, From + F * static_cast<double>(Dist * 0.6f), Color, 1.8f, 420.f, 0.25f);
			return true;
		}
		if (Form == TEXT("rungs"))
		{
			// Couloir du temps : des aiguilles dressées des deux côtés, qui s'éteignent dans le sens du retour
			const int32 N = FMath::Clamp(FMath::RoundToInt(Dist / 95.f), 2, 10);
			for (int32 I = 0; I < N; ++I)
			{
				const float K = (static_cast<float>(I) + 0.5f) / static_cast<float>(N);
				for (int32 J = -1; J <= 1; J += 2)
				{
					Stick(Sim, Floor + F * static_cast<double>(Dist * K) + Side * static_cast<double>(HalfCm * 0.92f * static_cast<float>(J)), UpZ - Side * (0.28 * static_cast<double>(J)), I % 3 == 0 ? 175.f : 105.f, I % 3 == 0 ? 11.f : 7.f, 0.1f + 0.22f * K, J < 0 ? R.Core : R.Body, Energy, false, 0.1f * K, I);
				}
			}
			Spear(Sim, R, From, F, Dist, 0.16f, 0.3f, Energy, 0.4f, 0.04f, 220.f);
			return true;
		}
		if (Form == TEXT("brands"))
		{
			// Tison lancé : une pointe lourde qui perd ses flammèches en route
			Spear(Sim, R, From, F, Dist, 0.2f, 0.28f, Energy * 1.2f, 0.35f, 0.f, 220.f);
			const int32 N = FMath::Clamp(FMath::RoundToInt(Dist / 90.f), 2, 8);
			for (int32 I = 0; I < N; ++I)
			{
				const float K = (static_cast<float>(I) + 0.6f) / static_cast<float>(N);
				Tongue(Sim, R, From + F * static_cast<double>(Dist * K) - UpZ * 25.0, FMath::Lerp(0.55f, 0.25f, K), 0.1f, 0.26f, Energy, F * -0.7, 0.12f * K);
			}
			return true;
		}
		return false;
	}

	void HeroStage(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FString& Kind, const FVector& Feet, const FVector& Dir, const FLinearColor& Color, bool bFull)
	{
		const FBSVfxRamp R = ItemRamp(Cfg.Items, Color);
		const FVector F = Flat(Dir);
		const FLinearColor Dust = Cfg.Fantassin.Color(TEXT("dust.tint"));
		Sim.FloorZ = static_cast<float>(Feet.Z);
		const auto Ground = [&](float Puffs, float SpreadCm, float Bits)
		{
			Sim.Burst(Cfg.Bursts.Smoke, Emit(Puffs, 1.1f, 0.8f, 0.9f, 0.8f, SpreadCm), Feet + UpZ * 12.0, UpZ * 0.4, Dust);
			if (Bits > 0.f) { Sim.Burst(Cfg.Bursts.Debris, Emit(Bits, 0.9f, 1.f, 1.f, 1.f, SpreadCm * 0.5f), Feet + UpZ * 8.0, UpZ, Cfg.Stone); }
		};
		if (Kind == TEXT("slam"))
		{
			// Le sol encaisse : pierre qui se soulève autour de lui, énergie qui monte ; ni anneau ni fissure
			Ground(10.f, 90.f, 14.f);
			const int32 Slabs = bFull ? 6 : 3;
			for (int32 I = 0; I < Slabs; ++I)
			{
				const FVector D = Yaw(F, 360.f / static_cast<float>(Slabs) * (static_cast<float>(I) + 0.6f * Hash(I, 131)));
				FBSVfxSpike P;
				P.Base = Feet + D * FMath::Lerp(60.f, 130.f, Hash(I, 132));
				P.Dir = (D * 0.8 + UpZ).GetSafeNormal();
				P.HeightCm = FMath::Lerp(20.f, 48.f, Hash(I, 133));
				P.WidthCm = P.HeightCm * 0.9f;
				P.Rise = 0.05f;
				P.Hold = 0.35f;
				P.Fall = 0.45f;
				P.bSolid = true;
				P.Color = Cfg.Stone;
				Sim.Add(P);
				if (bFull) { Spear(Sim, R, Feet + D * 40.0 + UpZ * 15.0, (D + UpZ * 0.9).GetSafeNormal(), FMath::Lerp(110.f, 190.f, Hash(I, 134)), 0.13f, 0.28f, 1.8f, 0.22f, 0.f, 260.f); }
			}
			Sim.Burst(Cfg.Bursts.Sparks, Emit(bFull ? 18.f : 8.f, 1.1f), Feet + UpZ * 20.0, UpZ, R.Core);
			Light(Sim, Feet + UpZ * 90.0, R.Body, bFull ? 3.f : 1.5f, 600.f, 0.3f);
		}
		else if (Kind == TEXT("rift"))
		{
			// Elle sort de la pierre : pointes de lumière inégales et serrées, jamais une colonne pleine
			Ground(8.f, 70.f, 12.f);
			const int32 Shafts = bFull ? 5 : 2;
			for (int32 I = 0; I < Shafts; ++I)
			{
				const FVector D = Yaw(F, 72.f * static_cast<float>(I) + 40.f * Hash(I, 135));
				Spear(Sim, R, Feet + D * FMath::Lerp(35.f, 80.f, Hash(I, 136)), (UpZ + D * 0.12).GetSafeNormal(), FMath::Lerp(180.f, 340.f, Hash(I, 137)), 0.2f, 0.45f, 2.f, 0.3f, 0.04f * static_cast<float>(I), 260.f);
			}
			Sim.Burst(Cfg.Bursts.Embers, Emit(12.f, 1.6f), Feet + UpZ * 30.0, UpZ, R.Body);
			Light(Sim, Feet + UpZ * 120.0, R.Body, bFull ? 3.f : 1.5f, 600.f, 0.45f);
		}
		else if (Kind == TEXT("echo"))
		{
			// L'air fendu derrière lui, à trois hauteurs
			for (int32 I = 0; I < 3; ++I)
			{
				const FVector At = Feet + UpZ * (55.0 + 45.0 * static_cast<double>(I)) + Yaw(F, 90.f) * (static_cast<double>(I - 1) * 14.0);
				Spear(Sim, R, At, -F, I == 1 ? 480.f : 330.f, 0.09f, 0.28f, 1.6f, 0.25f, 0.03f * static_cast<float>(I), 260.f);
			}
			Sim.Burst(Cfg.Bursts.Sparks, Emit(8.f, 0.9f), Feet + UpZ * 100.0, -F, R.Core);
		}
		else if (Kind == TEXT("embers") || Kind == TEXT("rise"))
		{
			const bool bRise = Kind == TEXT("rise");
			if (bRise)
			{
				Ground(4.f, 60.f, 0.f);
				// La vie remonte : des filets partent du sol, tournent autour de lui et rentrent dans la poitrine
				const int32 Threads = bFull ? 9 : 4;
				for (int32 I = 0; I < Threads; ++I)
				{
					const FVector Out = Yaw(F, 360.f * (static_cast<float>(I) + 0.5f * Hash(I, 138)) / static_cast<float>(Threads));
					FBSVfxWisp W;
					W.From = Feet + Out * static_cast<double>(FMath::Lerp(70.f, 135.f, Hash(I, 139))) + UpZ * 6.0;
					W.To = Feet + Out * 10.0 + UpZ * 115.0;
					W.Lift = Yaw(Out, 95.f) * 110.0 + UpZ * static_cast<double>(FMath::Lerp(40.f, 130.f, Hash(I, 140)));
					W.Life = FMath::Lerp(0.45f, 0.75f, Hash(I, 141));
					W.Tail = 0.5f;
					W.RadiusCm = FMath::Lerp(4.f, 8.f, Hash(I, 142));
					W.Energy = 1.7f;
					W.DelayS = 0.18f * Hash(I, 143);
					W.bFree = true;
					W.Ramp = R;
					Sim.Add(W);
				}
			}
			Sim.Burst(Cfg.Bursts.Embers, Emit(bFull ? 18.f : 8.f, 1.5f, 1.2f, 1.f, 1.f, 45.f), Feet + UpZ * (bRise ? 30.0 : 90.0), UpZ, R.Body);
			Light(Sim, Feet + UpZ * 90.0, R.Body, bFull ? 1.6f : 0.8f, 400.f, bRise ? 0.6f : 0.4f);
		}
		else if (Kind == TEXT("fall"))
		{
			Ground(6.f, 60.f, 3.f); // le corps touche terre : poussière seule, aucune lumière
		}
		else if (Kind == TEXT("dust"))
		{
			Ground(4.f, 45.f, 0.f);
		}
	}

	void ItemWings(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("pulse"));
		const float Turn = ItemTurn(Feet);
		const FVector F = Yaw(FVector(1, 0, 0), Turn);
		// Second souffle : deux éventails de plumes se déploient depuis les épaules, la plus longue en haut
		for (int32 Half = -1; Half <= 1; Half += 2)
		{
			const FVector Out = Yaw(F, 90.f * static_cast<float>(Half));
			for (int32 I = 0; I < 6; ++I)
			{
				const float K = static_cast<float>(I) / 5.f;
				const float Rise = FMath::DegreesToRadians(FMath::Lerp(78.f, -12.f, K));
				const FVector D = (Out * static_cast<double>(FMath::Cos(Rise)) + UpZ * static_cast<double>(FMath::Sin(Rise)) - F * 0.25).GetSafeNormal();
				Spear(Sim, R, Feet + UpZ * 125.0 + Out * 14.0 + D * 18.0, D, FMath::Lerp(215.f, 95.f, K) * FMath::Lerp(0.92f, 1.08f, Hash(I + Half, 78)), FMath::Lerp(0.17f, 0.11f, K), 0.75f, 1.5f, 0.3f, 0.035f * static_cast<float>(5 - I));
			}
		}
		Sim.Burst(Cfg.Bursts.Embers, Emit(18.f, 0.9f, 0.9f, 1.3f, 1.f, 60.f), Feet + UpZ * 130.0, UpZ, Mix(Color, R.Core, 0.4f));
		Light(Sim, Feet + UpZ * 150.0, Color, S.N(TEXT("pulse.light")) * 1.5f, 420.f, 0.7f);
	}

	void ItemPulse(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("pulse"));
		const float Turn = ItemTurn(Feet);
		const float Life = S.N(TEXT("pulse.life_s"));
		// Traits qui s'élèvent autour du corps, en escalier : la vie remonte
		const int32 N = S.I(TEXT("pulse.strands"));
		for (int32 I = 0; I < N; ++I)
		{
			const float K = static_cast<float>(I);
			const FVector Out = Yaw(FVector(1, 0, 0), Turn + 137.5f * K);
			const FVector At = Feet + Out * static_cast<double>(S.N(TEXT("pulse.around")) * CmPerM * FMath::Lerp(0.85f, 1.25f, Hash(I, 31))) + UpZ * static_cast<double>(15.f + 45.f * Hash(I, 32));
			Spear(Sim, R, At, (UpZ - Out * 0.12).GetSafeNormal(), S.N(TEXT("pulse.height")) * CmPerM * FMath::Lerp(0.6f, 1.f, Hash(I, 33)), S.N(TEXT("pulse.width")), Life, S.N(TEXT("pulse.energy")), 0.6f, 0.045f * K);
		}
		Sim.Burst(Cfg.Bursts.Embers, Emit(S.N(TEXT("pulse.embers")), 0.7f, 0.8f, 0.8f, 1.f, 35.f), Feet + UpZ * 60.0, UpZ, Mix(Color, R.Core, 0.4f));
		Flare(Sim, Cfg, Feet + UpZ * 110.0, Color, S.N(TEXT("pulse.flare")));
		Light(Sim, Feet + UpZ * 110.0, Color, S.N(TEXT("pulse.light")), 320.f, Life);
	}

	void ItemReady(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("ready"));
		const FVector Chest = Feet + UpZ * (S.N(TEXT("ready.chest")) * CmPerM);
		const float Turn = ItemTurn(Feet);
		const float Reach = S.N(TEXT("ready.reach")) * CmPerM;
		// Longues aiguilles aspirées vers la poitrine, puis le cœur qui s'allume
		const int32 N = S.I(TEXT("ready.points"));
		for (int32 I = 0; I < N; ++I)
		{
			const FVector D = (Yaw(FVector(1, 0, 0), Turn + 360.f * static_cast<float>(I) / static_cast<float>(FMath::Max(N, 1))) + UpZ * static_cast<double>(FMath::Lerp(-0.35f, 0.8f, Hash(I, 41)))).GetSafeNormal();
			Spear(Sim, R, Chest + D * static_cast<double>(Reach), D * -1.0, Reach * 0.9f, S.N(TEXT("ready.width")), S.N(TEXT("ready.life_s")), S.N(TEXT("ready.energy")), 0.45f, 0.015f * static_cast<float>(I));
		}
		Sim.Burst(Cfg.Bursts.Flare, Emit(1.f, 1.f, S.N(TEXT("ready.flare")), 1.3f, 1.f, 0.f, S.N(TEXT("ready.life_s")) * 0.6f), Chest, UpZ, Color);
		Light(Sim, Chest, Color, S.N(TEXT("ready.light")), 320.f, 0.3f, 0.12f);
	}

	void ItemBroken(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("broken"));
		const FVector Chest = Feet + UpZ * (S.N(TEXT("broken.chest")) * CmPerM);
		const float Turn = ItemTurn(Feet);
		// Les pans du bouclier éclatent vers l'extérieur : de grands morceaux courbes, puis la poussière de verre
		const int32 Panes = S.I(TEXT("broken.panes"));
		for (int32 I = 0; I < Panes; ++I)
		{
			const FVector Out = (Yaw(FVector(1, 0, 0), Turn + 360.f * static_cast<float>(I) / static_cast<float>(FMath::Max(Panes, 1))) + UpZ * static_cast<double>(FMath::Lerp(-0.2f, 0.45f, Hash(I, 72)))).GetSafeNormal();
			FBSVfxBlade B;
			B.Ramp = R;
			B.Center = Chest;
			B.Dir = Out;
			B.R0 = 70.f;
			B.R1 = S.N(TEXT("broken.reach")) * CmPerM * FMath::Lerp(0.8f, 1.15f, Hash(I, 73));
			B.HalfDeg = 17.f;
			B.WidthCm = S.N(TEXT("broken.pane")) * CmPerM;
			B.ThickCm = 5.f;
			B.Side = 0.f;
			B.TiltDeg = 180.f * Hash(I, 74) - 90.f;
			B.Life = S.N(TEXT("broken.life_s"));
			B.Energy = S.N(TEXT("broken.energy"));
			Sim.Add(B);
		}
		Sim.TimeShards(Chest, S.I(TEXT("broken.shards")), S.N(TEXT("broken.speed")), S.N(TEXT("broken.hang_s")), Mix(Color, R.Core, 0.5f));
		Sim.Burst(Cfg.Bursts.Sparks, Emit(S.N(TEXT("broken.sparks")), 0.9f), Chest, UpZ, R.Core);
		Flare(Sim, Cfg, Chest, R.Core, S.N(TEXT("broken.flare")));
		Light(Sim, Chest, Color, S.N(TEXT("broken.light")), 380.f, 0.22f);
	}

	void ItemHeldShield(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float PhaseS, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("broken"));
		// Trois pans dressés qui tournent autour du corps : le bouclier tient encore
		for (int32 I = 0; I < 3; ++I)
		{
			FBSVfxBlade B;
			B.Ramp = R;
			B.Center = Feet + UpZ * 100.0;
			B.Dir = Yaw(FVector(1, 0, 0), PhaseS * S.N(TEXT("held.turn_deg_s")) + 120.f * static_cast<float>(I));
			B.R0 = B.R1 = S.N(TEXT("held.radius")) * CmPerM;
			B.HalfDeg = 32.f;
			B.WidthCm = S.N(TEXT("held.width")) * CmPerM;
			B.ThickCm = 4.f;
			B.Side = 1.f;
			B.Sweep = 0.4f;
			B.TiltDeg = 78.f;
			B.Life = S.N(TEXT("held.life_s"));
			B.Energy = S.N(TEXT("held.energy"));
			Sim.Add(B);
		}
	}

	void ItemHeldCharges(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float PhaseS, int32 Count, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("ready"));
		// Une aiguille par charge, dressée à l'épaule : elles se comptent
		for (int32 I = 0; I < FMath::Clamp(Count, 0, 6); ++I)
		{
			const FVector Out = Yaw(FVector(1, 0, 0), PhaseS * S.N(TEXT("held.turn_deg_s")) + 120.f * static_cast<float>(I));
			Spear(Sim, R, Feet + Out * static_cast<double>(S.N(TEXT("held.radius")) * CmPerM) + UpZ * 125.0, UpZ, S.N(TEXT("held.needle")) * CmPerM, 0.16f, S.N(TEXT("held.life_s")), S.N(TEXT("held.energy")), 0.3f);
		}
	}

	void ItemHeldRiposte(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float PhaseS, const FLinearColor& Color)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("held"));
		// Flammes ivoire qui sortent des épaules et du dos pendant la riposte
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector Out = Yaw(FVector(1, 0, 0), PhaseS * 97.f + 90.f * static_cast<float>(I));
			Tongue(Sim, R, Feet + Out * 38.0 + UpZ * 70.0, S.N(TEXT("held.flame")) * FMath::Lerp(0.7f, 1.f, Hash(I, 75)), 0.13f, S.N(TEXT("held.life_s")), S.N(TEXT("held.energy")), Out * 0.2, 0.05f * static_cast<float>(I));
		}
		Light(Sim, Feet + UpZ * 110.0, Color, 0.8f, 300.f, S.N(TEXT("held.life_s")));
	}

	void ItemHeldBark(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color)
	{
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("broken"));
		const float Life = S.N(TEXT("held.life_s"));
		// Épines plantées dans le corps, pointe dehors, sur trois rangs décalés : qui frappe se pique. Rien ne tourne
		for (int32 I = 0; I < 12; ++I)
		{
			const int32 Row = I / 4;
			const FVector Out = Yaw(FVector(1, 0, 0), 90.f * static_cast<float>(I % 4) + 30.f * static_cast<float>(Row) + 14.f * Hash(I, 81));
			const FVector D = (Out + UpZ * static_cast<double>(FMath::Lerp(0.1f, 0.75f, static_cast<float>(Row) * 0.5f))).GetSafeNormal();
			Spear(Sim, R, Feet + Out * 30.0 + UpZ * static_cast<double>(58.f + 42.f * static_cast<float>(Row)), D, 46.f * FMath::Lerp(0.8f, 1.2f, Hash(I, 82)), 0.2f, Life, S.N(TEXT("held.energy")), 0.05f);
		}
	}

	void ItemHeldHeavy(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float PhaseS, const FLinearColor& Color)
	{
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("pulse"));
		const float Life = S.N(TEXT("held.life_s"));
		// Traits qui tombent des hanches vers les pieds, un peu de poussière au sol : les jambes pèsent
		for (int32 I = 0; I < 6; ++I)
		{
			const FVector Out = Yaw(FVector(1, 0, 0), PhaseS * 53.f + 60.f * static_cast<float>(I));
			Spear(Sim, R, Feet + Out * static_cast<double>(30.f + 14.f * Hash(I, 83)) + UpZ * 88.0, (Out * 0.18 - UpZ).GetSafeNormal(), 82.f * FMath::Lerp(0.7f, 1.f, Hash(I, 84)), 0.11f, Life * 0.8f, S.N(TEXT("held.energy")), 0.75f, 0.05f * static_cast<float>(I));
		}
		Sim.Burst(Cfg.Bursts.Smoke, Emit(2.f, 0.4f, 0.4f, 0.6f, 0.4f, 25.f), Feet + UpZ * 8.0, UpZ, R.Dust);
	}

	void ItemHeldCracked(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color)
	{
		const FBSVfxSheet& S = Cfg.Items;
		const FBSVfxRamp R = ItemRamp(S, Color, TEXT("broken"));
		const float Life = S.N(TEXT("held.life_s"));
		// Trois fêlures en zigzag autour du torse, des épaules à la taille, et un éclat qui s'en détache
		for (int32 I = 0; I < 3; ++I)
		{
			const float Turn = 120.f * static_cast<float>(I) + 25.f;
			FVector From = Feet + Yaw(FVector(1, 0, 0), Turn) * 38.0 + UpZ * 152.0;
			for (int32 J = 0; J < 4; ++J)
			{
				const float Side = (J % 2 == 0 ? 1.f : -1.f) * (22.f + 12.f * Hash(I * 4 + J, 85));
				const FVector To = Feet + Yaw(FVector(1, 0, 0), Turn + Side) * 40.0 + UpZ * static_cast<double>(152.f - 20.f * static_cast<float>(J + 1));
				const FVector Way = To - From;
				Spear(Sim, R, From, Way.GetSafeNormal(), static_cast<float>(Way.Size()) * 1.15f, FMath::Lerp(0.11f, 0.06f, static_cast<float>(J) / 3.f), Life, S.N(TEXT("held.energy")) * 1.3f, 0.05f);
				From = To;
			}
		}
		Sim.TimeShards(Feet + UpZ * 118.0, 2, S.N(TEXT("broken.speed")) * 0.25f, 0.05f, Mix(Color, R.Core, 0.5f));
	}

	void BodyTrail(FBSVfxSim& Sim, const FBSVfxRamp& Ramp, int32 Key, const FVector& Chest, float RadiusM, float LifeS, float Energy)
	{
		const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient);
		Sim.FeedTrail(Key, Chest, RadiusM * CmPerM, LifeS, Energy, Ramp);
	}
}
