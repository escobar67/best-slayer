#include "Vfx/BSVfxSim.h"

#include "Vfx/BSVfxFeedback.h"

namespace BSVfxSimDetail
{
	using namespace BSVfxMath;

	/** À plus de tant de fois sa taille, une pierre naît sans sa cassure à mi-hauteur : elle ne se verrait pas. */
	constexpr float SmallTimes = 13.f;
	/** Une dalle d'onde ne vit que 1,1 m de course : l'œil n'a pas le temps d'y lire une cassure. */
	constexpr float WaveTimes = 7.f;

	/** 1 loin de l'œil, 0 contre lui : ce qui reste derrière le héros ne grossit pas devant la caméra. */
	float FarFrom(const FVector& At, const FVector& Camera, float NearCm)
	{
		return NearCm > 0.f ? BSVfxMath::SmoothStep(NearCm * 0.4f, NearCm, static_cast<float>((At - Camera).Size())) : 1.f;
	}

	/** Part de vie écoulée, ou −1 tant que le retard n'est pas passé (Age < 0). */
	float Phase(float Age, float Life)
	{
		return Age < 0.f ? -1.f : FMath::Clamp(Age / FMath::Max(Life, 0.001f), 0.f, 1.f);
	}

	FVector2D Tag(float Across, float Along, int32 Seed)
	{
		return FVector2D(Across, FMath::Clamp(Along, 0.f, 0.999f) * 1.f + 10.f * static_cast<float>(1 + Seed % 8));
	}

	const FVector2D Sharp(0.0, -1.0);

	/** Bloc arraché, de base Du × Dv et de sommet Top : quatre flancs brisés à mi-hauteur, coins et arêtes déplacés par la graine, facettes de tons
	 *  inégaux, pied sombre au contact. bFar : mêmes coins et même silhouette, sans la cassure (10 triangles au lieu de 18).
	 *  Eye : les faces qui tournent franchement le dos à l'œil ne sont pas envoyées ; le bloc, fermé et opaque, les cachait déjà. */
	void Block(FBSVfxMesh& Out, const FVector& Base, const FVector& Du, const FVector& Dv, const FVector& Top, float Pinch,
		const FLinearColor& Side, const FLinearColor& Cap, int32 Seed, bool bFar = false, const FVector* Eye = nullptr)
	{
		const FVector Heart = Base + Top * 0.45;
		const auto Face3 = [&](const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Ca, const FLinearColor& Cb, const FLinearColor& Cc)
		{
			if (Eye)
			{
				const FVector Mean = (A + B + C) / 3.0;
				const FVector Raw = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
				const double Turned = FVector::DotProduct(Raw, (*Eye - Mean).GetSafeNormal()) * (FVector::DotProduct(Raw, Mean - Heart) < 0.0 ? -1.0 : 1.0);
				if (Turned < -0.1) { return; } // marge : la caméra peut avancer d'une image
			}
			Out.Tri(A, B, C, Ca, Cb, Cc, Sharp, Sharp, Sharp);
		};
		const auto Face4 = [&](const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FLinearColor& Low, const FLinearColor& High)
		{
			Face3(A, B, C, Low, Low, High);
			Face3(A, C, D, Low, High, High);
		};
		const auto Jit = [Seed](int32 I, int32 Salt) { return Hash(Seed * 7 + I, Salt) - 0.5f; };
		const FVector Corner[4] = {-Du - Dv, Du - Dv, Du + Dv, -Du + Dv};
		const float Waist = 0.38f + 0.3f * (Jit(0, 180) + 0.5f);
		FVector Foot[4], Mid[4], Lid[4];
		for (int32 I = 0; I < 4; ++I)
		{
			Foot[I] = Base + Corner[I] * static_cast<double>(1.f - 0.24f * (Jit(I, 181) + 0.5f));
			Mid[I] = Base + Corner[I] * static_cast<double>(FMath::Lerp(1.f, Pinch, Waist) * (1.f + 0.42f * Jit(I, 182))) + Top * static_cast<double>(Waist + 0.24f * Jit(I, 183));
			Lid[I] = Base + Corner[I] * static_cast<double>(Pinch * (1.f + 0.34f * Jit(I, 184))) + Top * static_cast<double>(1.f - 0.2f * (Jit(I, 185) + 0.5f));
		}
		const auto Shade = [](const FLinearColor& C, float K) { return FLinearColor(C.R * K, C.G * K, C.B * K, 1.f); };
		for (int32 I = 0; I < 4; ++I)
		{
			const int32 J = (I + 1) % 4;
			// Une face sur deux dans l'ombre, cassures franches : de la pierre taillée, jamais un cône lisse
			const float Face = I == 0 ? 1.f : I == 1 ? 0.5f : I == 2 ? 0.78f : 0.62f;
			const float Lower = Face * (0.82f + 0.4f * Jit(I, 186)), Upper = Face * (1.02f + 0.5f * Jit(I, 187));
			const FLinearColor Dirt = Shade(Side, 0.34f * Lower), Belt = Shade(Side, 0.8f * Lower), Rise0 = Shade(Side, 0.72f * Upper), Crest = Shade(Side, 1.08f * Upper);
			if (bFar)
			{
				Face4(Foot[I], Foot[J], Lid[J], Lid[I], Dirt, Crest);
				continue;
			}
			Face4(Foot[I], Foot[J], Mid[J], Mid[I], Dirt, Belt);
			Face4(Mid[I], Mid[J], Lid[J], Lid[I], Rise0, Crest);
		}
		const FLinearColor Worn = Shade(Cap, 0.86f);
		Face3(Lid[0], Lid[1], Lid[2], Cap, Worn, Cap);
		Face3(Lid[0], Lid[2], Lid[3], Cap, Cap, Worn);
	}

	template <typename T>
	void AgeAll(TArray<T>& Items, float Dt, bool bFrozen)
	{
		for (int32 I = Items.Num() - 1; I >= 0; --I)
		{
			if (bFrozen && Items[I].bStill)
			{
				continue;
			}
			Items[I].Age += Dt;
			if (Items[I].Age >= Items[I].Life)
			{
				Items.RemoveAt(I);
			}
		}
	}

	template <typename T>
	void AddCapped(TArray<T>& Items, const T& Item, int32 Cap)
	{
		if (Cap <= 0)
		{
			return;
		}
		if (Items.Num() >= Cap)
		{
			Items.RemoveAt(0); // le plus ancien, déjà presque éteint, laisse sa place
		}
		Items.Add(Item);
	}

	/** Comme AddCapped, par étage : l'ambiance laisse sa place d'abord, puis le héros ; un danger ne cède qu'à un danger. */
	template <typename T>
	void AddByTier(TArray<T>& Items, const T& Item, int32 Cap)
	{
		if (Cap <= 0)
		{
			return;
		}
		if (Items.Num() >= Cap)
		{
			int32 Out = 0;
			for (int32 I = 1; I < Items.Num(); ++I)
			{
				if (Items[I].Tier > Items[Out].Tier) { Out = I; }
			}
			if (Items[Out].Tier < Item.Tier)
			{
				return;
			}
			Items.RemoveAt(Out);
		}
		Items.Add(Item);
	}

	/** Comme AddCapped, mais une marque d'alerte ne laisse sa place qu'à une autre alerte : un danger annoncé reste lisible. */
	template <typename T>
	void AddKeepingOmens(TArray<T>& Items, const T& Item, int32 Cap)
	{
		if (Cap <= 0)
		{
			return;
		}
		if (Items.Num() >= Cap)
		{
			int32 Out = -1;
			for (int32 I = 0; I < Items.Num(); ++I)
			{
				if (Items[I].Omen == 0 && (Out < 0 || Items[I].Tier > Items[Out].Tier)) { Out = I; }
			}
			if (Out < 0)
			{
				if (Item.Omen == 0)
				{
					return;
				}
				Out = 0;
			}
			else if (Item.Omen == 0 && Items[Out].Tier < Item.Tier)
			{
				return;
			}
			Items.RemoveAt(Out);
		}
		Items.Add(Item);
	}

	/** Rang d'une pierre : ambiance, héros, coup ennemi, puis alerte. Budget plein, elle prend la place d'une pierre de rang égal ou inférieur, la plus avancée. */
	inline int32 StoneRank(const FBSVfxSpike& S)
	{
		return S.Omen != 0 ? 2 : S.bFoe ? 1 : S.Tier == EBSVfxTier::Ambient ? -1 : 0;
	}

	inline void AddStone(TArray<FBSVfxSpike>& Items, const FBSVfxSpike& Item, int32 Cap)
	{
		if (Cap <= 0)
		{
			return;
		}
		if (Items.Num() >= Cap)
		{
			int32 Out = -1;
			float Best = 0.f;
			for (int32 I = 0; I < Items.Num(); ++I)
			{
				const int32 Rank = StoneRank(Items[I]);
				if (Rank > StoneRank(Item))
				{
					continue;
				}
				// D'abord le rang le plus bas, puis la pierre la plus proche de sa fin : elle ne saute pas aux yeux
				const float Done = Items[I].Age / FMath::Max(Items[I].Rise + Items[I].Hold + Items[I].Fall, 0.01f);
				const float Score = static_cast<float>(-10 * Rank) + FMath::Clamp(Done, -1.f, 1.f);
				if (Out < 0 || Score > Best)
				{
					Out = I;
					Best = Score;
				}
			}
			if (Out < 0)
			{
				return;
			}
			Items.RemoveAt(Out);
		}
		Items.Add(Item);
	}
}

void FBSVfxSim::SetDangers(const TFunction<float(const FVector&)>& InGap)
{
	bDangers = static_cast<bool>(InGap);
	if (bDangers)
	{
		DangerGap = InGap; // gardé après la fin du danger, le temps que l'ambiance remonte
	}
}

float FBSVfxSim::Quiet(EBSVfxTier InTier, const FVector& At) const
{
	if (InTier != EBSVfxTier::Ambient || QuietNow <= 0.f || Budget.QuietShare >= 1.f || !DangerGap)
	{
		return 1.f;
	}
	const float Near = 1.f - BSVfxMath::SmoothStep(Budget.QuietCm, Budget.QuietCm * 1.35f, DangerGap(At));
	return FMath::Lerp(1.f, Budget.QuietShare, Near * QuietNow);
}

float FBSVfxSim::TakeFlash()
{
	if (!FlashGate)
	{
		return 1.f;
	}
	if (!bFlashAsked)
	{
		FlashScale = FlashGate->Request(FlashNowS);
		bFlashAsked = true;
	}
	return FlashScale;
}

void FBSVfxSim::EndOmen(int32 Id)
{
	if (Id == 0)
	{
		return;
	}
	for (FBSVfxTongue& T : Tongues)
	{
		if (T.Omen == Id || T.Group == Id)
		{
			T.Life = T.Age < 0.f ? 0.f : FMath::Min(T.Life, T.Age + 0.1f);
			T.Age = FMath::Max(T.Age, 0.f);
		}
	}
	for (FBSVfxSpike& S : Spikes)
	{
		if (S.Omen == Id)
		{
			if (S.Age < 0.f)
			{
				S.Age = S.Rise + S.Hold + S.Fall; // pas encore sortie : elle ne sortira pas
			}
			else
			{
				S.Hold = FMath::Clamp(S.Age - S.Rise, 0.f, S.Hold);
			}
		}
	}
}

float FBSVfxLight::Now() const
{
	if (Age < 0.f || Age >= Life)
	{
		return 0.f;
	}
	if (Age < Rise)
	{
		return Energy * Age / Rise;
	}
	const float Left = 1.f - (Age - Rise) / FMath::Max(Life - Rise, 0.001f);
	return Energy * Left * Left;
}

float FBSVfxCrater::Opacity() const
{
	const float T = FMath::Clamp(Age / FMath::Max(Life, 0.01f), 0.f, 1.f);
	return Alpha * FMath::Clamp((1.f - T) / 0.4f, 0.f, 1.f);
}

float FBSVfxCrater::Radius() const
{
	if (GrowS <= 0.f)
	{
		return RadiusCm;
	}
	const float Left = 1.f - FMath::Clamp(Age / GrowS, 0.f, 1.f);
	return RadiusCm * FMath::Lerp(0.18f, 1.f, 1.f - Left * Left * Left);
}

float FBSVfxWave::Radius() const
{
	return FMath::Lerp(R0, R1, FMath::Clamp(Age / FMath::Max(Dur, 0.01f), 0.f, 1.f));
}

float FBSVfxWave::Strength() const
{
	const float K = FMath::Clamp(Age / FMath::Max(Dur, 0.01f), 0.f, 1.f);
	float S = FMath::Clamp(K / 0.04f, 0.35f, 1.f);
	if (Retired >= 0.f)
	{
		S *= FMath::Clamp(1.f - Retired / FMath::Max(FadeOutS, 0.01f), 0.f, 1.f);
	}
	return S;
}

float FBSVfxWave::Profile(float Across)
{
	return (1.f - BSVfxMath::SmoothStep(0.35f, 1.f, Across)) * BSVfxMath::SmoothStep(-1.f, -0.15f, Across);
}

int32 FBSVfxZoneLayer::Amount(float AreaM2) const
{
	return FMath::Clamp(FMath::RoundToInt(PerM2 * AreaM2), Min, Max);
}

float FBSVfxZone::Envelope(float InAge, float InDuration, float Birth, float Death)
{
	const float In = Birth > 0.f ? FMath::Clamp(InAge / Birth, 0.f, 1.f) : 1.f;
	if (InDuration < 0.f)
	{
		return In;
	}
	const float Out = InAge <= InDuration ? 1.f : (Death > 0.f ? FMath::Clamp(1.f - (InAge - InDuration) / Death, 0.f, 1.f) : 0.f);
	return In * Out;
}

float FBSVfxZone::FlickerAt(float T)
{
	return 0.5f * FMath::Sin(T) + 0.3f * FMath::Sin(2.31f * T + 1.7f) + 0.2f * FMath::Sin(5.13f * T + 0.4f);
}

float FBSVfxZone::AreaM2() const
{
	return (B > 0.f ? A * B : PI * A * A) / 10000.f;
}

// --- Ajouts ---------------------------------------------------------------------------------------------------------

float FBSVfxSim::Alpha(float Energy, float Fade) const
{
	return FMath::Clamp(Energy / FMath::Max(Budget.EnergyRef, 0.01f) * Fade, 0.f, 1.f);
}

void FBSVfxSim::AddParticle(const FParticle& P)
{
	if (Particles.Num() < Budget.Particles)
	{
		Particles.Add(P);
		return;
	}
	if (P.bAmbient)
	{
		return;
	}
	// Plafond atteint : l'étage le plus bas cède d'abord, puis, à étage égal, la particule la plus proche de sa fin
	const auto Weight = [](const FParticle& Q) { return Q.bAmbient ? 10.f : 2.f * static_cast<float>(Q.Tier) + FMath::Min(Q.Age / FMath::Max(Q.Life, 0.01f), 1.f); };
	int32 Worst = -1;
	float Most = 2.f * static_cast<float>(P.Tier) + 0.5f;
	for (int32 I = 0; I < Particles.Num() && Most < 10.f; ++I)
	{
		const float Share = Weight(Particles[I]);
		if (Share > Most)
		{
			Most = Share;
			Worst = I;
		}
	}
	if (Worst >= 0)
	{
		Particles[Worst] = P;
	}
	else if (P.Kind == EBSVfxPart::Flare)
	{
		// L'éclair d'une touche passe avant une poussière : il prend la place de la plus ancienne
		for (FParticle& Old : Particles)
		{
			if (Old.Kind != EBSVfxPart::Flare && Old.Tier >= P.Tier)
			{
				Old = P;
				return;
			}
		}
	}
}

void FBSVfxSim::Burst(const FBSVfxBurst& Preset, const FBSVfxEmit& Emit, const FVector& At, const FVector& Dir, const FLinearColor& Color)
{
	using namespace BSVfxMath;
	int32 Want = Emit.Count > 0 ? Emit.Count : Preset.Amount;
	if (Preset.Kind != EBSVfxPart::Flare)
	{
		Want = FMath::Max(FMath::RoundToInt(static_cast<float>(Want) * Density), 1);
	}
	const FVector Axis = Dir.IsNearlyZero() ? FVector(0, 0, 1) : Dir.GetSafeNormal();
	FVector U, V;
	Basis(Axis, U, V);
	const float MinCos = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(Preset.SpreadDeg, 0.f, 180.f)));
	for (int32 I = 0; I < Want; ++I)
	{
		const int32 Id = ++Serial;
		const float C = FMath::Lerp(MinCos, 1.f, Hash(Id, 0));
		const float S = FMath::Sqrt(FMath::Max(1.f - C * C, 0.f));
		const float Phi = 2.f * PI * Hash(Id, 1);
		const FVector D = Axis * C + (U * FMath::Cos(Phi) + V * FMath::Sin(Phi)) * S;
		FParticle P;
		P.Kind = Preset.Kind;
		P.Pos = At;
		if (Emit.Radius > 0.f)
		{
			const float A = 2.f * PI * Hash(Id, 6);
			P.Pos += FVector(FMath::Cos(A), FMath::Sin(A), 0.0) * (Emit.Radius * FMath::Sqrt(Hash(Id, 7)));
		}
		P.Vel = D * (FMath::Lerp(Preset.Speed0, Preset.Speed1, Hash(Id, 2)) * Emit.Speed);
		P.Life = FMath::Max(Preset.Life * Emit.Life * FMath::Lerp(0.65f, 1.f, Hash(Id, 3)), 0.03f);
		P.Age = -Emit.DelayS;
		P.Size = FMath::Lerp(Preset.Size0, Preset.Size1, Hash(Id, 4)) * Emit.Size;
		P.Gravity = Preset.Gravity;
		P.Damp = Preset.Damp;
		P.Grow0 = Preset.Grow0;
		P.Grow1 = Preset.Grow1;
		P.Alpha = Preset.Alpha * Emit.Alpha * (Preset.Kind == EBSVfxPart::Flare ? TakeFlash() : 1.f);
		P.Floor = FloorZ;
		P.Spin = 2.f * PI * Hash(Id, 5);
		P.SpinRate = (Preset.Kind == EBSVfxPart::Chunk ? 14.f : 0.8f) * (Hash(Id, 8) * 2.f - 1.f);
		P.Seed = Id;
		P.Color = Color;
		P.bLoud = bFoeStones || bSignal;
		P.Tier = Rank(EBSVfxTier::None, false);
		P.bFar = P.Kind == EBSVfxPart::Chunk && SeenSmall(P.Pos, P.Size);
		AddParticle(P);
	}
}

void FBSVfxSim::TimeShards(const FVector& At, int32 Count, float SpeedM, float HangS, const FLinearColor& Color)
{
	using namespace BSVfxMath;
	for (int32 I = 0; I < Count; ++I)
	{
		const int32 Id = ++Serial;
		const FVector D = FVector(Hash(Id, 0) * 2.f - 1.f, Hash(Id, 2) * 2.f - 1.f, FMath::Lerp(0.1f, 1.f, Hash(Id, 1))).GetSafeNormal();
		FParticle P;
		P.Kind = EBSVfxPart::Shard;
		P.Pos = At;
		P.Dash = 0.07f;
		P.Vel = D * (SpeedM * CmPerM * FMath::Lerp(0.12f, 0.22f, Hash(Id, 7)) / P.Dash);
		P.Life = P.Dash + HangS * FMath::Lerp(0.7f, 1.3f, Hash(Id, 8)) + 0.12f;
		P.Size = FMath::Lerp(7.f, 16.f, Hash(Id, 3));
		P.Spin = 2.f * PI * Hash(Id, 4);
		P.Seed = Id;
		P.Color = Color;
		P.Tier = Rank(EBSVfxTier::None, false);
		AddParticle(P);
	}
}

void FBSVfxSim::Add(const FBSVfxTongue& T)
{
	FBSVfxTongue N = T;
	N.bFoe = T.bFoe || bFoeStones || bSignal || T.Omen != 0;
	N.Tier = Rank(T.Tier, T.Omen != 0);
	N.Age = -T.DelayS;
	N.Seed = ++Serial;
	BSVfxSimDetail::AddKeepingOmens(Tongues, N, Budget.Tongues);
}

void FBSVfxSim::Add(const FBSVfxBlade& B)
{
	FBSVfxBlade N = B;
	N.bFoe = B.bFoe || bFoeStones || bSignal;
	N.Tier = Rank(B.Tier, false);
	N.Age = -B.DelayS;
	N.Seed = ++Serial;
	BSVfxSimDetail::AddByTier(Blades, N, Budget.Blades);
}

void FBSVfxSim::Add(const FBSVfxSpear& S)
{
	FBSVfxSpear N = S;
	N.bFoe = S.bFoe || bFoeStones || bSignal;
	N.Tier = Rank(S.Tier, false);
	N.Age = -S.DelayS;
	N.Seed = ++Serial;
	BSVfxSimDetail::AddByTier(Spears, N, Budget.Spears);
}

void FBSVfxSim::Add(const FBSVfxSpike& S)
{
	FBSVfxSpike N = S;
	N.Age = -S.DelayS;
	N.Seed = ++Serial;
	N.bFoe = S.bFoe || bFoeStones;
	N.Tier = Rank(S.Tier, S.Omen != 0);
	Fit(N);
	N.bFar = N.HeightCm < 35.f || SeenSmall(N.Base, N.HeightCm); // sous 35 cm, la cassure ne se lit jamais
	BSVfxSimDetail::AddStone(Spikes, N, Budget.Spikes);
}

bool FBSVfxSim::SeenSmall(const FVector& At, float SizeCm) const
{
	return bLastEye && (At - LastEye).Size() > static_cast<double>(SizeCm * BSVfxSimDetail::SmallTimes);
}

void FBSVfxSim::NoteFoeBlow(const FVector& At, float ReachCm)
{
	FBSVfxFoeBlow B;
	B.At = At;
	B.ReachCm = ReachCm;
	BSVfxSimDetail::AddCapped(FoeBlows, B, 6);
}

void FBSVfxSim::Fit(FBSVfxSpike& Stone) const
{
	if (Stone.bSolid && Stone.Omen == 0 && !Stone.bFoe && !bFoeStones)
	{
		Sight.Clear(Stone);
	}
	if (Fence.ReachCm <= 0.f || !Stone.bSolid)
	{
		return;
	}
	// Plus fort débord de la pierre : son pied sur huit côtés, puis sa pointe
	constexpr float SlackCm = 6.f;
	const auto Over = [this, &Stone]()
	{
		const FVector Tip = Stone.Base + Stone.Dir * static_cast<double>(Stone.HeightCm);
		float Worst = 0.f;
		for (int32 I = 0; I < 8; ++I)
		{
			const FVector Out = BSVfxMath::Yaw(FVector(1, 0, 0), 45.f * static_cast<float>(I));
			Worst = FMath::Max(Worst, BSVfxMath::ConeGap(Fence.Feet, Fence.Fwd, Fence.ReachCm, Fence.HalfDeg, Stone.Base + Out * static_cast<double>(Stone.WidthCm * 0.6f)));
			Worst = FMath::Max(Worst, BSVfxMath::ConeGap(Fence.Feet, Fence.Fwd, Fence.ReachCm, Fence.HalfDeg, Tip + Out * static_cast<double>(Stone.WidthCm * 0.42f)));
		}
		return Worst - SlackCm;
	};
	if (Over() <= 0.f)
	{
		return;
	}
	Stone.Dir = FVector(Stone.Dir.X * 0.5, Stone.Dir.Y * 0.5, Stone.Dir.Z).GetSafeNormal(); // elle se redresse d'abord : le bord reste dessiné au bord
	const FVector Heart = Fence.HalfDeg < 90.f ? Fence.Feet + BSVfxMath::Flat(Fence.Fwd) * static_cast<double>(Fence.ReachCm * 0.6f) : Fence.Feet;
	for (int32 I = 0; I < 8; ++I)
	{
		const float Gap = Over();
		if (Gap <= 0.f)
		{
			return;
		}
		const FVector Way(Heart.X - Stone.Base.X, Heart.Y - Stone.Base.Y, 0.0);
		Stone.Base += Way.GetSafeNormal() * FMath::Min(static_cast<double>(Gap) + 1.0, Way.Size());
	}
}

void FBSVfxSim::Add(const FBSVfxLight& L)
{
	FBSVfxLight N = L;
	N.Tier = Rank(L.Tier, false);
	N.Age = -L.DelayS;
	if (L.Rise < 0.15f && L.Life < 0.7f)
	{
		N.Energy *= TakeFlash(); // une montée lente n'est pas un flash
	}
	BSVfxSimDetail::AddCapped(Lights, N, Budget.Lights * 3); // l'acteur n'allume que les plus fortes
}

void FBSVfxSim::Add(const FBSVfxCrater& C)
{
	FBSVfxCrater N = C;
	N.Age = 0.f;
	N.Id = ++Serial;
	BSVfxSimDetail::AddCapped(Craters, N, Budget.Craters);
}

void FBSVfxSim::Add(const FBSVfxClock& C)
{
	BSVfxSimDetail::AddCapped(Clocks, C, 12);
}

void FBSVfxSim::StartWave(const FBSVfxWave& W)
{
	EndWave(W.Id);
	FBSVfxWave N = W;
	N.Density = Density;
	N.Eye = LastEye;
	N.bEye = bLastEye;
	BSVfxSimDetail::AddCapped(Waves, N, 8);
}

void FBSVfxSim::EndWave(int32 Id)
{
	for (FBSVfxWave& W : Waves)
	{
		if (W.Id == Id && W.Retired < 0.f)
		{
			W.Retired = 0.f;
		}
	}
}

void FBSVfxSim::StartZone(const FBSVfxZone& Z)
{
	StopZone(Z.Id);
	FBSVfxZone N = Z;
	N.Tier = Rank(Z.Tier, false);
	N.Density = Density;
	N.Debt.Reset();
	for (int32 I = 0; I < N.Kind.Layers.Num(); ++I)
	{
		N.Debt.Add(0.f);
	}
	BSVfxSimDetail::AddCapped(Zones, N, 12);
}

void FBSVfxSim::MoveZone(int32 Id, const FVector& At, float RadiusCm)
{
	for (FBSVfxZone& Z : Zones)
	{
		if (Z.Id == Id && Z.Duration < 0.f)
		{
			Z.At = At;
			Z.A = RadiusCm;
		}
	}
}

void FBSVfxSim::KickZone(int32 Id)
{
	for (FBSVfxZone& Z : Zones)
	{
		if (Z.Id == Id)
		{
			Z.Kick = 1.f;
		}
	}
}

void FBSVfxSim::StopZone(int32 Id)
{
	for (FBSVfxZone& Z : Zones)
	{
		if (Z.Id == Id && (Z.Duration < 0.f || Z.Age < Z.Duration))
		{
			Z.Duration = Z.Age;
		}
	}
}

void FBSVfxSim::Repaint(const FBSVfxZoneKind& Old, const FBSVfxZoneKind& New)
{
	for (FBSVfxZone& Z : Zones)
	{
		// Même nombre de couches : la dette d'émission de chacune reste valable
		if (BSVfxMath::Same(Z.Kind.Color, Old.Color) && BSVfxMath::Same(Z.Kind.Hot, Old.Hot) && Z.Kind.Layers.Num() == New.Layers.Num())
		{
			Z.Kind = New;
		}
	}
}

void FBSVfxSim::SetAnchor(int32 Id, const FVector& At, const FLinearColor& Color)
{
	FVector Old;
	ClearAnchor(Id, Old);
	FBSVfxAnchor A;
	A.Id = Id;
	A.At = At;
	A.Color = Color;
	Anchors.Add(A);
}

bool FBSVfxSim::ClearAnchor(int32 Id, FVector& OutAt)
{
	for (int32 I = 0; I < Anchors.Num(); ++I)
	{
		if (Anchors[I].Id == Id)
		{
			OutAt = Anchors[I].At;
			Anchors.RemoveAt(I);
			return true;
		}
	}
	return false;
}

bool FBSVfxSim::HasAnchor(int32 Id) const
{
	for (const FBSVfxAnchor& A : Anchors)
	{
		if (A.Id == Id)
		{
			return true;
		}
	}
	return false;
}

void FBSVfxSim::SetAnchorLeft(int32 Id, float Left)
{
	for (FBSVfxAnchor& A : Anchors)
	{
		if (A.Id == Id)
		{
			A.Left = FMath::Clamp(Left, 0.f, 1.f);
		}
	}
}

void FBSVfxSim::FeedTrail(int32 Key, const FVector& At, float RadiusCm, float LifeS, float Energy, const FBSVfxRamp& Ramp, float BornS, float NearCm)
{
	FBSVfxTrail* Found = nullptr;
	for (FBSVfxTrail& T : Trails)
	{
		if (T.Key == Key)
		{
			Found = &T;
		}
	}
	if (Found == nullptr)
	{
		Found = &Trails.AddDefaulted_GetRef();
		Found->Key = Key;
	}
	Found->RadiusCm = RadiusCm;
	Found->Life = FMath::Max(LifeS, 0.02f);
	Found->Energy = Energy;
	Found->Ramp = Ramp;
	Found->NearCm = NearCm;
	Found->bFed = true;
	Found->Tier = Rank(EBSVfxTier::None, false);
	if (Found->Points.Num() > 0)
	{
		const double Gap = (At - Found->Points.Last().At).Size();
		if (Gap < 6.0)
		{
			return;
		}
		if (Gap > 600.0)
		{
			Found->Points.Reset(); // saut d'un point à l'autre (réapparition) : jamais un trait à travers l'arène
		}
	}
	// Haute cadence : le dernier point avance au lieu d'en ajouter un, sinon 24 points ne couvrent plus toute la vie
	const int32 Have = Found->Points.Num();
	if (Have >= 2 && Found->Points[Have - 2].Age < Found->Life / 22.f && (At - Found->Points[Have - 2].At).Size() < 60.0)
	{
		Found->Points[Have - 1].At = At;
		Found->Points[Have - 1].Age = BornS;
		return;
	}
	if (Found->Points.Num() >= 24)
	{
		Found->Points.RemoveAt(0);
	}
	FBSVfxTrail::FPoint P;
	P.At = At;
	P.Age = BornS;
	Found->Points.Add(P);
}

FVector FBSVfxWisp::Path(float T) const
{
	// Courbe à un point de contrôle : elle quitte le corps vers le haut, puis file droit sur l'arrivée
	const float K = FMath::Clamp(T, 0.f, 1.f);
	const FVector Top = From + Lift;
	return From * ((1.f - K) * (1.f - K)) + Top * (2.f * K * (1.f - K)) + To * (K * K);
}

void FBSVfxSim::Add(const FBSVfxWisp& W)
{
	FBSVfxWisp N = W;
	N.Tier = Rank(W.Tier, false);
	N.Age = -W.DelayS;
	N.Seed = ++Serial;
	BSVfxSimDetail::AddCapped(Wisps, N, 40);
}

void FBSVfxSim::AimWisps(const FVector& To)
{
	for (FBSVfxWisp& W : Wisps)
	{
		if (!W.bFree) { W.To = To; }
	}
}

void FBSVfxSim::Hold(const FBSVfxPips& P)
{
	Pips.Add(P);
}

void FBSVfxSim::Hold(const FBSVfxBlade& B)
{
	if (Held.Num() < Budget.Blades)
	{
		FBSVfxBlade N = B;
		N.bFoe = B.bFoe || bFoeStones || bSignal;
		N.Tier = Rank(B.Tier, false);
		Held.Add(N);
	}
}

void FBSVfxSim::Hold(const FBSVfxLight& L)
{
	FBSVfxLight N = L;
	N.Tier = Rank(L.Tier, false);
	HeldLights.Add(N);
}

void FBSVfxSim::Hold(const FBSVfxSpear& S)
{
	if (HeldSpears.Num() < Budget.Spears)
	{
		FBSVfxSpear N = S;
		N.bFoe = S.bFoe || bFoeStones || bSignal;
		N.Tier = Rank(S.Tier, false);
		N.Age = S.Age > 0.f ? S.Age : N.Sweep * N.Life; // sans âge donné : tout juste déployée
		N.Seed = S.Seed != 0 ? S.Seed : 901 + HeldSpears.Num(); // la même à chaque image : la matière ne scintille pas
		HeldSpears.Add(N);
	}
}

void FBSVfxSim::Hold(const FBSVfxTongue& T)
{
	if (HeldTongues.Num() < Budget.Tongues)
	{
		FBSVfxTongue N = T;
		N.bFoe = T.bFoe || bFoeStones || bSignal || T.Omen != 0;
		N.Tier = Rank(T.Tier, T.Omen != 0);
		HeldTongues.Add(N);
	}
}

// --- Avancée --------------------------------------------------------------------------------------------------------

void FBSVfxSim::SetFrozen(bool bOn)
{
	if (bOn && !bFrozen)
	{
		const auto Still = [](auto& Items)
		{
			for (auto& Item : Items) { Item.bStill = Item.Age > 1.f / 60.f + 0.001f; }
		};
		Still(Particles);
		Still(Tongues);
		Still(Blades);
		Still(Spears);
		Still(Lights);
		Still(Craters);
		Still(Clocks);
		Still(Wisps);
		for (FBSVfxSpike& S : Spikes) { S.bStill = S.Omen == 0 && S.Age > 1.f / 60.f + 0.001f; }
	}
	bFrozen = bOn;
}

void FBSVfxSim::Step(float Dt)
{
	using namespace BSVfxMath;
	HitShare.Step(Dt);
	QuietNow = FMath::Clamp(QuietNow + (bDangers ? Dt : -Dt) / 0.12f, 0.f, 1.f);
	for (int32 I = FoeBlows.Num() - 1; I >= 0; --I)
	{
		FoeBlows[I].Age += Dt;
		if (FoeBlows[I].Age > FBSVfxFoeBlow::LifeS) { FoeBlows.RemoveAt(I); }
	}
	for (int32 I = Particles.Num() - 1; I >= 0; --I)
	{
		FParticle& P = Particles[I];
		if (bFrozen && P.bStill)
		{
			continue;
		}
		P.Age += Dt;
		if (P.Age < 0.f)
		{
			continue;
		}
		if (P.Age >= P.Life)
		{
			Particles.RemoveAtSwap(I);
			continue;
		}
		if (P.Kind == EBSVfxPart::Shard)
		{
			const float Left = FMath::Clamp(P.Dash - (P.Age - Dt), 0.f, Dt);
			P.Pos += P.Vel * Left;
			continue;
		}
		P.Vel = P.Vel * FMath::Exp(-P.Damp * Dt);
		P.Vel.Z += P.Gravity * Dt;
		P.Pos += P.Vel * Dt;
		P.Spin += P.SpinRate * Dt;
		if (P.Kind == EBSVfxPart::Chunk && P.Pos.Z < P.Floor + P.Size * 0.4f && P.Vel.Z < 0.0)
		{
			// Un rebond court, puis le débris reste au sol jusqu'à la fin de sa vie
			P.Pos.Z = P.Floor + P.Size * 0.4f;
			const double Up = -P.Vel.Z * 0.28;
			P.Vel = FVector(P.Vel.X * 0.45, P.Vel.Y * 0.45, Up > 40.0 ? Up : 0.0);
			P.SpinRate *= 0.4f;
		}
	}
	BSVfxSimDetail::AgeAll(Tongues, Dt, bFrozen);
	BSVfxSimDetail::AgeAll(Blades, Dt, bFrozen);
	BSVfxSimDetail::AgeAll(Spears, Dt, bFrozen);
	BSVfxSimDetail::AgeAll(Lights, Dt, bFrozen);
	BSVfxSimDetail::AgeAll(Craters, Dt, bFrozen);
	BSVfxSimDetail::AgeAll(Clocks, Dt, bFrozen);
	for (int32 I = Wisps.Num() - 1; I >= 0; --I)
	{
		FBSVfxWisp& W = Wisps[I];
		if (bFrozen && W.bStill)
		{
			continue;
		}
		W.Age += Dt;
		if (W.Age < W.Life)
		{
			continue;
		}
		if (W.EndFlareM > 0.f)
		{
			FParticle P;
			P.Kind = EBSVfxPart::Flare;
			P.Pos = W.To;
			P.Life = 0.16f;
			P.Size = W.EndFlareM * CmPerM;
			P.Color = W.Ramp.Core;
			P.Alpha = 0.6f;
			P.Seed = W.Seed;
			AddParticle(P);
		}
		Wisps.RemoveAt(I);
	}
	for (int32 I = Spikes.Num() - 1; I >= 0; --I)
	{
		if (bFrozen && Spikes[I].bStill)
		{
			continue;
		}
		Spikes[I].Age += Dt;
		if (Spikes[I].Age >= Spikes[I].Rise + Spikes[I].Hold + Spikes[I].Fall)
		{
			Spikes.RemoveAt(I);
		}
	}
	for (FBSVfxAnchor& A : Anchors)
	{
		A.Age += Dt;
	}
	for (int32 I = Trails.Num() - 1; I >= 0; --I)
	{
		FBSVfxTrail& T = Trails[I];
		for (int32 K = T.Points.Num() - 1; K >= 0; --K)
		{
			T.Points[K].Age += Dt;
			if (T.Points[K].Age >= T.Life)
			{
				T.Points.RemoveAt(K);
			}
		}
		if (T.Points.Num() == 0 && !T.bFed)
		{
			Trails.RemoveAt(I);
			continue;
		}
		T.bFed = false;
	}
	for (int32 I = Waves.Num() - 1; I >= 0; --I)
	{
		FBSVfxWave& W = Waves[I];
		W.Age += Dt;
		if (W.Retired < 0.f && W.Age >= W.Dur)
		{
			W.Retired = 0.f;
		}
		else if (W.Retired >= 0.f)
		{
			W.Retired += Dt;
			if (W.Retired >= W.FadeOutS)
			{
				Waves.RemoveAt(I);
				continue;
			}
		}
		EmitWave(W, Dt);
	}
	for (int32 I = Zones.Num() - 1; I >= 0; --I)
	{
		FBSVfxZone& Z = Zones[I];
		Z.Age += Dt;
		if (Z.Duration >= 0.f && Z.Age >= Z.Duration + Z.Kind.DeathS)
		{
			Zones.RemoveAt(I);
			continue;
		}
		EmitZone(Z, Dt);
	}
}

float FBSVfxWave::Lane(float Deg) const
{
	constexpr int32 Lanes = 6;
	float Out = 0.f;
	for (int32 I = 0; I < Lanes; ++I)
	{
		const float Mid = 60.f * static_cast<float>(I) + 34.f * (BSVfxMath::Hash(I + Id * 13, 71) - 0.5f);
		const float Half = FMath::Lerp(13.f, 27.f, BSVfxMath::Hash(I + Id * 13, 72));
		const float Off = FMath::Abs(BSVfxMath::Wrap(Deg - Mid + 180.f, 360.f) - 180.f);
		Out = FMath::Max(Out, FMath::Lerp(0.7f, 1.2f, BSVfxMath::Hash(I + Id * 13, 73)) * (1.f - BSVfxMath::SmoothStep(Half * 0.55f, Half, Off)));
	}
	return Out;
}

void FBSVfxSim::EmitWave(FBSVfxWave& W, float Dt)
{
	using namespace BSVfxMath;
	const float K = W.Age / FMath::Max(W.Dur, 0.01f);
	if (K >= 0.97f || W.Retired >= 0.f)
	{
		return;
	}
	const float R = W.Radius();
	const float Speed = (W.R1 - W.R0) / FMath::Max(W.Dur, 0.01f);
	auto Front = [&](FVector& OutAt, FVector& OutDir)
	{
		const int32 Id = ++W.Emitted;
		// Deux chances de tomber sur un pan : la terre part surtout de là où les dalles se lèvent
		float A = 360.f * Hash(Id * 7 + W.Id, 11);
		if (W.Lane(A) < 0.3f) { A = 360.f * Hash(Id * 7 + W.Id, 21); }
		OutDir = Yaw(FVector(1, 0, 0), A);
		const float Low = FMath::Max(R - 0.2f * W.WidthCm, 0.f);
		OutAt = W.Center + OutDir * FMath::Lerp(Low, R + 0.45f * W.WidthCm, Hash(Id, 12)) + FVector(0, 0, 8);
	};
	const float Grow = FMath::Clamp(R / FMath::Max(W.R1, 1.f), 0.25f, 1.f); // la gerbe suit la longueur du front
	const bool bEmbers = W.Look.Debris == TEXT("embers");
	const bool bSmokeOnly = W.Look.Debris == TEXT("smoke");
	W.DebrisDebt += bSmokeOnly ? 0.f : W.DebrisPerS * Grow * W.Density * Dt;
	W.DustDebt += 3.2f * W.DustPerS * Grow * W.Density * Dt;
	W.SparkDebt += W.SparksPerS * Grow * W.Density * Dt;
	const float Floor = static_cast<float>(W.Center.Z);
	for (; W.DebrisDebt >= 1.f; W.DebrisDebt -= 1.f)
	{
		FVector At, D;
		Front(At, D);
		FParticle P;
		P.Kind = bEmbers ? EBSVfxPart::Ember : EBSVfxPart::Chunk;
		P.Pos = At;
		P.Vel = D * (Speed * 0.55f) + FVector(0, 0, FMath::Lerp(260.f, 560.f, Hash(W.Emitted, 13)));
		P.Life = FMath::Lerp(0.5f, 0.75f, Hash(W.Emitted, 14));
		P.Size = FMath::Lerp(6.f, 15.f, Hash(W.Emitted, 15)) * (bEmbers ? 0.6f : 1.3f);
		P.Gravity = bEmbers ? -500.f : -1900.f;
		P.Floor = Floor;
		P.Grow1 = bEmbers ? 0.2f : 1.f;
		P.Spin = 6.f * Hash(W.Emitted, 16);
		P.SpinRate = 24.f * (Hash(W.Emitted, 17) - 0.5f);
		P.Seed = ++Serial;
		P.Color = W.Look.DebrisColor;
		AddParticle(P);
	}
	for (; W.DustDebt >= 1.f; W.DustDebt -= 1.f)
	{
		// Un rouleau de poussière basse sur tout le tour : entre les dalles aussi, la bande frappe
		FVector At, D;
		Front(At, D);
		D = Yaw(FVector(1, 0, 0), 137.508f * static_cast<float>(W.Emitted) + 9.f * Hash(W.Emitted, 18));
		At = W.Center + D * static_cast<double>(R + 0.2f * W.WidthCm * (Hash(W.Emitted, 12) - 0.3f)) + FVector(0, 0, 8);
		FParticle P;
		P.Kind = EBSVfxPart::Dust;
		P.Pos = At + FVector(0, 0, 15);
		P.Vel = D * (Speed * 0.95f) + FVector(0, 0, FMath::Lerp(20.f, 110.f, Hash(W.Emitted, 13))); // chassée devant le front
		P.Life = FMath::Lerp(0.8f, 1.1f, Hash(W.Emitted, 14));
		P.Size = FMath::Lerp(70.f, 130.f, Hash(W.Emitted, 15));
		P.Damp = 0.7f;
		P.Gravity = 20.f;
		P.Grow0 = 0.7f;
		P.Grow1 = 1.7f;
		P.Alpha = 0.5f;
		P.Spin = 6.f * Hash(W.Emitted, 16);
		P.SpinRate = Hash(W.Emitted, 17) - 0.5f;
		P.Seed = ++Serial;
		P.Color = W.Look.Dust;
		AddParticle(P);
	}
	for (; W.SparkDebt >= 1.f; W.SparkDebt -= 1.f)
	{
		FVector At, D;
		Front(At, D);
		FParticle P;
		P.Kind = EBSVfxPart::Spark;
		P.Pos = At;
		P.Vel = D * (Speed * 0.6f) + FVector(0, 0, FMath::Lerp(300.f, 700.f, Hash(W.Emitted, 13)));
		P.Life = FMath::Lerp(0.25f, 0.4f, Hash(W.Emitted, 14));
		P.Size = 5.f;
		P.Damp = 2.f;
		P.Gravity = -1600.f;
		P.Grow1 = 0.3f;
		P.Seed = ++Serial;
		P.Color = W.Look.Flash;
		AddParticle(P);
	}
}

void FBSVfxSim::EmitZone(FBSVfxZone& Z, float Dt)
{
	using namespace BSVfxMath;
	const FBSVfxTierScope Same(*this, Z.Tier); // ses flammes et ses braises gardent son étage
	const bool bBurst = Z.Kick >= 1.f;
	Z.Kick = FMath::Max(Z.Kick - Dt / 0.2f, 0.f);
	const bool bLane = Z.B > 0.f;
	if (Z.Duration >= 0.f && Z.Age > Z.Duration)
	{
		return; // plus rien ne naît : les flammes en vie finissent leur course
	}
	const float Flow = Z.FlowS > 0.f ? FMath::Clamp(Z.Age / Z.FlowS, 0.02f, 1.f) : 1.f;
	const float Presence = FMath::Max(FBSVfxZone::Envelope(Z.Age, -1.f, Z.Kind.BirthS, 0.f), Z.FlowS > 0.f ? 1.f : 0.f);
	const FVector Side(-Z.Dir.Y, Z.Dir.X, 0.0);
	auto Spot = [&](int32 Id, const FBSVfxZoneLayer& L)
	{
		if (bLane)
		{
			return Z.At + Z.Dir * (Z.A * Flow * Hash(Id, 21)) + Side * (Z.B * 0.5f * (Hash(Id, 22) * 2.f - 1.f) * L.Ring1);
		}
		// Des flammes tiennent toujours le bord : la zone qui blesse ne paraît pas plus petite que son alerte
		const bool bEdge = L.Mode == TEXT("flame") && Hash(Id, 27) < 0.65f;
		const float R = Z.A * (bEdge ? FMath::Lerp(0.85f, 0.98f, Hash(Id, 21)) : FMath::Lerp(L.Ring0, L.Ring1, FMath::Sqrt(Hash(Id, 21))));
		return Z.At + Yaw(FVector(1, 0, 0), 360.f * Hash(Id, 22)) * R;
	};
	for (int32 I = 0; I < Z.Kind.Layers.Num(); ++I)
	{
		const FBSVfxZoneLayer& L = Z.Kind.Layers[I];
		// Couloirs : la densité suit la surface sans le plafond pensé pour un disque
		const float Want = bLane ? L.PerM2 * Z.AreaM2() : static_cast<float>(L.Amount(Z.AreaM2()));
		const bool bFlame = L.Mode == TEXT("flame");
		const float Keep = bFlame ? 1.f : Z.Density;
		int32 Count = 0;
		if (L.bOnBurst)
		{
			Count = bBurst ? FMath::RoundToInt(Want * Keep) : 0;
		}
		else
		{
			Z.Debt[I] += Want * Flow * Presence * Keep * Z.Intensity * Dt / FMath::Max((L.Life0 + L.Life1) * 0.5f, 0.05f);
			Count = FMath::FloorToInt(Z.Debt[I]);
			Z.Debt[I] -= static_cast<float>(Count);
		}
		for (int32 N = 0; N < Count; ++N)
		{
			const int32 Id = ++Serial;
			const FVector At = Spot(Id, L);
			const float Life = FMath::Lerp(L.Life0, L.Life1, Hash(Id, 23));
			const float Size = FMath::Lerp(L.Size0, L.Size1, Hash(Id, 24));
			if (bFlame)
			{
				FBSVfxTongue T;
				T.Base = At;
				T.HeightCm = Size * L.Tall * CmPerM * FMath::Lerp(0.75f, 1.15f, Hash(Id, 25)) * 0.7f;
				T.RadiusCm = Size * 26.f;
				T.Lean = Yaw(FVector(1, 0, 0), 360.f * Hash(Id, 26)) * 0.18f;
				T.Life = Life;
				T.Energy = L.Energy * 1.6f * L.Alpha;
				T.Ramp.Core = L.Hot;
				T.Ramp.Body = Z.Kind.Color;
				T.Ramp.Deep = L.Edge;
				Add(T);
				if (Id % 2 == 0 && !bLane)
				{
					// Nappe basse sous les langues : un feu qui tient la surface, pas des gouttes posées
					FBSVfxTongue Bed = T;
					Bed.Base = At + (Z.At - At) * 0.22;
					Bed.HeightCm = T.HeightCm * 0.45f;
					Bed.RadiusCm = FMath::Clamp(Z.A * 0.24f, 35.f, 75.f);
					Bed.Life = Life * 1.35f;
					Bed.Energy = T.Energy * 0.55f;
					Add(Bed);
				}
				continue;
			}
			if (L.Mode == TEXT("arc"))
			{
				// Arc électrique : un trait brisé debout, jamais une racine au sol
				FBSVfxSpear S;
				S.From = At + FVector(0, 0, 10);
				S.Dir = (FVector(0, 0, 1) + Yaw(FVector(1, 0, 0), 360.f * Hash(Id, 26)) * 0.5f).GetSafeNormal();
				S.LengthCm = Size * 160.f;
				S.WidthCm = 7.f;
				S.Life = Life;
				S.Sweep = 0.12f;
				S.Energy = L.Energy * 2.f;
				S.Ramp.Core = L.Hot;
				S.Ramp.Body = Z.Kind.Color;
				S.Ramp.Deep = Z.Kind.Color;
				Add(S);
				continue;
			}
			FParticle P;
			const bool bSmoke = L.Mode == TEXT("smoke");
			P.Kind = bSmoke ? EBSVfxPart::Dust : EBSVfxPart::Ember;
			P.Pos = At + FVector(0, 0, FMath::Max(L.Up * CmPerM, 5.f));
			const float Tilt = FMath::DegreesToRadians(L.SpreadDeg * Hash(Id, 27));
			P.Vel = (FVector(0, 0, 1) * FMath::Cos(Tilt) + Yaw(FVector(1, 0, 0), 360.f * Hash(Id, 26)) * FMath::Sin(Tilt))
				* (FMath::Lerp(L.Speed0, L.Speed1, Hash(Id, 28)) * CmPerM);
			P.Life = Life;
			P.Size = Size * CmPerM * (bSmoke ? 0.8f : 1.f);
			P.Gravity = L.Gravity * CmPerM;
			P.Damp = L.Damp;
			P.Grow0 = L.Grow0;
			P.Grow1 = bSmoke ? L.Grow1 : 0.3f;
			P.Alpha = bSmoke ? L.Alpha * 0.6f : 1.f;
			P.Spin = 6.f * Hash(Id, 29);
			P.SpinRate = Hash(Id, 30) - 0.5f;
			P.Seed = Id;
			P.Color = bSmoke ? L.Edge : L.Hot;
			P.bAmbient = true;
			AddParticle(P);
		}
	}
}

namespace BSVfxSightDetail
{
	/** Hauteur de la ligne œil-point au-dessus du pied de la pierre ; négatif si elle ne passe pas par elle. */
	float Over(const FVector& Eye, const FVector& Point, const FBSVfxSpike& Stone)
	{
		const FVector Way(Point.X - Eye.X, Point.Y - Eye.Y, 0.0);
		const FVector Mid = Stone.Base + Stone.Dir * static_cast<double>(Stone.HeightCm * 0.5f);
		const FVector To(Mid.X - Eye.X, Mid.Y - Eye.Y, 0.0);
		const double Far = Way.Size();
		const double K = Far > 1.0 ? (To.X * Way.X + To.Y * Way.Y) / (Far * Far) : -1.0;
		if (K <= 0.0 || K >= 1.0 || (To - Way * K).Size() > static_cast<double>(Stone.WidthCm) * 0.6)
		{
			return -1.f;
		}
		return static_cast<float>(FMath::Max(Eye.Z + (Point.Z - Eye.Z) * K - Stone.Base.Z, 0.0));
	}
}

float FBSVfxSight::LowestOver(const FBSVfxSpike& Stone) const
{
	float Low = -1.f;
	for (const FVector& Point : Points)
	{
		const float Pass = BSVfxSightDetail::Over(Eye, Point, Stone);
		if (Pass >= 0.f && (Low < 0.f || Pass < Low)) { Low = Pass; }
	}
	return Low;
}

bool FBSVfxSight::Hides(const FBSVfxSpike& Stone, const FVector& Point) const
{
	const float Pass = BSVfxSightDetail::Over(Eye, Point, Stone);
	return Pass >= 0.f && Pass < Stone.HeightCm * static_cast<float>(FMath::Abs(Stone.Dir.Z));
}

bool FBSVfxSight::Veils(const FVector& A, const FVector& B, float WidthCm) const
{
	constexpr int32 Steps = 12;
	constexpr double BodyCm = 45.0;
	const double Near = static_cast<double>(WidthCm) * 0.5 + BodyCm;
	for (const FVector& Point : Points)
	{
		const FVector Way = Point - Eye;
		const double Far = FMath::Max(Way.SizeSquared(), 1.0);
		for (int32 I = 0; I <= Steps; ++I)
		{
			const FVector To = A + (B - A) * (static_cast<double>(I) / Steps) - Eye;
			const double K = FVector::DotProduct(To, Way) / Far;
			if (K > 0.0 && K < 1.0 && (To - Way * K).SizeSquared() < Near * Near) { return true; }
		}
	}
	return false;
}

void FBSVfxSight::Clear(FBSVfxSpike& Stone) const
{
	constexpr float LowWallCm = 140.f, SlackCm = 12.f, StubCm = 45.f;
	const float Pass = LowestOver(Stone);
	if (Pass >= 0.f && Pass < Stone.HeightCm)
	{
		Stone.HeightCm = FMath::Clamp(Pass - SlackCm, StubCm, LowWallCm);
	}
}

void FBSVfxSim::RankLights(TArray<FBSVfxLight>& Lamps)
{
	const auto Rank = [](const FBSVfxLight& L) { return L.Tier == EBSVfxTier::None ? EBSVfxTier::Strike : L.Tier; };
	Lamps.Sort([Rank](const FBSVfxLight& A, const FBSVfxLight& B) { return Rank(A) != Rank(B) ? Rank(A) < Rank(B) : A.Now() > B.Now(); });
}

void FBSVfxSim::ZoneLights(TArray<FBSVfxLight>& Out) const
{
	for (const FBSVfxZone& Z : Zones)
	{
		const float On = FBSVfxZone::Envelope(Z.Age, Z.Duration, Z.Kind.BirthS, Z.Kind.DeathS);
		if (On <= 0.01f || Z.Kind.LightEnergy <= 0.f)
		{
			continue;
		}
		FBSVfxLight L;
		const bool bLane = Z.B > 0.f;
		const float Flow = Z.FlowS > 0.f ? FMath::Clamp(Z.Age / Z.FlowS, 0.f, 1.f) : 1.f;
		L.At = Z.At + (bLane ? Z.Dir * (Z.A * 0.5f * Flow) : FVector::ZeroVector) + FVector(0, 0, Z.Kind.LightHeightM * 100.f);
		L.Color = Z.Kind.Color;
		L.Energy = Z.Kind.LightEnergy * On * Z.Intensity
			* (1.f + Z.Kind.Flicker * FBSVfxZone::FlickerAt(Z.Age * Z.Kind.FlickerHz) + 1.5f * Z.Kick);
		L.RangeCm = (bLane ? Z.A * 0.75f : Z.A) * Z.Kind.LightRangeMult;
		L.Energy *= Quiet(Z.Tier, Z.At);
		L.Tier = Z.Tier;
		L.Life = 1.f;
		Out.Add(L);
	}
	for (const FBSVfxLight& Steady : HeldLights)
	{
		FBSVfxLight L = Steady;
		L.Age = L.Rise = 0.f; // pleine énergie : c'est l'appelant qui la dose à chaque image
		L.Life = 1.f;
		L.Energy *= Quiet(L.Tier, L.At);
		Out.Add(L);
	}
}

void FBSVfxSim::Clear()
{
	Particles.Reset();
	Tongues.Reset();
	Blades.Reset();
	Held.Reset();
	HeldSpears.Reset();
	HeldLights.Reset();
	HeldTongues.Reset();
	Spears.Reset();
	Spikes.Reset();
	Lights.Reset();
	Craters.Reset();
	Waves.Reset();
	Zones.Reset();
	Trails.Reset();
	Anchors.Reset();
	Clocks.Reset();
	Wisps.Reset();
	Pips.Reset();
	FoeBlows.Reset();
	HitShare.Reset();
}

bool FBSVfxSim::IsEmpty() const
{
	return Particles.Num() == 0 && Tongues.Num() == 0 && Blades.Num() == 0 && Held.Num() == 0 && HeldSpears.Num() == 0 && HeldTongues.Num() == 0 && Spears.Num() == 0 && Spikes.Num() == 0
		&& Waves.Num() == 0 && Trails.Num() == 0 && Anchors.Num() == 0 && Clocks.Num() == 0 && Wisps.Num() == 0;
}

int32 FBSVfxSim::Count(EBSVfxPart Kind) const
{
	int32 N = 0;
	for (const FParticle& P : Particles)
	{
		N += P.Kind == Kind ? 1 : 0;
	}
	return N;
}

// --- Maillages ------------------------------------------------------------------------------------------------------

void FBSVfxSim::Build(const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust, FBSVfxMesh& Solid, FBSVfxMesh* Marks) const
{
	using namespace BSVfxSimDetail;
	Glow.Reset();
	Dust.Reset();
	Solid.Reset();
	if (Marks)
	{
		Marks->Reset();
	}
	LastEye = Camera;
	bLastEye = true;
	BuildParticles(Camera, Glow, Dust, Solid);
	// L'ambiance baisse près d'un danger : même forme, moins de lumière
	const auto Calmed = [this](auto Piece, const FVector& At) { Piece.Energy *= Quiet(Piece.Tier, At); return Piece; };
	for (const FBSVfxTongue& T : Tongues) { BuildTongue(Calmed(T, T.Base), Camera, Glow); }
	for (const FBSVfxBlade& B : Blades) { BuildBlade(Calmed(B, B.Center + B.Dir * static_cast<double>(B.R1 * 0.7f)), false, Camera, Glow); }
	for (const FBSVfxBlade& B : Held) { BuildBlade(Calmed(B, B.Center), true, Camera, Glow); }
	for (const FBSVfxTongue& T : HeldTongues) { BuildTongue(Calmed(T, T.Base), Camera, Glow); }
	for (const FBSVfxSpear& S : Spears) { BuildSpear(Calmed(S, S.From + S.Dir * static_cast<double>(S.LengthCm * 0.5f)), Camera, Glow); }
	for (const FBSVfxSpear& S : HeldSpears) { BuildSpear(Calmed(S, S.From + S.Dir * static_cast<double>(S.LengthCm * 0.5f)), Camera, Glow); }
	for (const FBSVfxSpike& S : Spikes) { BuildSpike(Calmed(S, S.Base), Glow, Solid); }
	for (const FBSVfxWave& W : Waves) { BuildWave(W, Glow, Solid); }
	for (const FBSVfxTrail& T : Trails) { BuildTrail(Calmed(T, T.Points.Num() > 0 ? T.Points.Last().At : FVector::ZeroVector), Camera, Glow); }
	for (const FBSVfxZone& Z : Zones) { BuildMelt(Z, Glow, Solid); }
	for (const FBSVfxWisp& W : Wisps) { BuildWisp(Calmed(W, W.From), Camera, Glow); }
	for (const FBSVfxPips& P : Pips) { BuildPips(P, Camera, Marks ? *Marks : Glow); }
	for (const FBSVfxAnchor& A : Anchors)
	{
		// Un cadran de sept éclats, tourné vers l'œil : jamais l'un devant l'autre, le compte se lit sous tous les angles
		const FVector Heart = A.At + FVector(0, 0, 100);
		const FVector Seen = Flat(Heart - Camera);
		const FVector Across(-Seen.Y, Seen.X, 0.0);
		const float Near = FMath::Clamp(static_cast<float>((Heart - Camera).Size()) / 300.f, 0.35f, 1.f); // tout près de l'œil, il garde sa taille à l'écran
		for (int32 I = 0; I < 7; ++I)
		{
			const float Turn = FMath::DegreesToRadians(360.f * (static_cast<float>(I) + 0.5f) / 7.f); // dans le sens de l'horloge, depuis le haut
			const FVector Out = Across * static_cast<double>(FMath::Sin(Turn)) + FVector(0, 0, static_cast<double>(FMath::Cos(Turn)));
			const FVector Tangent = Across * static_cast<double>(FMath::Cos(Turn)) - FVector(0, 0, static_cast<double>(FMath::Sin(Turn)));
			// Un septième du temps par éclat : il rapetisse et pâlit, puis reste en veille pour que le compte se lise
			const float Live = FMath::Clamp(A.Left * 7.f - static_cast<float>(I), 0.f, 1.f);
			const float Beat = A.Left < 0.4f && Live > 0.f ? 0.7f + 0.3f * FMath::Sin(A.Age * 17.f) : 1.f; // derniers instants, sous 3 battements par seconde
			const float Size = FMath::Lerp(0.55f, 1.f, FMath::Sqrt(Live));
			// Chacun un peu en avant ou en arrière : des éclats suspendus, pas une image collée
			const FVector At = Heart + Out * static_cast<double>(52.f * Near) + Seen * static_cast<double>((I % 3 - 1) * 14.f * Near);
			const FVector Up = Out * static_cast<double>(24.f * Size * Near);
			const FVector Side = Tangent * static_cast<double>(10.f * Size * Near);
			const float Born = FMath::Clamp(A.Age / 0.15f, 0.f, 1.f);
			const FLinearColor Lit = BSVfxMath::WithAlpha(Mix(A.Color, FLinearColor(1.f, 1.f, 1.f), 0.5f * Live), Alpha(FMath::Lerp(0.3f, 3.2f, Live) * Beat, Born));
			const FLinearColor Dim = BSVfxMath::WithAlpha(A.Color, Alpha(FMath::Lerp(0.18f, 1.6f, Live) * Beat, Born));
			// Une face claire, une face sombre : un éclat de verre, pas un losange plat
			Glow.Tri(At - Up, At + Side, At + Up, Lit, Lit, Lit, Sharp, Sharp, Sharp);
			Glow.Tri(At - Up, At + Up, At - Side, Dim, Dim, Dim, Sharp, Sharp, Sharp);
		}
	}
	for (const FBSVfxClock& C : Clocks)
	{
		const FVector View = Flat(C.At - Camera);
		const FVector Right(-View.Y, View.X, 0.0);
		const float Pop = FMath::Clamp(C.Age / 0.08f, 0.f, 1.f) * FMath::Clamp((C.Life - C.Age) / 0.12f, 0.f, 1.f);
		const float T = C.Age / C.Life;
		for (int32 K = 0; K < 2; ++K)
		{
			const float A = 1.9f * static_cast<float>(K) + 2.f * PI * T * (K == 0 ? 1.f : 0.25f);
			const FVector D = Right * FMath::Sin(A) + FVector(0, 0, 1) * FMath::Cos(A);
			const FVector P = Right * FMath::Cos(A) - FVector(0, 0, 1) * FMath::Sin(A);
			const float Len = (K == 0 ? 42.f : 28.f) * Pop;
			const FLinearColor Ca = BSVfxMath::WithAlpha(C.Color, Alpha(3.4f, 1.f));
			Glow.Quad(C.At - P * 2.4, C.At + P * 2.4, C.At + D * Len + P * 0.6, C.At + D * Len - P * 0.6, Ca, Ca, Ca, Ca, Sharp, Sharp, Sharp, Sharp);
		}
	}
}

void FBSVfxSim::BuildParticles(const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust, FBSVfxMesh& Solid) const
{
	using namespace BSVfxSimDetail;
	struct FPuff { double Dist; int32 Index; };
	TArray<FPuff> Puffs;
	// Un danger est annoncé près du héros : éclairs et poussière de ses coups s'effacent en partie, la zone et les corps passent devant
	const float Calm = 1.f - 0.4f * BladeCalm;
	for (int32 Index = 0; Index < Particles.Num(); ++Index)
	{
		const FParticle& P = Particles[Index];
		if (P.Age < 0.f)
		{
			continue;
		}
		const float T = P.Age / P.Life;
		const float Size = P.Size * FMath::Lerp(P.Grow0, P.Grow1, P.Kind == EBSVfxPart::Dust ? FMath::Sqrt(T) : T);
		const FVector View = (P.Pos - Camera).GetSafeNormal();
		if (P.Kind == EBSVfxPart::Dust)
		{
			FPuff Puff;
			Puff.Dist = (P.Pos - Camera).SizeSquared();
			Puff.Index = Index;
			Puffs.Add(Puff);
			continue;
		}
		if (P.Kind == EBSVfxPart::Chunk)
		{
			// Débris : bloc 1 × 0,55 × 0,8 qui culbute et rentre dans le sol en fin de vie
			const float S = Size * FMath::Clamp((1.f - T) / 0.2f, 0.f, 1.f) * 0.5f;
			const FVector Axis = FVector(Hash(P.Seed, 40) - 0.5f, Hash(P.Seed, 41) - 0.5f, Hash(P.Seed, 42) - 0.5f).GetSafeNormal();
			FVector U, V;
			Basis(Axis, U, V);
			const float C = FMath::Cos(P.Spin);
			const float Sn = FMath::Sin(P.Spin);
			const FVector X = U * C + V * Sn;
			const FVector Y = V * C - U * Sn;
			const float Tone = FMath::Lerp(0.75f, 1.2f, Hash(P.Seed, 43));
			const FLinearColor Col(P.Color.R * Tone, P.Color.G * Tone, P.Color.B * Tone, 1.f);
			Block(Solid, P.Pos - Axis * (S * 0.8f), X * S, Y * (S * 0.55f), Axis * (S * FMath::Lerp(1.2f, 2.3f, Hash(P.Seed, 45))), FMath::Lerp(0.55f, 0.95f, Hash(P.Seed, 44)), Col, Col, P.Seed, P.bFar);
			continue;
		}
		const float Left = P.bLoud ? 1.f : FBSVfxFoeBlow::Left(FoeBlows, P.Pos) * Quiet(P.Tier, P.Pos);
		if (P.Kind == EBSVfxPart::Flare)
		{
			// Éclat en étoile irrégulière : jamais un disque
			const FVector Right = FVector::CrossProduct(FVector(0, 0, 1), View).GetSafeNormal();
			const FVector Up = FVector::CrossProduct(View, Right);
			const float A = Alpha(Budget.EnergyRef * P.Alpha * (P.bLoud ? 1.f : Calm) * Left, FMath::Square(1.f - T));
			const FLinearColor Core = BSVfxMath::WithAlpha(Mix(P.Color, FLinearColor(1.f, 1.f, 1.f), 0.3f * Left), A);
			const FLinearColor Edge = BSVfxMath::WithAlpha(P.Color, 0.f);
			for (int32 R = 0; R < 9; ++R)
			{
				const float Angle = P.Spin + 2.f * PI * (static_cast<float>(R) + 0.5f * Hash(P.Seed, 50 + R)) / 9.f;
				const float Long = Size * 0.5f * FMath::Lerp(0.35f, 1.f, Hash(P.Seed, 60 + R));
				const FVector D = Right * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
				const FVector Side = Up * FMath::Cos(Angle) - Right * FMath::Sin(Angle);
				const float Half = Size * 0.055f * (1.f - T * 0.7f);
				Glow.Tri(P.Pos - Side * Half, P.Pos + Side * Half, P.Pos + D * Long, Core, Core, Edge, Sharp, Sharp, Sharp);
			}
			continue;
		}
		if (P.Kind == EBSVfxPart::Shard)
		{
			const float S = Size * FMath::Clamp((P.Life - P.Age) / 0.12f, 0.f, 1.f);
			const FVector D = FVector(FMath::Cos(P.Spin), FMath::Sin(P.Spin), Hash(P.Seed, 45) * 2.f - 1.f).GetSafeNormal();
			const FVector Side = FVector::CrossProduct(D, View).GetSafeNormal();
			// L'arrêt net se lit : éclat vif pendant l'élan, puis tenu plus bas
			const FLinearColor Bright = BSVfxMath::WithAlpha(Mix(P.Color, FLinearColor(1.f, 1.f, 1.f), 0.35f), Alpha((P.Age < P.Dash ? 3.4f : 2.f) * Left, 1.f));
			const FLinearColor Dim = BSVfxMath::WithAlpha(P.Color, Alpha(1.6f, 1.f));
			Glow.Tri(P.Pos - D * (S * 0.9f), P.Pos + Side * (S * 0.3f), P.Pos + D * (S * 0.9f), Dim, Bright, Dim, Sharp, Sharp, Sharp);
			Glow.Tri(P.Pos - D * (S * 0.9f), P.Pos + D * (S * 0.9f), P.Pos - Side * (S * 0.3f), Dim, Dim, Dim, Sharp, Sharp, Sharp);
			continue;
		}
		// Étincelle (trait) ou braise (losange court qui scintille)
		const float Speed = static_cast<float>(P.Vel.Size());
		const FVector Along = Speed > 1.f ? P.Vel / Speed : FVector(0, 0, 1);
		const FVector Side = FVector::CrossProduct(Along, View).GetSafeNormal() * Size;
		const float Fade = 1.f - T * T;
		if (P.Kind == EBSVfxPart::Spark)
		{
			const FLinearColor Head = BSVfxMath::WithAlpha(Mix(P.Color, FLinearColor(1.f, 1.f, 1.f), FMath::Clamp(0.5f * FMath::Min(P.Alpha, 1.f) * Left - T, 0.f, 1.f)), Alpha(Budget.EnergyRef * P.Alpha * Left, Fade));
			Glow.Tri(P.Pos - Side, P.Pos + Side, P.Pos - Along * FMath::Clamp(Speed * 0.05f, 10.f, 80.f), Head, Head, BSVfxMath::WithAlpha(P.Color, 0.f), Sharp, Sharp, Sharp);
			continue;
		}
		const float Twinkle = 0.75f + 0.25f * FMath::Sin(P.Age * 23.f + P.Spin);
		const FLinearColor C = BSVfxMath::WithAlpha(P.Color, Alpha(3.f * P.Alpha * Left, Fade * Twinkle));
		const FVector Long = Along * FMath::Clamp(Size * 1.2f + Speed * 0.012f, 2.f, 26.f);
		Glow.Quad(P.Pos - Long, P.Pos + Side * 0.6, P.Pos + Long, P.Pos - Side * 0.6, BSVfxMath::WithAlpha(P.Color, 0.f), C, C, C, Sharp, Sharp, Sharp, Sharp);
	}
	Puffs.Sort([](const FPuff& A, const FPuff& B) { return A.Dist > B.Dist; });
	for (const FPuff& Puff : Puffs)
	{
		const FParticle& P = Particles[Puff.Index];
		const float T = P.Age / P.Life;
		const float Size = P.Size * FMath::Lerp(P.Grow0, P.Grow1, FMath::Sqrt(T)) * 0.5f;
		const FVector View = (P.Pos - Camera).GetSafeNormal();
		const FVector Right0 = FVector::CrossProduct(FVector(0, 0, 1), View).GetSafeNormal();
		const FVector Up0 = FVector::CrossProduct(View, Right0);
		const float C = FMath::Cos(P.Spin);
		const float S = FMath::Sin(P.Spin);
		const FVector Right = (Right0 * C + Up0 * S) * Size;
		const FVector Up = (Up0 * C - Right0 * S) * Size;
		// Une bouffée collée à la caméra s'efface : jamais un écran bouché
		const float Near = SmoothStep(80.f, 260.f, FMath::Sqrt(static_cast<float>(Puff.Dist)));
		const FLinearColor Col = BSVfxMath::WithAlpha(P.Color, P.Alpha * FMath::Clamp(T / 0.12f, 0.f, 1.f) * (1.f - T) * Near * (P.bLoud ? 1.f : Calm * Quiet(P.Tier, P.Pos)));
		const float V = 10.f * static_cast<float>(1 + P.Seed % 8);
		Dust.Quad(P.Pos - Right - Up, P.Pos + Right - Up, P.Pos + Right + Up, P.Pos - Right + Up, Col, Col, Col, Col,
			FVector2D(0.0, V), FVector2D(1.0, V), FVector2D(1.0, V + 1.f), FVector2D(0.0, V + 1.f));
	}
}

void FBSVfxSim::BuildTongue(const FBSVfxTongue& T, const FVector& Camera, FBSVfxMesh& Glow) const
{
	using namespace BSVfxSimDetail;
	const float L = Phase(T.Age, T.Life);
	if (L < 0.f)
	{
		return;
	}
	const FVector View = Flat(T.Base - Camera);
	const FVector Right(-View.Y, View.X, 0.0);
	// Jaillit en un quart de vie, dépasse un peu, puis s'étire et se détache du sol
	const float Rise = 1.f - FMath::Pow(1.f - FMath::Clamp(L / 0.28f, 0.f, 1.f), 3.f);
	const float H = T.HeightCm * Rise * (1.f + 0.15f * L);
	// Les flammes du héros baissent près d'un danger annoncé, et plus encore là où un ennemi vient de frapper
	const float Room = T.bFoe ? 1.f : (1.f - 0.35f * BladeCalm) * FBSVfxFoeBlow::Left(FoeBlows, T.Base);
	// Dix cœurs clairs superposés font du blanc : serrés, ils gardent la couleur du feu
	const float Dye = 1.f - Room;
	const FLinearColor Heart = Mix(T.Ramp.Core, Mix(T.Ramp.Body, T.Ramp.Deep, 0.25f), FMath::Min(Dye * 1.6f, 1.f));
	const FLinearColor Flesh = Mix(T.Ramp.Body, T.Ramp.Deep, 0.45f * Dye);
	const float Fade = (1.f - SmoothStep(0.55f, 1.f, L)) * Room;
	constexpr int32 Rows = 8;
	FVector Mid[Rows + 1];
	FVector Half[Rows + 1];
	FLinearColor Core[Rows + 1];
	FLinearColor Edge[Rows + 1];
	for (int32 R = 0; R <= Rows; ++R)
	{
		const float V = static_cast<float>(R) / Rows;
		// Balancement qui monte dans la flamme ; deux ondes, sinon toutes les langues dansent ensemble
		const float Sway = (FMath::Sin(T.Age * 11.f - V * 5.f + static_cast<float>(T.Seed)) + 0.5f * FMath::Sin(T.Age * 19.f - V * 9.f + 1.7f * static_cast<float>(T.Seed))) * V * V;
		Mid[R] = T.Base + FVector(0, 0, H * V) + T.Lean * (H * V * V) + Right * (Sway * T.RadiusCm * 0.55f);
		const float W = T.RadiusCm * (V < 0.22f ? FMath::Lerp(0.55f, 1.f, V / 0.22f) : FMath::Pow(1.f - (V - 0.22f) / 0.78f, 0.8f));
		Half[R] = Right * W;
		const float Detach = SmoothStep((L - 0.45f) * 1.4f - 0.25f, (L - 0.45f) * 1.4f + 0.05f, V);
		const float A = Fade * Detach * (1.f - V * V * 0.55f);
		Core[R] = BSVfxMath::WithAlpha(V < 0.45f ? Mix(Heart, Flesh, V / 0.45f) : Mix(Flesh, T.Ramp.Deep, (V - 0.45f) / 0.55f),
			Alpha(T.Energy * FMath::Lerp(1.5f, 0.8f, V), A));
		Edge[R] = BSVfxMath::WithAlpha(T.Ramp.Deep, Alpha(T.Energy * 0.35f, A));
	}
	for (int32 R = 0; R < Rows; ++R)
	{
		const float V0 = static_cast<float>(R) / Rows;
		const float V1 = static_cast<float>(R + 1) / Rows;
		for (int32 S = -1; S <= 1; S += 2)
		{
			const float Sf = static_cast<float>(S);
			Glow.Quad(Mid[R], Mid[R] + Half[R] * Sf, Mid[R + 1] + Half[R + 1] * Sf, Mid[R + 1], Core[R], Edge[R], Edge[R + 1], Core[R + 1],
				Tag(0.f, V0, T.Seed), Tag(Sf, V0, T.Seed), Tag(Sf, V1, T.Seed), Tag(0.f, V1, T.Seed));
		}
	}
}

void FBSVfxSim::BuildBlade(const FBSVfxBlade& B, bool bHeld, const FVector& Camera, FBSVfxMesh& Glow) const
{
	using namespace BSVfxSimDetail;
	const float L = bHeld ? 0.f : Phase(B.Age, B.Life);
	if (L < 0.f)
	{
		return;
	}
	FVector F = B.Dir.IsNearlyZero() ? FVector(1, 0, 0) : B.Dir.GetSafeNormal();
	const FVector Ref = FMath::Abs(F.Z) > 0.95 ? FVector(1, 0, 0) : FVector(0, 0, 1);
	const FVector Lat0 = FVector::CrossProduct(Ref, F).GetSafeNormal();
	const FVector Up0 = FVector::CrossProduct(F, Lat0);
	const float Tilt = FMath::DegreesToRadians(B.TiltDeg);
	const FVector Lat = Lat0 * FMath::Cos(Tilt) + Up0 * FMath::Sin(Tilt);
	const FVector Nor = FVector::CrossProduct(F, Lat);
	const float Out = 1.f - FMath::Pow(1.f - L, 3.f);
	const float Radius = FMath::Lerp(B.R0, B.R1, Out);
	const float Go = B.TravelCm * (1.f - FMath::Pow(1.f - FMath::Clamp(B.Age / FMath::Max(B.TravelS, 0.01f), 0.f, 1.f), 2.f));
	const FVector Center = B.Center + F * (bHeld ? 0.f : Go);
	// Le front s'affine en grandissant ; une lame garde son corps
	const float Slim = B.R1 > B.R0 * 1.5f ? FMath::Lerp(1.f, 0.6f, L) : 1.f;
	// Danger annoncé tout près : passé le tranchant, la lame maigrit et pâlit pour laisser voir le sol
	const float Yield = bHeld || B.bFoe ? 0.f : BladeCalm * SmoothStep(0.12f, 0.4f, L);
	constexpr int32 MaxN = 48;
	const int32 N = FMath::Clamp(FMath::CeilToInt(B.HalfDeg / 3.5f), 16, MaxN); // un grand arc garde sa courbe
	FVector P[MaxN + 1][4];
	FLinearColor C[MaxN + 1][4];
	for (int32 I = 0; I <= N; ++I)
	{
		const float T = static_cast<float>(I) / N;
		const float S = B.Side >= 0.f ? 1.f : -1.f;
		const float A = FMath::DegreesToRadians(FMath::Lerp(-B.HalfDeg, B.HalfDeg, T)) * S;
		const FVector D = F * FMath::Cos(A) + Lat * FMath::Sin(A);
		const float Taper = FMath::Pow(FMath::Max(FMath::Sin(PI * T), 0.f), 0.6f);
		const float W = FMath::Min(B.WidthCm * Slim * Taper * (1.f - 0.45f * Yield), Radius * 0.85f);
		const float H = B.ThickCm * 0.5f * Slim * Taper;
		P[I][0] = Center + D * Radius;
		P[I][1] = Center + D * (Radius - W * 0.35f) + Nor * H;
		P[I][2] = Center + D * (Radius - W);
		P[I][3] = Center + D * (Radius - W * 0.35f) - Nor * H;
		float Show = 1.f;
		if (!bHeld)
		{
			if (B.Side == 0.f)
			{
				Show = 1.f - L * L;
			}
			else
			{
				const float Head = FMath::Clamp(L / FMath::Max(B.Sweep, 0.01f), 0.f, 1.f) * 1.1f;
				const float Behind = 1.f - SmoothStep(Head - 0.08f, Head + 0.02f, T);
				const float Tear = SmoothStep(L * 1.25f - 0.45f, L * 1.25f - 0.1f, T);
				Show = Behind * Tear * (1.f - L * L) * (0.45f + 0.55f * SmoothStep(Head - 0.7f, Head, T));
			}
		}
		const float Left = B.bFoe ? 1.f : FBSVfxFoeBlow::Left(FoeBlows, P[I][1]);
		Show *= FarFrom(P[I][1], Camera, B.NearCm) * (1.f - 0.5f * Yield) * Left;
		C[I][0] = BSVfxMath::WithAlpha(Mix(B.Ramp.Body, B.Ramp.Core, Left), Alpha(B.Energy * 1.6f, Show));
		C[I][1] = BSVfxMath::WithAlpha(B.Ramp.Body, Alpha(B.Energy, Show));
		C[I][2] = BSVfxMath::WithAlpha(B.Ramp.Deep, Alpha(B.Energy * 0.35f, Show));
		C[I][3] = C[I][1];
	}
	for (int32 I = 0; I < N; ++I)
	{
		const float V0 = static_cast<float>(I) / N;
		const float V1 = static_cast<float>(I + 1) / N;
		for (int32 K = 0; K < 4; ++K)
		{
			const int32 J = (K + 1) % 4;
			// En travers : 0 sur le tranchant, 1 au dos
			const float X[4] = {0.f, 0.35f, 1.f, 0.35f};
			Glow.Quad(P[I][K], P[I + 1][K], P[I + 1][J], P[I][J], C[I][K], C[I + 1][K], C[I + 1][J], C[I][J],
				Tag(X[K], V0, B.Seed), Tag(X[K], V1, B.Seed), Tag(X[J], V1, B.Seed), Tag(X[J], V0, B.Seed));
		}
	}
}

void FBSVfxSim::BuildSpear(const FBSVfxSpear& S, const FVector& Camera, FBSVfxMesh& Glow) const
{
	using namespace BSVfxSimDetail;
	const float L = Phase(S.Age, S.Life);
	if (L < 0.f)
	{
		return;
	}
	const FVector D = S.Dir.GetSafeNormal();
	const FVector View = (S.From + D * (S.LengthCm * 0.5f) - Camera).GetSafeNormal();
	FVector Side = FVector::CrossProduct(D, View).GetSafeNormal();
	if (Side.IsNearlyZero())
	{
		FVector Unused;
		Basis(D, Side, Unused);
	}
	const FVector Other = FVector::CrossProduct(D, Side);
	const float Head = FMath::Clamp(L / FMath::Max(S.Sweep, 0.001f), 0.05f, 1.f);
	constexpr int32 N = 8;
	for (int32 Plane = 0; Plane < 2; ++Plane)
	{
		// Deux rubans croisés : la lance garde du corps vue dans son axe, de derrière le héros
		const FVector Wide = (Plane == 0 ? Side : Other) * (S.WidthCm * 0.5f * (Plane == 0 ? 1.f : 0.6f));
		FVector Mid[N + 1];
		FVector Half[N + 1];
		FLinearColor Core[N + 1];
		for (int32 I = 0; I <= N; ++I)
		{
			const float T = static_cast<float>(I) / N;
			Mid[I] = S.From + D * (S.LengthCm * Head * T);
			// Fuseau : les deux bouts finissent en pointe, jamais coupés droit
			const float W = T < 0.62f ? FMath::Lerp(0.02f, 1.f, SmoothStep(0.f, 0.62f, T)) : FMath::Lerp(1.f, 0.f, (T - 0.62f) / 0.38f);
			const float Slim = S.TipCm > 0.f ? FMath::Lerp(S.TipThin, 1.f, SmoothStep(S.TipCm, S.TipCm * 1.6f, S.LengthCm * Head * (1.f - T))) : 1.f;
			const float Far = FarFrom(Mid[I], Camera, S.NearCm) * Slim;
			const float Left = S.bFoe ? 1.f : FBSVfxFoeBlow::Left(FoeBlows, Mid[I]);
			Half[I] = Wide * (W * Far);
			const float Tear = SmoothStep(L * 1.3f - 0.4f, L * 1.3f - 0.05f, T);
			Core[I] = BSVfxMath::WithAlpha(Mix(S.Ramp.Body, S.Ramp.Core, T * Left), Alpha(S.Energy * 1.5f, Tear * (1.f - L * L) * FMath::Lerp(0.15f, 1.f, SmoothStep(0.f, 0.5f, T)) * Far * Left));
		}
		for (int32 I = 0; I < N; ++I)
		{
			const float V0 = static_cast<float>(I) / N;
			const float V1 = static_cast<float>(I + 1) / N;
			const FLinearColor E = BSVfxMath::WithAlpha(S.Ramp.Deep, 0.f);
			for (int32 K = -1; K <= 1; K += 2)
			{
				const float Kf = static_cast<float>(K);
				Glow.Quad(Mid[I], Mid[I] + Half[I] * Kf, Mid[I + 1] + Half[I + 1] * Kf, Mid[I + 1], Core[I], E, E, Core[I + 1],
					Tag(0.f, V0, S.Seed), Tag(Kf, V0, S.Seed), Tag(Kf, V1, S.Seed), Tag(0.f, V1, S.Seed));
			}
		}
	}
}

void FBSVfxSim::BuildSpike(const FBSVfxSpike& S, FBSVfxMesh& Glow, FBSVfxMesh& Solid) const
{
	using namespace BSVfxSimDetail;
	if (S.Age < 0.f)
	{
		return;
	}
	const float Up = 1.f - FMath::Pow(1.f - FMath::Clamp(S.Age / FMath::Max(S.Rise, 0.01f), 0.f, 1.f), 3.f);
	const float Down = FMath::Clamp((S.Age - S.Rise - S.Hold) / FMath::Max(S.Fall, 0.01f), 0.f, 1.f);
	const float K = Up * (1.f - Down * Down);
	const FVector D = S.Dir.GetSafeNormal();
	FVector U, V;
	Basis(D, U, V);
	const float Turn = 2.f * PI * Hash(S.Seed, 70);
	const FVector X = (U * FMath::Cos(Turn) + V * FMath::Sin(Turn)) * (S.WidthCm * 0.5f);
	const FVector Y = (V * FMath::Cos(Turn) - U * FMath::Sin(Turn)) * (S.WidthCm * 0.32f);
	const FVector Tip = D * (S.HeightCm * K);
	if (S.bSolid && !S.Face.IsNearlyZero())
	{
		const FVector Wide = FVector::CrossProduct(D, S.Face).GetSafeNormal();
		const FVector Deep = FVector::CrossProduct(Wide, D).GetSafeNormal();
		const FVector Du = Wide * static_cast<double>(S.WidthCm * 0.5f), Dv = Deep * static_cast<double>(S.ThickCm * 0.5f);
		const FVector Ring[4] = {-Du - Dv, Du - Dv, Du + Dv, -Du + Dv};
		const auto Tone = [&S](float Shade) { return FLinearColor(S.Color.R * Shade, S.Color.G * Shade, S.Color.B * Shade, 1.f); };
		for (int32 I = 0; I < 4; ++I)
		{
			// Arêtes nettes, une face sur deux dans l'ombre, plus sombre au pied
			const FVector A = S.Base + Ring[I], B = S.Base + Ring[(I + 1) % 4], C = S.Base + Tip + Ring[(I + 1) % 4] * static_cast<double>(S.TopRatio), E = S.Base + Tip + Ring[I] * static_cast<double>(S.TopRatio);
			const float Side = I % 2 == 0 ? 1.f : 0.55f;
			Solid.Tri(A, B, C, Tone(0.5f * Side), Tone(0.5f * Side), Tone(1.05f * Side), Sharp, Sharp, Sharp);
			Solid.Tri(A, C, E, Tone(0.5f * Side), Tone(1.05f * Side), Tone(1.05f * Side), Sharp, Sharp, Sharp);
		}
		for (const double End : {0.0, 1.0})
		{
			const FVector At = S.Base + Tip * End;
			const double Wider = End > 0.5 ? static_cast<double>(S.TopRatio) : 1.0;
			const FLinearColor Lid = Tone(End > 0.5 ? 1.2f : 0.5f);
			Solid.Tri(At + Ring[0] * Wider, At + Ring[1] * Wider, At + Ring[2] * Wider, Lid, Lid, Lid, Sharp, Sharp, Sharp);
			Solid.Tri(At + Ring[0] * Wider, At + Ring[2] * Wider, At + Ring[3] * Wider, Lid, Lid, Lid, Sharp, Sharp, Sharp);
		}
		return;
	}
	if (S.bSolid)
	{
		const bool bFar = S.bFar;
		// Fût cassé : un pied large, une épaule brisée de travers, une pointe décalée
		const float Snap = FMath::Lerp(0.42f, 0.66f, Hash(S.Seed, 71));
		const FVector Slip = X * (0.5 * (Hash(S.Seed, 72) - 0.5f)) + Y * (0.7 * (Hash(S.Seed, 73) - 0.5f));
		const FVector Foot = S.Base - D * static_cast<double>(FMath::Clamp(S.HeightCm * 0.16f, 6.f, 22.f)), Shoulder = Tip * static_cast<double>(Snap) + Slip;
		const FLinearColor Raw(S.Color.R * 0.5f, S.Color.G * 0.5f, S.Color.B * 0.5f, 1.f), Fresh = Mix(S.Color, FLinearColor(1.f, 1.f, 1.f), 0.12f);
		const int32 Cut = FMath::FloorToInt(Hash(S.Seed, 75) * 4.f);
		if (Cut == 1)
		{
			// Dalle couchée de champ : large, mince, cassée en biseau
			Block(Solid, Foot, X * 1.25, Y * 0.62, Tip * 0.92 + X * 0.35, 0.62f, S.Color, Fresh, S.Seed * 2, bFar, bShowBacks ? nullptr : &LastEye);
			return;
		}
		if (Cut == 2)
		{
			// Fourche : deux éclats inégaux sortis de la même souche
			Block(Solid, Foot + X * 0.36, X * 0.62, Y * 0.85, Tip + X * 0.3, 0.2f, S.Color, Fresh, S.Seed * 2, bFar, bShowBacks ? nullptr : &LastEye);
			Block(Solid, Foot - X * 0.5, X * 0.5, Y * 0.72, Tip * 0.58 - X * 0.42, 0.34f, S.Color, Raw, S.Seed * 2 + 1, bFar, bShowBacks ? nullptr : &LastEye);
			return;
		}
		if (Cut == 3)
		{
			// Aiguille d'un seul jet
			Block(Solid, Foot, X * 0.8, Y, Tip + Slip, 0.14f, S.Color, Fresh, S.Seed * 2, bFar, bShowBacks ? nullptr : &LastEye);
			return;
		}
		Block(Solid, Foot, X, Y, Shoulder, 0.74f, S.Color, Raw, S.Seed * 2, bFar, bShowBacks ? nullptr : &LastEye);
		Block(Solid, Foot + Shoulder, X * 0.56 + Y * 0.12, Y * 0.6 - X * 0.1, Tip - Shoulder + Slip, FMath::Lerp(0.12f, 0.34f, Hash(S.Seed, 74)), Fresh, Raw, S.Seed * 2 + 1, bFar, bShowBacks ? nullptr : &LastEye);
		return;
	}
	const FVector P[4] = {S.Base - X, S.Base - Y, S.Base + X, S.Base + Y};
	const FLinearColor Low = BSVfxMath::WithAlpha(S.Color, Alpha(S.Energy * 0.25f, K));
	const FLinearColor Lit = BSVfxMath::WithAlpha(Mix(S.Color, FLinearColor(1.f, 1.f, 1.f), 0.5f), Alpha(S.Energy, K));
	const FLinearColor Dim = BSVfxMath::WithAlpha(S.Color, Alpha(S.Energy * 0.6f, K));
	for (int32 I = 0; I < 4; ++I)
	{
		// Deux faces claires, deux sombres : un cristal, pas un aplat
		Glow.Tri(P[I], P[(I + 1) % 4], S.Base + Tip, Low, Low, I % 2 == 0 ? Lit : Dim, Sharp, Sharp, Sharp);
	}
}

void FBSVfxSim::BuildWave(const FBSVfxWave& W, FBSVfxMesh& Glow, FBSVfxMesh& Solid) const
{
	using namespace BSVfxSimDetail;
	const float R = W.Radius();
	const float HalfW = W.WidthCm * 0.5f;
	const float Power = W.Strength();
	if (R < 1.f || Power <= 0.01f)
	{
		return;
	}
	// Dalles d'environ 60 cm, en deux rangs décalés : le front (haut) et la traîne (bas). Entre elles, des vides :
	// une vague de pavés arrachés, jamais un anneau.
	for (int32 Row = 0; Row < 2; ++Row)
	{
		const float Mid = Row == 0 ? 0.48f : -0.48f;
		const float Deep = HalfW * 0.42f; // les deux rangs couvrent la bande d'un bord à l'autre
		const float Ring = R + HalfW * Mid;
		if (Ring < 5.f)
		{
			continue;
		}
		const int32 N = FMath::Clamp(FMath::RoundToInt(2.f * PI * Ring / (Row == 0 ? 58.f : 74.f)), 10, 200); // front épaule contre épaule
		const float Step = 360.f / static_cast<float>(N);
		for (int32 I = 0; I < N; ++I)
		{
			// La graine change tous les 1,1 m de course : de nouvelles dalles se lèvent, l'ancienne rangée retombe
			const int32 Lap = FMath::FloorToInt(R / 110.f + Hash(I + W.Id * 31, 80 + Row));
			const float Frac = Wrap(R / 110.f + Hash(I + W.Id * 31, 80 + Row), 1.f);
			const int32 Id = I * 53 + Lap * 911 + W.Id * 7 + Row * 17;
			// Pans de dalles inégaux ; entre eux, des gravats bas : la bande touche là aussi, elle ne disparaît pas
			const float Deg = Step * (static_cast<float>(I) + 0.6f * (Hash(Id, 83) - 0.5f));
			const float Lane = W.Lane(Deg);
			const bool bRubble = Lane < 0.22f;
			// Le rang de front est complet : tout l'anneau blesse, aucun trou où se glisser (V40). Seule la traîne est clairsemée
			if (Row == 1 && Hash(Id, 81) < 0.3f)
			{
				continue;
			}
			const float Bump = FMath::Sin(PI * FMath::Clamp(Frac, 0.f, 1.f));
			const float Noise = Hash(Id, 82);
			const float Height = W.CrestCm * W.Look.HeightMult * Power * (bRubble ? (Row == 0 ? 0.56f : 0.42f) + 0.25f * Noise : FMath::Max(Lane * (0.4f + 0.95f * Noise * Noise), Row == 0 ? 0.62f : 0.42f)) * (0.55f + 0.45f * Bump)
				* FMath::Max(FBSVfxWave::Profile(Row == 0 ? 0.1f : -0.5f), 0.25f);
			const FVector D = Yaw(FVector(1, 0, 0), Deg);
			const FVector Side = Yaw(D, 90.f + 12.f * (Hash(Id, 84) - 0.5f));
			const FVector Radial = Yaw(D, 12.f * (Hash(Id, 85) - 0.5f));
			// Un gros bloc sur quatre, des plaques, des éclats : jamais deux dalles pareilles de suite
			const float Pick = Hash(Id, 86);
			const float HalfSide = PI * Ring / static_cast<float>(N) * (Row == 0 ? FMath::Lerp(0.95f, 1.35f, Pick) : bRubble ? FMath::Lerp(0.45f, 0.95f, Pick) : Pick > 0.74f ? FMath::Lerp(1.2f, 1.5f, Hash(Id, 94)) : FMath::Lerp(0.38f, 0.95f, Pick));
			// La dalle bascule vers l'avant : crête dans la bande, jamais au-delà du bord qui touche
			const float Reach = FMath::Max(Deep * (bRubble ? FMath::Lerp(0.25f, 0.5f, Pick) : FMath::Lerp(0.55f, 1.f, Hash(Id, 95))) - HalfSide * 0.1f, 4.f);
			const float Slack = Deep - Reach - HalfSide * 0.1f;
			const float At = Ring + FMath::Max(Slack, 0.f) * (2.f * Hash(Id, 96) - 1.f);
			const FVector Base = W.Center + D * At - FVector(0, 0, 8);
			// Jugé à la naissance de la dalle : elle ne change pas de forme sous les yeux du joueur
			// Gravats bas et rang de traîne n'ont jamais de cassure : petite ou cachée par le front, elle ne se lit pas
			const bool bFar = bRubble || Row == 1 || (W.bEye && (W.Center + D * static_cast<double>(At - 110.f * Frac) - W.Eye).Size() > static_cast<double>(W.CrestCm * W.Look.HeightMult * WaveTimes));
			const FVector Top = FVector(0, 0, Height + 8.f) + Radial * (Reach * 0.35f) + Side * (HalfSide * 0.45f * (Hash(Id, 93) - 0.5f));
			const FLinearColor Stone = Mix(W.Look.Stone, W.Look.Rim, 0.12f + 0.2f * Hash(Id, 87));
			const FLinearColor Cap = Mix(W.Look.Stone, W.Look.Rim, 0.35f + 0.4f * Hash(Id, 88));
			Block(Solid, Base, Side * HalfSide, Radial * Reach, Top, FMath::Lerp(0.3f, 0.7f, Hash(Id, 89)), Stone, Cap, Id, bFar, bShowBacks ? nullptr : &LastEye);
			// Braise dans les joints : un segment court au pied de la dalle, côté front, une sur deux
			if (W.Look.EmberEnergy > 0.f && Hash(Id, 90) < (Row == 0 ? 2.f : 1.f) * (bRubble ? 0.8f : W.Look.Molten > 0.f ? 0.95f : 0.62f))
			{
				const float Heat = (Row == 0 ? 1.f : 0.4f) * (bRubble ? 0.75f : 1.f);
				const FVector Foot = W.Center + D * (At + Reach * 0.9f) + FVector(0, 0, 3);
				const FVector Lip = Foot + FVector(0, 0, Height * FMath::Lerp(0.35f, 0.75f, Hash(Id, 91)) + 6.f) + Radial * (Reach * 0.1f);
				const FVector S0 = Side * (HalfSide * (Row == 0 ? 1.05f : FMath::Lerp(0.4f, 0.9f, Hash(Id, 92))));
				const FLinearColor Hot = BSVfxMath::WithAlpha(Mix(W.Look.Ember, W.Look.Flash, 0.35f), Alpha(W.Look.EmberEnergy * Heat, Power));
				const FLinearColor Cool = BSVfxMath::WithAlpha(W.Look.Ember, 0.f);
				Glow.Quad(Foot - S0, Foot + S0, Lip + S0 * 0.5, Lip - S0 * 0.5, Hot, Hot, Cool, Cool,
					Tag(-1.f, 0.f, Id), Tag(1.f, 0.f, Id), Tag(1.f, 0.9f, Id), Tag(-1.f, 0.9f, Id));
			}
		}
	}
}

void FBSVfxSim::BuildMelt(const FBSVfxZone& Z, FBSVfxMesh& Glow, FBSVfxMesh& Solid) const
{
	using namespace BSVfxSimDetail;
	if (Z.FlowS <= 0.f || Z.B <= 0.f)
	{
		return;
	}
	const float Left = Z.Duration >= 0.f ? FMath::Clamp((Z.Duration + 0.5f - Z.Age) / 0.5f, 0.f, 1.f) : 1.f;
	const float Head = FMath::Clamp(Z.Age / Z.FlowS, 0.f, 1.f);
	if (Left <= 0.f || Head <= 0.f)
	{
		return;
	}
	// Coulée : une nappe d'un seul tenant, vive au milieu, qui se perd en croûte sombre sur ses rives déchirées
	const FVector F = Flat(Z.Dir), Side(-F.Y, F.X, 0.0);
	const int32 Rows = FMath::Clamp(FMath::RoundToInt(Z.A / 28.f), 8, 60);
	constexpr int32 Cols = 6;
	const int32 Seed = Z.Id * 13;
	const auto Noise = [Seed](float X, int32 Salt)
	{
		const int32 I = FMath::FloorToInt(X);
		const float T = X - static_cast<float>(I);
		return FMath::Lerp(Hash(I + Seed, Salt), Hash(I + 1 + Seed, Salt), T * T * (3.f - 2.f * T));
	};
	struct FPoint { FVector At; FLinearColor Hot; };
	const auto Spot = [&](int32 R, int32 C)
	{
		// Front en lobes tant qu'il avance ; arrivé au bout, il couvre toute la longueur qui brûle
		const float Lobe = 0.22f * Hash(C + Seed, 107) * (1.f - FMath::Pow(Head, 6.f)) * SmoothStep(0.55f, 1.f, static_cast<float>(R) / static_cast<float>(Rows));
		const float Along = Z.A * Head * (1.f - Lobe) * static_cast<float>(R) / static_cast<float>(Rows);
		const float U = 2.f * static_cast<float>(C) / static_cast<float>(Cols) - 1.f;
		// La rive ne creuse jamais en deçà de la largeur qui brûle : elle ne déborde que vers l'extérieur
		const float Bank = 1.f + 0.14f * Noise(Along / 55.f, U < 0.f ? 101 : 102) + 0.06f * Noise(Along / 19.f, U < 0.f ? 105 : 106);
		const float End = FMath::Min(static_cast<float>(FMath::Min(R, Rows - R)) / 3.f, 1.f); // les deux bouts s'arrondissent
		FPoint P;
		const float Swell = Noise(Along / 40.f - Z.Age * 1.1f, 103 + C);
		P.At = Z.At + F * static_cast<double>(Along) + Side * static_cast<double>(U * Z.B * 0.5f * Bank * FMath::Lerp(0.88f, 1.f, End)) + FVector(0, 0, static_cast<double>(4.f + (6.f + 7.f * Swell) * (1.f - U * U)));
		const float Crust = SmoothStep(0.36f, 0.54f, 0.7f * Noise(Along / 62.f - Z.Age * 0.45f, 111 + C) + 0.3f * Noise(Along / 23.f - Z.Age * 0.6f, 131 + C));
		const float Heat = (1.f - 0.72f * U * U * U * U) * FMath::Lerp(1.f, 0.05f, Crust) * Left * FMath::Lerp(0.35f, 1.f, End);
		P.Hot = BSVfxMath::WithAlpha(Mix(Z.Kind.Color, Z.Kind.Hot, 0.55f * Heat), Alpha(1.35f * Heat, 1.f));
		return P;
	};
	const FLinearColor Dark(0.03f, 0.022f, 0.02f);
	for (int32 R = 0; R < Rows; ++R)
	{
		for (int32 C = 0; C < Cols; ++C)
		{
			const FPoint A = Spot(R, C), B = Spot(R + 1, C), D = Spot(R + 1, C + 1), E = Spot(R, C + 1);
			const FVector Low(0, 0, -2.5);
			if (Left > 0.35f) { Solid.Quad(A.At + Low, B.At + Low, D.At + Low, E.At + Low, Dark, Dark, Dark, Dark, Sharp, Sharp, Sharp, Sharp); }
			Glow.Quad(A.At, B.At, D.At, E.At, A.Hot, B.Hot, D.Hot, E.Hot, Sharp, Sharp, Sharp, Sharp);
		}
	}
}

void FBSVfxSim::BuildTrail(const FBSVfxTrail& T, const FVector& Camera, FBSVfxMesh& Glow) const
{
	using namespace BSVfxSimDetail;
	const int32 N = T.Points.Num();
	if (N < 2)
	{
		return;
	}
	FVector Wide[24];
	FLinearColor Core[24];
	for (int32 I = 0; I < N; ++I)
	{
		const FVector A = T.Points[FMath::Max(I - 1, 0)].At;
		const FVector B = T.Points[FMath::Min(I + 1, N - 1)].At;
		const FVector View = (T.Points[I].At - Camera).GetSafeNormal();
		const float Far = FarFrom(T.Points[I].At, Camera, T.NearCm);
		const float Left = FMath::Clamp(1.f - T.Points[I].Age / T.Life, 0.f, 1.f);
		Wide[I] = FVector::CrossProduct((B - A).GetSafeNormal(), View).GetSafeNormal() * (T.RadiusCm * FMath::Lerp(0.2f, 1.f, Left) * Far);
		// La tête s'effile toujours un peu : une traînée collée au corps ne finit pas en barre coupée
		const float Taper = T.HeadTaper > 0.f ? T.HeadTaper : 0.3f;
		Wide[I] = Wide[I] * FMath::Min(static_cast<float>(N - 1 - I) / (Taper * static_cast<float>(N - 1)), 1.f);
		// La queue aussi : dès la naissance, vue de profil, elle finit en pointe
		Wide[I] = Wide[I] * SmoothStep(0.f, 0.45f, static_cast<float>(I) / static_cast<float>(N - 1));
		Core[I] = BSVfxMath::WithAlpha(Mix(T.Ramp.Body, T.Ramp.Core, Left * Left), Alpha(T.Energy * 1.5f, Left * Left * Far));
	}
	const FLinearColor E = BSVfxMath::WithAlpha(T.Ramp.Deep, 0.f);
	for (int32 I = 0; I + 1 < N; ++I)
	{
		const float V0 = static_cast<float>(I) / static_cast<float>(N);
		const float V1 = static_cast<float>(I + 1) / static_cast<float>(N);
		for (int32 K = -1; K <= 1; K += 2)
		{
			const float Kf = static_cast<float>(K);
			Glow.Quad(T.Points[I].At, T.Points[I].At + Wide[I] * Kf, T.Points[I + 1].At + Wide[I + 1] * Kf, T.Points[I + 1].At, Core[I], E, E, Core[I + 1],
				Tag(0.f, V0, T.Key), Tag(Kf, V0, T.Key), Tag(Kf, V1, T.Key), Tag(0.f, V1, T.Key));
		}
	}
}

void FBSVfxSim::BuildWisp(const FBSVfxWisp& W, const FVector& Camera, FBSVfxMesh& Glow) const
{
	if (W.Age <= 0.f)
	{
		return;
	}
	// Lent au départ, il accélère vers l'arrivée ; la queue s'étire avec la vitesse
	const float L = FMath::Clamp(W.Age / FMath::Max(W.Life, 0.01f), 0.f, 1.f);
	const float Head = W.bFree ? L * (1.3f - 0.3f * L) : L * L * (1.6f - 0.6f * L);
	const float Back = FMath::Max(Head - W.Tail * FMath::Lerp(0.5f, 1.2f, L), 0.f);
	constexpr int32 N = 12;
	FBSVfxTrail T;
	T.Key = W.Seed;
	T.RadiusCm = W.RadiusCm;
	T.Life = 1.f;
	T.HeadTaper = W.bFree ? 0.12f : 0.35f; // tête lourde d'une goutte, pointe d'une volute
	T.Energy = W.Energy;
	T.Ramp = W.Ramp;
	for (int32 I = 0; I < N; ++I)
	{
		const float K = static_cast<float>(I) / static_cast<float>(N - 1);
		FBSVfxTrail::FPoint P;
		P.At = W.Path(FMath::Lerp(Back, Head, K));
		P.Age = 1.f - K;
		T.Points.Add(P);
	}
	BuildTrail(T, Camera, Glow);
}

void FBSVfxSim::BuildPips(const FBSVfxPips& P, const FVector& Camera, FBSVfxMesh& Glow) const
{
	using namespace BSVfxSimDetail;
	const FVector View = Flat(P.At - Camera);
	const FVector Right(-View.Y, View.X, 0.0);
	const FVector Up(0, 0, 1);
	const int32 N = FMath::Max(P.Max, P.Count);
	const float Gap = P.SizeCm * 1.9f;
	const FLinearColor On = BSVfxMath::WithAlpha(P.Color, Alpha(P.Energy, 1.f));
	const FLinearColor Off = BSVfxMath::WithAlpha(P.Color, Alpha(P.Energy * 0.45f, 1.f));
	for (int32 I = 0; I < N; ++I)
	{
		const FVector C = P.At + Right * (Gap * (static_cast<float>(I) - 0.5f * static_cast<float>(N - 1)));
		const FVector H = Up * P.SizeCm;
		const FVector W = Right * (P.SizeCm * 0.72f);
		if (I < P.Count)
		{
			Glow.Quad(C - H, C + W, C + H, C - W, On, On, On, On, Sharp, Sharp, Sharp, Sharp);
			continue;
		}
		// Losange vide : quatre traits fins
		const FVector Out[4] = {C - H, C + W, C + H, C - W};
		for (int32 K = 0; K < 4; ++K)
		{
			const FVector& A = Out[K];
			const FVector& B = Out[(K + 1) % 4];
			Glow.Quad(A, B, C + (B - C) * 0.7, C + (A - C) * 0.7, Off, Off, Off, Off, Sharp, Sharp, Sharp, Sharp);
		}
	}
}
