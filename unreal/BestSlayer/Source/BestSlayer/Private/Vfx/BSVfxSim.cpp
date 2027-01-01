#include "Vfx/BSVfxSim.h"

#include "Vfx/BSBrokenGround.h"
#include "Vfx/BSVfxFeedback.h"

namespace BSVfxSimDetail
{
	using namespace BSVfxMath;

	/** À plus de tant de fois sa taille, une pierre naît sans sa cassure à mi-hauteur : elle ne se verrait pas. */
	constexpr float SmallTimes = 13.f;

	/** 1 loin de l'œil, 0 contre lui : ce qui reste derrière le héros ne grossit pas devant la caméra. */
	float FarFrom(const FVector& At, const FVector& Camera, float NearCm)
	{
		return NearCm > 0.f ? BSVfxMath::SmoothStep(NearCm * 0.4f, NearCm, static_cast<float>((At - Camera).Size())) : 1.f;
	}

	/** Une pierre ou un débris entre l'œil et le héros s'efface avant de cacher le combat ; la lumière suit Budget.EyeCm. */
	constexpr float EyeSolidCm = 260.f;
	/** Plus grande part de la distance à l'œil qu'une pierre du héros occupe, en hauteur : un quart d'image, jamais un mur. */
	constexpr float StoneSpan = 0.24f;
	/** De même pour la demi-taille d'un débris et pour un éclat de lumière. */
	constexpr float ChunkSpan = 0.042f;
	constexpr float ShardSpan = 0.03f;
	/** Et pour une braise : un grain, à toute distance. */
	constexpr float GrainSpan = 0.007f;

	/** Taille tenue sous Span fois la distance à l'œil. */
	float Capped(float SizeCm, const FVector& At, const FVector& Eye, float Span)
	{
		return FMath::Min(SizeCm, static_cast<float>((At - Eye).Size()) * Span);
	}

	/** Part de sa taille que garde une pierre vue d'ici : nulle contre l'œil (de n'importe quel bout), tenue à StoneSpan plus loin.
	 *  Une pierre d'ennemi garde sa taille, qui dit où il frappe ; elle ne s'efface que collée à l'œil. */
	float StoneShare(const FBSVfxSpike& S, const FVector& Eye)
	{
		const FVector Way = S.Dir.GetSafeNormal() * static_cast<double>(S.HeightCm);
		const double Along = FMath::Clamp(FVector::DotProduct(Eye - S.Base, Way) / FMath::Max(Way.SizeSquared(), 1.0), 0.0, 1.0);
		const float Gap = FMath::Max(static_cast<float>((S.Base + Way * Along - Eye).Size()) - S.WidthCm * 0.5f, 0.f);
		const bool bTells = S.bFoe || S.Omen != 0;
		const float Clear = SmoothStep(EyeSolidCm * 0.4f, EyeSolidCm, bTells ? Gap * 2.f : Gap);
		return bTells || S.bMonument ? Clear : Clear * Capped(S.HeightCm, S.Base + Way * 0.5, Eye, StoneSpan) / FMath::Max(S.HeightCm, 1.f);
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
		// Place sur la face, en mètres, V sous −2,5 : la matière y pose le grain de la pierre et ses fentes (M_VfxSolid)
		const auto Lay = [Seed](const FVector& P, const FVector& O, const FVector& U, const FVector& W)
		{
			return FVector2D(FVector::DotProduct(P - O, U) * 0.01 + static_cast<double>(Seed % 5) * 0.37, -2.5 - FMath::Abs(FVector::DotProduct(P - O, W)) * 0.01);
		};
		const auto Face3 = [&](const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Ca, const FLinearColor& Cb, const FLinearColor& Cc, const FVector& U)
		{
			if (Eye)
			{
				const FVector Mean = (A + B + C) / 3.0;
				const FVector Raw = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
				const double Turned = FVector::DotProduct(Raw, (*Eye - Mean).GetSafeNormal()) * (FVector::DotProduct(Raw, Mean - Heart) < 0.0 ? -1.0 : 1.0);
				if (Turned < -0.1) { return; } // marge : la caméra peut avancer d'une image
			}
			const FVector W = ((C - A) - U * FVector::DotProduct(C - A, U)).GetSafeNormal();
			Out.Tri(A, B, C, Ca, Cb, Cc, Lay(A, A, U, W), Lay(B, A, U, W), Lay(C, A, U, W));
		};
		const auto Face4 = [&](const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FLinearColor& Low, const FLinearColor& High)
		{
			const FVector U = (B - A).GetSafeNormal();
			Face3(A, B, C, Low, Low, High, U);
			Face3(A, C, D, Low, High, High, U);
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
		const FVector Flatly = (Lid[1] - Lid[0]).GetSafeNormal();
		Face3(Lid[0], Lid[1], Lid[2], Cap, Worn, Cap, Flatly);
		Face3(Lid[0], Lid[2], Lid[3], Cap, Cap, Worn, Flatly);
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

	/** Rang d'une pierre : ambiance, héros, monument de son ultime, coup ennemi, puis alerte. Budget plein, elle prend la place d'une pierre de rang égal ou inférieur, la plus avancée. */
	inline int32 StoneRank(const FBSVfxSpike& S)
	{
		return S.Omen != 0 ? 3 : S.bFoe ? 2 : S.bMonument ? 1 : S.Tier == EBSVfxTier::Ambient ? -1 : 0;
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
		// Près d'un danger annoncé, l'ambiance naît déjà clairsemée : elle ne lui dispute ni l'œil, ni les particules
		const float Room = bFoeStones || bSignal ? 1.f : Quiet(NowTier, At);
		Want = FMath::Max(FMath::RoundToInt(static_cast<float>(Want) * Density * Room), 1);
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

int32 FBSVfxSim::CountPieces() const
{
	int32 Out = 0;
	for (const FParticle& P : Particles) { Out += P.Piece != EBSVfxPiece::Block ? 1 : 0; }
	return Out;
}

void FBSVfxSim::Shed(const FBSVfxRemains& From, const FVector& At, const FVector& Way, float Share, float SpreadCm, float SpeedM)
{
	using namespace BSVfxMath;
	int32 Room = PiecesMax - CountPieces();
	const FVector F = Way.IsNearlyZero() ? FVector(0, 0, 1) : Flat(Way);
	for (const FBSVfxPieceLook& Look : From.Pieces)
	{
		// La part se tire au sort sous un morceau : un petit coup donne tantôt un os, tantôt un bout de drap
		const float Want = static_cast<float>(Look.Count) * Share * Density;
		int32 Count = FMath::FloorToInt(Want);
		Count += Hash(++Serial, 20) < Want - static_cast<float>(Count) ? 1 : 0;
		for (int32 I = 0; I < Count && Room > 0; ++I, --Room)
		{
			const int32 Id = ++Serial;
			const bool bSoft = Look.Shape == EBSVfxPiece::Cloth;
			const FVector Out = (Yaw(F, 210.f * (Hash(Id, 0) - 0.5f)) + FVector(0, 0, FMath::Lerp(0.25f, 1.2f, Hash(Id, 1)))).GetSafeNormal();
			FParticle P;
			P.Kind = EBSVfxPart::Chunk;
			P.Piece = Look.Shape;
			P.Pos = At + Yaw(F, 360.f * Hash(Id, 2)) * static_cast<double>(16.f * Hash(Id, 3)) + FVector(0, 0, SpreadCm * (2.f * Hash(Id, 4) - 1.f));
			P.Vel = Out * (SpeedM * CmPerM * FMath::Lerp(0.6f, 1.25f, Hash(Id, 5)));
			P.Life = bSoft ? FMath::Lerp(1.0f, 1.5f, Hash(Id, 6)) : FMath::Lerp(0.9f, 1.35f, Hash(Id, 6));
			P.Size = FMath::Lerp(Look.Size0, Look.Size1, Hash(Id, 7));
			P.Gravity = bSoft ? -620.f : -1750.f;
			P.Damp = bSoft ? 2.6f : 0.4f; // le drap plane, le reste tombe
			P.Floor = FloorZ;
			P.Spin = 2.f * PI * Hash(Id, 8);
			P.SpinRate = (bSoft ? 5.f : 15.f) * (Hash(Id, 9) * 2.f - 1.f);
			P.Seed = Id;
			P.Color = Look.Color;
			P.bLoud = bFoeStones || bSignal;
			P.Tier = Rank(EBSVfxTier::None, false);
			P.bFar = SeenSmall(P.Pos, P.Size);
			AddParticle(P);
		}
	}
}

void FBSVfxSim::BuildPiece(const FParticle& P, float SizeCm, const FVector& X, const FVector& Y, const FVector& Axis, const FLinearColor& Color, FBSVfxMesh& Solid) const
{
	using namespace BSVfxSimDetail;
	const double S = SizeCm;
	const FVector At = P.Pos;
	const FLinearColor Pale = Mix(Color, FLinearColor(1.f, 1.f, 1.f), 0.14f), Dark(Color.R * 0.5f, Color.G * 0.5f, Color.B * 0.5f, 1.f);
	switch (P.Piece)
	{
	case EBSVfxPiece::Bone:
		// Fût mince, deux têtes
		Block(Solid, At - Axis * S, X * (S * 0.13), Y * (S * 0.13), Axis * (S * 2.0), 0.9f, Color, Pale, P.Seed, true);
		Block(Solid, At - Axis * (S * 1.15), X * (S * 0.3), Y * (S * 0.22), Axis * (S * 0.36), 0.7f, Pale, Pale, P.Seed + 1, true);
		if (!P.bFar) { Block(Solid, At + Axis * (S * 0.8), X * (S * 0.26), Y * (S * 0.2), Axis * (S * 0.34), 0.6f, Pale, Pale, P.Seed + 2, true); }
		break;
	case EBSVfxPiece::Cloth:
	{
		// Lambeau étroit qui se tord : plis doux, bas effiloché. Large et plié net, il passait pour du carton
		constexpr int32 Lengths = 6;
		FVector L[Lengths + 1], R[Lengths + 1];
		for (int32 I = 0; I <= Lengths; ++I)
		{
			const double T = static_cast<double>(I) / Lengths;
			const double Wide = S * FMath::Lerp(0.34, 0.1, T) * (0.65 + 0.7 * Hash(P.Seed, 46 + I));
			const double Twist = 1.5 * T * (Hash(P.Seed, 55) - 0.5f) + 0.25 * FMath::Sin(P.Age * 7.f);
			const FVector Lie = X * FMath::Cos(Twist) + Y * FMath::Sin(Twist);
			const FVector Mid = At + Axis * (S * (2.0 * T - 1.0)) + Y * (S * 0.34 * FMath::Sin(static_cast<float>(T) * 5.f + P.Age * 11.f + static_cast<float>(P.Seed % 7)));
			L[I] = Mid - Lie * Wide + Axis * (I == Lengths ? S * 0.35 * Hash(P.Seed, 52) : 0.0);
			R[I] = Mid + Lie * Wide - Axis * (I == Lengths ? S * 0.3 * Hash(P.Seed, 53) : 0.0);
		}
		for (int32 I = 0; I < Lengths; ++I)
		{
			const auto Fold = [&](int32 K) { return Mix(Dark, Color, 0.5f + 0.5f * FMath::Sin(static_cast<float>(K) * 1.7f + static_cast<float>(P.Seed % 5))); };
			const FLinearColor A = Fold(I), B = Fold(I + 1);
			// En mètres, V sous −2,5 : la matière y pose son grain (M_VfxSolid)
			const auto Lay = [&](double Side, int32 K) { return FVector2D(S * 0.01 * Side + P.Seed % 5 * 0.37, -2.5 - S * 0.02 * K / Lengths); };
			Solid.Quad(L[I], R[I], R[I + 1], L[I + 1], A, Mix(A, Dark, 0.4f), Mix(B, Dark, 0.4f), B, Lay(0.0, I), Lay(0.6, I), Lay(0.6, I + 1), Lay(0.0, I + 1));
		}
		break;
	}
	case EBSVfxPiece::Plate:
	{
		// Tôle pliée en deux pans, bord clair où le métal est à nu
		const FVector Fold = Y * (S * 0.42);
		const FVector A = At - X * S - Axis * (S * 0.6), B = At - X * (S * 0.8) + Axis * (S * 0.7), C = At + Fold - Axis * (S * 0.75), D = At + Fold + Axis * (S * 0.55), E = At + X * (S * 0.95) - Axis * (S * 0.4), G = At + X * (S * 0.7) + Axis * (S * 0.75);
		const auto Lay = [&](double Side, double Along) { return FVector2D(S * 0.01 * Side + P.Seed % 5 * 0.37, -2.5 - S * 0.01 * Along); };
		Solid.Quad(A, C, D, B, Dark, Color, Color, Pale, Lay(0.0, 0.0), Lay(1.0, 0.0), Lay(1.0, 1.3), Lay(0.0, 1.3));
		Solid.Quad(C, E, G, D, Color, Pale, Color, Color, Lay(1.0, 0.0), Lay(2.0, 0.0), Lay(2.0, 1.2), Lay(1.0, 1.3));
		if (!P.bFar)
		{
			const FVector Edge = Y * (S * -0.11);
			Solid.Quad(A, C, C + Edge, A + Edge, Pale, Pale, Dark, Dark, Sharp, Sharp, Sharp, Sharp);
			Solid.Quad(C, E, E + Edge, C + Edge, Pale, Pale, Dark, Dark, Sharp, Sharp, Sharp, Sharp);
			Solid.Quad(E, G, G + Edge, E + Edge, Pale, Pale, Dark, Dark, Sharp, Sharp, Sharp, Sharp);
		}
		break;
	}
	case EBSVfxPiece::Glass:
	{
		// Éclat triangulaire à arête vive : une face claire, une sombre
		const FVector Tip = At + Axis * (S * 1.3), Low = At - Axis * (S * 0.8) + X * (S * 0.25), Side = At + X * (S * 0.62), Back = At - X * (S * 0.4) - Axis * (S * 0.2), Ridge = At + Y * (S * 0.2);
		const FLinearColor Glint = Mix(Color, FLinearColor(1.f, 1.f, 1.f), 0.45f);
		Solid.Tri(Tip, Side, Ridge, Glint, Color, Glint, Sharp, Sharp, Sharp);
		Solid.Tri(Side, Low, Ridge, Color, Dark, Glint, Sharp, Sharp, Sharp);
		Solid.Tri(Low, Back, Ridge, Dark, Dark, Color, Sharp, Sharp, Sharp);
		Solid.Tri(Back, Tip, Ridge, Dark, Color, Color, Sharp, Sharp, Sharp);
		break;
	}
	case EBSVfxPiece::Ring:
	{
		// Roue ou cerclage cassé : il manque un quart du tour, deux dents
		constexpr int32 Steps = 8;
		const int32 Kept = P.bFar ? 5 : 6;
		for (int32 I = 0; I < Kept; ++I)
		{
			const float A0 = 2.f * PI * static_cast<float>(I) / Steps, A1 = 2.f * PI * static_cast<float>(I + 1) / Steps;
			const FVector D0 = X * FMath::Cos(A0) + Axis * FMath::Sin(A0), D1 = X * FMath::Cos(A1) + Axis * FMath::Sin(A1);
			const double Out = S * (I % 3 == 1 ? 1.28 : 1.0);
			Solid.Quad(At + D0 * (S * 0.62), At + D1 * (S * 0.62), At + D1 * Out, At + D0 * Out, Dark, Dark, Color, Color, Sharp, Sharp, Sharp, Sharp);
			Solid.Quad(At + D0 * Out, At + D1 * Out, At + D1 * Out + Y * (S * 0.26), At + D0 * Out + Y * (S * 0.26), Pale, Pale, Color, Color, Sharp, Sharp, Sharp, Sharp);
		}
		break;
	}
	case EBSVfxPiece::Rod:
	{
		// Tige pliée : tube de cuivre, osier, rayon de roue
		const FVector Knee = Axis * (S * 0.95) + X * (S * 0.5);
		Block(Solid, At - Axis * (S * 1.1), X * (S * 0.1), Y * (S * 0.1), Axis * (S * 1.15), 0.95f, Color, Pale, P.Seed, true);
		Block(Solid, At + Axis * (S * 0.02), X * (S * 0.095), Y * (S * 0.095), Knee, 0.8f, Color, Pale, P.Seed + 1, true);
		break;
	}
	default:
		// Rivet : petit, trapu, tête claire
		Block(Solid, At, X * (S * 0.6), Y * (S * 0.6), Axis * (S * 0.75), 0.6f, Color, Pale, P.Seed, true);
	}
}

void FBSVfxSim::TimeShards(const FVector& At, int32 Count, float SpeedM, float HangS, const FLinearColor& Color, const TArray<FLinearColor>* Hues)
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
		P.Color = Hues && Hues->Num() > 0 ? (*Hues)[Id % Hues->Num()] : Color;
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
	if (!N.bFoe) { N.Life = FMath::Min(N.Life, N.bStays ? Budget.DriftMaxS : Budget.SwingMaxS); }
	N.Tier = Rank(B.Tier, false);
	N.Age = -B.DelayS;
	N.Seed = ++Serial;
	BSVfxSimDetail::AddByTier(Blades, N, Budget.Blades);
}

void FBSVfxSim::Add(const FBSVfxSpear& S)
{
	FBSVfxSpear N = S;
	N.bFoe = S.bFoe || bFoeStones || bSignal;
	if (!N.bFoe) { N.Life = FMath::Min(N.Life, N.bStays ? Budget.DriftMaxS : Budget.SwingMaxS); }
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
		if (N.Tier != EBSVfxTier::Danger)
		{
			N.RangeCm *= FMath::Lerp(1.f, 0.6f, QuietNow); // un danger est au sol : les éclairs des coups restent sur leur cible
		}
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
	// Dalles à la taille de la course ; plus de quatre ondes à la fois : plus larges, aucune en moins
	N.SideCm = (N.R1 < 700.f ? 60.f : N.R1 < 1500.f ? 78.f : 108.f) * (Waves.Num() >= 4 ? 1.4f : 1.f);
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
	N.Life = FMath::Min(N.Life, Budget.DriftMaxS);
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
		const double Above = Eye.Z + (Point.Z - Eye.Z) * K - Stone.Base.Z;
		// Pierre d'une voûte, bien au-dessus de la ligne et de la tête de l'ennemi : elle ne cache rien
		if (Stone.Dir.Z >= 0.0 && Above < -90.0) { return -1.f; }
		return static_cast<float>(FMath::Max(Above, 0.0));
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
	for (const FBSVfxSpike& S : Spikes)
	{
		FBSVfxSpike Stone = Calmed(S, S.Base);
		if (S.bSolid && !S.bFoe && S.Omen == 0) { Stone.HeightCm *= FMath::Lerp(0.4f, 1.f, Quiet(S.Tier, S.Base)); } // une pierre n'a pas de lumière à baisser : elle se fait petite
		BuildSpike(Stone, Glow, Solid);
	}
	for (const FBSVfxWave& W : Waves) { BuildWave(W, Glow); }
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

float FBSVfxSim::EyeFade(const FVector& At, const FVector& Camera, float OwnCm, bool bFoe) const
{
	return BSVfxSimDetail::FarFrom(At, Camera, bFoe ? Budget.FoeEyeCm : FMath::Max(OwnCm, Budget.EyeCm));
}

void FBSVfxSim::BuildParticles(const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust, FBSVfxMesh& Solid) const
{
	using namespace BSVfxSimDetail;
	struct FPuff { double Dist; int32 Index; };
	TArray<FPuff> Puffs;
	// Un danger est annoncé près du héros : éclairs et poussière de ses coups s'effacent en partie, la zone et les corps passent devant
	const float Calm = 1.f - 0.6f * BladeCalm;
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
			const float S = Capped(Size * FMath::Clamp((1.f - T) / 0.2f, 0.f, 1.f) * 0.5f, P.Pos, Camera, ChunkSpan) * FarFrom(P.Pos, Camera, EyeSolidCm) * SolidBeforeHero(P.Pos, Size, Camera);
			if (S < 0.05f) { continue; }
			const FVector Axis = FVector(Hash(P.Seed, 40) - 0.5f, Hash(P.Seed, 41) - 0.5f, Hash(P.Seed, 42) - 0.5f).GetSafeNormal();
			FVector U, V;
			Basis(Axis, U, V);
			const float C = FMath::Cos(P.Spin);
			const float Sn = FMath::Sin(P.Spin);
			const FVector X = U * C + V * Sn;
			const FVector Y = V * C - U * Sn;
			const float Tone = FMath::Lerp(0.75f, 1.2f, Hash(P.Seed, 43));
			const FLinearColor Col(P.Color.R * Tone, P.Color.G * Tone, P.Color.B * Tone, 1.f);
			if (P.Piece != EBSVfxPiece::Block)
			{
				BuildPiece(P, S * 2.f, X, Y, Axis, Col, Solid);
				continue;
			}
			Block(Solid, P.Pos - Axis * (S * 0.8f), X * S, Y * (S * 0.55f), Axis * (S * FMath::Lerp(1.2f, 2.3f, Hash(P.Seed, 45))), FMath::Lerp(0.55f, 0.95f, Hash(P.Seed, 44)), Col, Col, P.Seed, P.bFar);
			continue;
		}
		const float Clear = EyeFade(P.Pos, Camera, 0.f, P.bLoud);
		if (Clear <= 0.f) { continue; }
		const float Left = (P.bLoud ? 1.f : FBSVfxFoeBlow::Left(FoeBlows, P.Pos) * Quiet(P.Tier, P.Pos) * FMath::Lerp(1.f, BeforeHero(P.Pos, 20.f, Camera), BladeCalm)) * Clear;
		if (P.Kind == EBSVfxPart::Flare)
		{
			// Éclair de contact : un cœur vif et quatre rais en aiguille, dont deux dominent. Tout s'éteint vers le bord : ni disque, ni papier découpé
			const FVector Right = FVector::CrossProduct(FVector(0, 0, 1), View).GetSafeNormal();
			const FVector Up = FVector::CrossProduct(View, Right);
			const float A = Alpha(Budget.EnergyRef * P.Alpha * (P.bLoud ? 1.f : Calm) * Left, FMath::Square(1.f - T));
			const FLinearColor Core = BSVfxMath::WithAlpha(Mix(P.Color, FLinearColor(1.f, 1.f, 1.f), 0.3f * Left), A);
			const FLinearColor Edge = BSVfxMath::WithAlpha(P.Color, 0.f);
			constexpr int32 Rim = 8;
			FVector Star[Rim];
			for (int32 R = 0; R < Rim; ++R)
			{
				const float Angle = P.Spin + 2.f * PI * (static_cast<float>(R) + 0.35f * (Hash(P.Seed, 50 + R) - 0.5f)) / static_cast<float>(Rim);
				const float Long = R % 4 == 0 ? FMath::Lerp(0.85f, 1.1f, Hash(P.Seed, 60 + R)) : R % 2 == 0 ? FMath::Lerp(0.3f, 0.6f, Hash(P.Seed, 60 + R)) : 0.13f * (1.f - 0.6f * T);
				Star[R] = P.Pos + (Right * FMath::Cos(Angle) + Up * FMath::Sin(Angle)) * static_cast<double>(Size * 0.5f * Long);
			}
			for (int32 R = 0; R < Rim; ++R)
			{
				Glow.Tri(P.Pos, Star[R], Star[(R + 1) % Rim], Core, Edge, Edge, Sharp, Sharp, Sharp);
			}
			continue;
		}
		if (P.Kind == EBSVfxPart::Shard)
		{
			const float S = Capped(Size, P.Pos, Camera, ShardSpan) * FMath::Clamp((P.Life - P.Age) / 0.12f, 0.f, 1.f);
			const FVector D = FVector(FMath::Cos(P.Spin), FMath::Sin(P.Spin), Hash(P.Seed, 45) * 2.f - 1.f).GetSafeNormal();
			const FVector Side = FVector::CrossProduct(D, View).GetSafeNormal();
			// L'arrêt net se lit : éclat vif pendant l'élan, puis tenu plus bas
			const FLinearColor Bright = BSVfxMath::WithAlpha(Mix(P.Color, FLinearColor(1.f, 1.f, 1.f), 0.35f), Alpha((P.Age < P.Dash ? 3.4f : 2.f) * Left, 1.f));
			const FLinearColor Dim = BSVfxMath::WithAlpha(P.Color, Alpha(1.6f * Clear, 1.f));
			// Écharde de verre : une arête vive d'une pointe à l'autre, deux flancs qui se perdent
			const FLinearColor Lost = BSVfxMath::WithAlpha(P.Color, 0.f);
			Glow.Tri(P.Pos - D * (S * 1.4f), P.Pos + Side * (S * 0.1f), P.Pos + D * (S * 1.4f), Dim, Lost, Bright, Sharp, Sharp, Sharp);
			Glow.Tri(P.Pos - D * (S * 1.4f), P.Pos + D * (S * 1.4f), P.Pos - Side * (S * 0.16f), Dim, Bright, Lost, Sharp, Sharp, Sharp);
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
			// Trait de métal en fusion : pointe devant, ventre mince, longue queue. L'arête centrale brille, les bords n'ont pas de contour
			const FLinearColor Lost = BSVfxMath::WithAlpha(P.Color, 0.f);
			const float Trace = FMath::Min(FMath::Clamp(Speed * 0.075f, 12.f, 120.f) * FMath::Lerp(1.f, 0.55f, T), 12.f + 1.4f * Speed * P.Age); // jamais derrière le point de contact
			const FVector Tip = P.Pos + Along * static_cast<double>(FMath::Min(Trace * 0.22f, 14.f)), Tail = P.Pos - Along * static_cast<double>(Trace);
			Glow.Tri(Tip, P.Pos - Side * 0.8, Tail, Head, Lost, Lost, Sharp, Sharp, Sharp);
			Glow.Tri(Tip, Tail, P.Pos + Side * 0.8, Head, Lost, Lost, Sharp, Sharp, Sharp);
			continue;
		}
		const float Twinkle = 0.75f + 0.25f * FMath::Sin(P.Age * 23.f + P.Spin);
		const FLinearColor C = BSVfxMath::WithAlpha(P.Color, Alpha(3.f * P.Alpha * Left, Fade * Twinkle));
		const float Grain = Capped(Size, P.Pos, Camera, GrainSpan);
		const FVector Long = Along * FMath::Clamp(Grain * 1.2f + Speed * 0.012f, 1.5f, 26.f);
		const FVector Flank = Side * static_cast<double>(0.45f * Grain / FMath::Max(Size, 0.01f));
		// Braise : un grain vif et sa traîne ; les flancs se perdent, on ne voit pas de losange
		const FLinearColor Lost = BSVfxMath::WithAlpha(P.Color, 0.f);
		Glow.Quad(P.Pos - Long * 1.3, P.Pos + Flank, P.Pos + Long, P.Pos - Flank, Lost, BSVfxMath::WithAlpha(P.Color, C.A * 0.25f), C, BSVfxMath::WithAlpha(P.Color, C.A * 0.25f), Sharp, Sharp, Sharp, Sharp);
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
		const float Near = EyeFade(P.Pos, Camera, P.Size * P.Grow1, P.bLoud);
		// Ni un héros noyé dans la poussière d'un coup de boss : jugée par sa face avant, elle s'éclaircit devant lui et reste pleine autour
		const float Veil = BeforeHero(P.Pos - View * static_cast<double>(Size), 2.f * Size, Camera);
		const FLinearColor Col = BSVfxMath::WithAlpha(P.Color, P.Alpha * FMath::Clamp(T / 0.12f, 0.f, 1.f) * (1.f - T) * Near * Veil * Veil * (P.bLoud ? 1.f : Calm * Quiet(P.Tier, P.Pos)));
		const float V = 10.f * static_cast<float>(1 + P.Seed % 8);
		Dust.Quad(P.Pos - Right - Up, P.Pos + Right - Up, P.Pos + Right + Up, P.Pos - Right + Up, Col, Col, Col, Col,
			FVector2D(0.0, V), FVector2D(1.0, V), FVector2D(1.0, V + 1.f), FVector2D(0.0, V + 1.f));
	}
}

float FBSVfxSim::FlamePack(const FBSVfxTongue& T) const
{
	float Near = 0.f;
	for (const FBSVfxTongue& Other : Tongues)
	{
		if (Other.bFoe || Other.Age < 0.f || Other.Age >= Other.Life || &Other == &T) { continue; }
		const double Gap = FVector(Other.Base.X - T.Base.X, Other.Base.Y - T.Base.Y, 0.0).Size();
		Near += FMath::Clamp(1.f - static_cast<float>(Gap) / 150.f, 0.f, 1.f);
	}
	// Elle-même (l'appel reçoit une copie) compte pour une
	return FMath::Clamp((Near - 1.5f) / 4.f, 0.f, 1.f);
}

float FBSVfxSim::BeforeHero(const FVector& At, float RadiusCm, const FVector& Camera) const
{
	if (!bHeroAt) { return 1.f; }
	const FVector Way(HeroAt.X - Camera.X, HeroAt.Y - Camera.Y, 0.0);
	const double Length = Way.Size();
	if (Length < 1.0) { return 1.f; }
	const FVector Rel(At.X - Camera.X, At.Y - Camera.Y, 0.0);
	const double Along = FVector::DotProduct(Rel, Way) / Length;
	const float Aside = static_cast<float>(FMath::Abs(Rel.X * Way.Y - Rel.Y * Way.X) / Length);
	if (Along <= 0.0 || Along >= Length) { return 1.f; }
	const float Hides = 1.f - BSVfxMath::SmoothStep(40.f, 95.f, Aside - RadiusCm * 0.5f);
	return 1.f - 0.72f * Hides * BSVfxMath::SmoothStep(0.f, 30.f, static_cast<float>(Length - Along));
}

float FBSVfxSim::SolidBeforeHero(const FVector& At, float RadiusCm, const FVector& Camera) const
{
	// Opaque, il ne s'éclaircit pas : il rentre jusqu'à rien devant le héros
	return FMath::Clamp((BeforeHero(At, RadiusCm, Camera) - 0.28f) / 0.72f, 0.f, 1.f);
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
	// Même raison pour des flammes nées côte à côte : chacune rend un peu de sa lumière à ses voisines
	const float Pack = T.bFoe ? 0.f : FlamePack(T);
	const FLinearColor Heart = Mix(T.Ramp.Core, Mix(T.Ramp.Body, T.Ramp.Deep, 0.25f), FMath::Min(Dye * 1.6f + (T.bFoe ? 0.f : 0.42f) + 0.6f * Pack, 1.f));
	const FLinearColor Flesh = Mix(T.Ramp.Body, T.Ramp.Deep, 0.45f * Dye);
	const float Fade = (1.f - SmoothStep(0.55f, 1.f, L)) * Room * EyeFade(T.Base + FVector(0, 0, T.HeightCm * 0.4f), Camera, 0.f, T.bFoe)
		* (T.bFoe ? 1.f : BeforeHero(T.Base, T.RadiusCm, Camera)) * (1.f - 0.45f * Pack);
	constexpr int32 Rows = 8;
	FVector Mid[Rows + 1];
	FVector Half[2][Rows + 1];
	FLinearColor Core[Rows + 1];
	FLinearColor Edge[Rows + 1];
	for (int32 R = 0; R <= Rows; ++R)
	{
		const float V = static_cast<float>(R) / Rows;
		// Balancement qui monte dans la flamme ; deux ondes, sinon toutes les langues dansent ensemble
		const float Sway = (FMath::Sin(T.Age * 11.f - V * 5.f + static_cast<float>(T.Seed)) + 0.5f * FMath::Sin(T.Age * 19.f - V * 9.f + 1.7f * static_cast<float>(T.Seed))) * V * V;
		Mid[R] = T.Base + FVector(0, 0, H * V) + T.Lean * (H * V * V) + Right * (Sway * T.RadiusCm * 0.55f);
		const float W = T.RadiusCm * (V < 0.22f ? FMath::Lerp(0.55f, 1.f, V / 0.22f) : FMath::Pow(1.f - (V - 0.22f) / 0.78f, 0.8f));
		// Les deux bords se creusent chacun à leur rythme : une flamme qui lèche, pas une goutte lisse
		for (int32 B = 0; B < 2; ++B)
		{
			const float Beat = static_cast<float>(T.Seed) * 2.3f + 2.6f * static_cast<float>(B);
			const float Bite = 0.5f + 0.5f * FMath::Sin(V * 12.f - T.Age * 17.f + Beat);
			Half[B][R] = Right * (W * (1.f - 0.62f * SmoothStep(0.12f, 0.6f, V) * Bite));
		}
		const float Detach = SmoothStep((L - 0.45f) * 1.4f - 0.25f, (L - 0.45f) * 1.4f + 0.05f, V);
		const float A = Fade * Detach * (1.f - V * V * 0.55f) * FMath::Lerp(0.12f, 1.f, SmoothStep(0.f, 0.32f, V)) // le pied se fond dans le sol
			* EyeFade(Mid[R], Camera, 0.f, T.bFoe);
		Core[R] = BSVfxMath::WithAlpha(V < 0.45f ? Mix(Heart, Flesh, V / 0.45f) : Mix(Flesh, T.Ramp.Deep, (V - 0.45f) / 0.55f),
			Alpha(T.Energy * (T.bFoe ? FMath::Lerp(1.5f, 0.8f, V) : FMath::Lerp(0.78f, 0.75f, V)), A));
		Edge[R] = BSVfxMath::WithAlpha(T.Ramp.Deep, Alpha(T.Energy * 0.35f, A));
	}
	for (int32 R = 0; R < Rows; ++R)
	{
		const float V0 = static_cast<float>(R) / Rows;
		const float V1 = static_cast<float>(R + 1) / Rows;
		for (int32 S = -1; S <= 1; S += 2)
		{
			const float Sf = static_cast<float>(S);
			Glow.Quad(Mid[R], Mid[R] + Half[(S + 1) / 2][R] * Sf, Mid[R + 1] + Half[(S + 1) / 2][R + 1] * Sf, Mid[R + 1], Core[R], Edge[R], Edge[R + 1], Core[R + 1],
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
		Show *= EyeFade(P[I][1], Camera, B.NearCm, B.bFoe) * (1.f - 0.5f * Yield) * Left;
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
	float Aside = 1.f;
	if (S.bRing)
	{
		const FVector Out = FVector(S.From.X - S.RingAt.X, S.From.Y - S.RingAt.Y, 0.0).GetSafeNormal();
		const FVector ToEye = FVector(Camera.X - S.RingAt.X, Camera.Y - S.RingAt.Y, 0.0).GetSafeNormal();
		Aside = 1.f - SmoothStep(0.8f, 0.94f, static_cast<float>(FVector::DotProduct(Out, ToEye)));
		if (Aside <= 0.f)
		{
			return;
		}
	}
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
			const float Far = EyeFade(Mid[I], Camera, S.NearCm, S.bFoe) * Slim * Aside;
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
	const bool bTells = S.bFoe || S.Omen != 0 || S.bMonument;
	const float Share = S.bSolid && bLastEye ? StoneShare(S, LastEye) * (bTells ? 1.f : SolidBeforeHero(S.Base, S.WidthCm, LastEye)) : 1.f;
	if (Share < 0.03f)
	{
		return;
	}
	const float K = Up * (1.f - Down * Down) * Share;
	const FVector D = S.Dir.GetSafeNormal();
	FVector U, V;
	Basis(D, U, V);
	const float Turn = 2.f * PI * Hash(S.Seed, 70);
	const FVector X = (U * FMath::Cos(Turn) + V * FMath::Sin(Turn)) * (S.WidthCm * 0.5f * Share);
	const FVector Y = (V * FMath::Cos(Turn) - U * FMath::Sin(Turn)) * (S.WidthCm * 0.32f * Share);
	const FVector Tip = D * (S.HeightCm * K);
	if (S.bSolid && !S.Face.IsNearlyZero())
	{
		const FVector Wide = FVector::CrossProduct(D, S.Face).GetSafeNormal();
		const FVector Deep = FVector::CrossProduct(Wide, D).GetSafeNormal();
		const FVector Du = Wide * static_cast<double>(S.WidthCm * 0.5f * Share), Dv = Deep * static_cast<double>(S.ThickCm * 0.5f * Share);
		if (S.bMonument)
		{
			// Gros blocs taillés empilés, décalés d'une assise à l'autre : le grain, les fentes et les bords cassés de la roche, pas une boîte lisse
			const int32 Courses = FMath::Clamp(FMath::RoundToInt(S.HeightCm / 105.f), 1, 4);
			for (int32 I = 0; I < Courses; ++I)
			{
				const float K0 = static_cast<float>(I) / static_cast<float>(Courses);
				const float Slim = FMath::Lerp(1.f, S.TopRatio, K0) * FMath::Lerp(1.f, 1.08f, Hash(S.Seed * 5 + I, 76));
				const float Lit = FMath::Lerp(0.62f, 1.f, static_cast<float>(I + 1) / static_cast<float>(Courses)) * FMath::Lerp(0.86f, 1.1f, Hash(S.Seed * 5 + I, 77));
				const FLinearColor Stone(S.Color.R * Lit, S.Color.G * Lit, S.Color.B * Lit, 1.f);
				const FVector Slide = Du * static_cast<double>(0.16f * (Hash(S.Seed * 5 + I, 78) - 0.5f));
				Block(Solid, S.Base + Tip * static_cast<double>(K0) + Slide, Du * static_cast<double>(Slim), Dv * static_cast<double>(Slim), Tip * static_cast<double>(1.18f / static_cast<float>(Courses)),
					0.99f, Stone, Mix(Stone, FLinearColor(1.f, 1.f, 1.f), 0.1f), S.Seed * 5 + I, S.bFar, bShowBacks ? nullptr : &LastEye);
			}
			return;
		}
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
		const FVector Foot = S.Base - D * static_cast<double>(FMath::Clamp(S.HeightCm * Share * 0.16f, 6.f, 22.f)), Shoulder = Tip * static_cast<double>(Snap) + Slip;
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
	const float Seen = bLastEye ? EyeFade(S.Base + Tip * 0.5, LastEye, 0.f, S.bFoe || S.Omen != 0) : 1.f;
	if (Seen <= 0.f) { return; }
	const FVector P[4] = {S.Base - X * 0.55, S.Base - Y * 0.55, S.Base + X * 0.55, S.Base + Y * 0.55}; // élancé : large, il redevenait un triangle
	const FLinearColor Low = BSVfxMath::WithAlpha(S.Color, Alpha(S.Energy * 0.25f, K * Seen));
	const FLinearColor Lit = BSVfxMath::WithAlpha(Mix(S.Color, FLinearColor(1.f, 1.f, 1.f), 0.5f), Alpha(S.Energy, K * Seen));
	const FLinearColor Dim = BSVfxMath::WithAlpha(S.Color, Alpha(S.Energy * 0.3f, K * Seen));
	for (int32 I = 0; I < 4; ++I)
	{
		// Une arête sur deux porte la lumière, l'autre se perd ; la pointe s'effile dans le noir : un cristal traversé, pas un aplat
		Glow.Tri(P[I], P[(I + 1) % 4], S.Base + Tip, I % 2 == 0 ? Low : Lit, I % 2 == 0 ? Lit : Low, Dim, Sharp, Sharp, Sharp);
	}
}

void FBSVfxSim::BuildWave(const FBSVfxWave& W, FBSVfxMesh& Glow) const
{
	using namespace BSVfxSimDetail;
	const float R = W.Radius();
	const float HalfW = W.WidthCm * 0.5f;
	const float Power = W.Strength();
	if (R < 1.f || Power <= 0.01f)
	{
		return;
	}
	// Le sol du lieu saute au passage du coup : ses dalles sont ancrées au monde, le front les arrache une à une, puis
	// elles retombent derrière lui. Rien ne glisse sur le sol, aucun anneau ne grandit.
	FBSGroundShape Band;
	Band.Center = W.Center;
	Band.Along = Band.Across = R + HalfW;
	Band.InnerCm = FMath::Max(R - HalfW, 0.f);
	TArray<BSBrokenGround::FPiece> Pieces;
	BSBrokenGround::Pieces(Band, Pieces, W.SideCm, FBSVfxWave::SlabOverCm);
	FBSVfxMesh& Rock = Glow.Stone ? *Glow.Stone : Glow;
	// Effets réduits : la même bande au même endroit, sans pan qui bondit ni front qui flambe
	const bool bCalm = BSBrokenGround::IsCalm();
	const FLinearColor Hot = Mix(W.Look.Ember, W.Look.Flash, bCalm ? 0.f : 0.12f);
	const float Warm = bCalm ? 0.34f : FMath::Clamp(0.42f + 0.1f * W.Look.EmberEnergy, 0.42f, 0.85f);
	const float Tint = FMath::Lerp(0.03f, 0.6f, BSBrokenGround::Stone().Day);
	for (const BSBrokenGround::FPiece& Piece : Pieces)
	{
		const FVector2D H = Piece.Heart();
		const FVector Out = FVector(H.X - W.Center.X, H.Y - W.Center.Y, 0.0);
		const float Far = static_cast<float>(Out.Size());
		const float Across = FMath::Clamp((Far - R) / HalfW, -1.f, 1.f);
		const float Lane = W.Lane(FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(Out.Y, Out.X))));
		// Des pans entiers se dressent, entre eux un remous bas ; partout la bande reste levée, puisqu'elle blesse partout
		const float Luck = Hash(Piece.Id, 82);
		const float Pile = FMath::Clamp(Lane, 0.f, 1.f);
		const float Pan = bCalm ? FMath::Lerp(0.35f, 0.6f, Luck) : Luck > 0.8f ? FMath::Lerp(0.8f, 1.45f, Pile) : FMath::Lerp(0.22f, 0.95f, Pile) * FMath::Lerp(0.3f, 1.2f, Luck);
		const float Leap = Across > 0.f ? FMath::Lerp(1.f, 0.72f, Across * Across) : FMath::Lerp(1.f, 0.34f, -Across);
		const float Rise = FMath::Max(W.CrestCm * W.Look.HeightMult * Power * Pan * Leap, 10.f * Power);
		const float Turn = (Hash(Piece.Id, 84) - 0.5f) * 130.f;
		const FVector Up = Yaw(Far > 1.f ? Out / static_cast<double>(Far) : FVector(1, 0, 0), Turn);
		double Z[BSBrokenGround::FPiece::Max];
		for (int32 I = 0; I < Piece.Num; ++I) { Z[I] = W.Center.Z; }
		// Le front brûle, la traîne refroidit ; les pans bas restent presque froids : pas de trait de feu continu
		const float Heat = Warm * Power * (Across > 0.f ? 1.f : FMath::Lerp(1.f, 0.35f, -Across)) * FMath::Lerp(0.4f, 1.f, Hash(Piece.Id, 88)) * FMath::Lerp(0.5f, 1.f, FMath::Max(Pile, Luck > 0.8f ? 1.f : 0.f));
		// Une dalle sur deux reste de pierre nue et à peine tiède : le front est un sol qui saute, pas un ruban peint
		const float Paint = BSBrokenGround::PaintOf(Piece.Id, 0.52f);
		BSBrokenGround::Slab(Piece, Z, FVector2D(Up.X, Up.Y), Rise, Heat * (Paint < 0.3f ? 0.45f : 1.f), Hot, Tint * Paint, Waves.Num() > 4 || Pieces.Num() > 260 ? 1 : 0, Rock);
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
	struct FPoint { FVector At = FVector::ZeroVector; FLinearColor Hot = FLinearColor(0.f, 0.f, 0.f); };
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
		const float Far = EyeFade(T.Points[I].At, Camera, T.NearCm, false);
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
