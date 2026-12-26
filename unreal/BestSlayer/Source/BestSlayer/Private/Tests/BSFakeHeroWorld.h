#pragma once

// Faux monde des tests des héros du roster (Sévère, Demain-9, Brèche) : sol plat à Z = 0, un mur facultatif, cibles =
// cylindres. Mêmes formes de coup que le vrai monde (BSHitGeometry). Journal des coups reçus par chaque cible.

#include "CoreMinimal.h"
#include "Combat/BSHitGeometry.h"
#include "Hero/Common/BSHeroWorld.h"

/** TBase : IBSHeroWorld, ou un monde plus large (celui de Brèche). */
template <typename TBase>
class TBSFakeHeroWorld : public TBase
{
public:
	struct FTarget
	{
		uint64 Id = 0;
		FVector Feet = FVector(0, 0, 0);
		float Radius = 0.4f;
		float Height = 1.8f;
		float Health = 1e6f;
		bool bWindingUp = false;
	};
	struct FOrb
	{
		uint64 Id = 0;
		FVector Pos = FVector(0, 0, 0);
		bool bReflected = false;
		FVector ReflectDir = FVector(0, 0, 0);
	};
	struct FLog
	{
		uint64 Target = 0;
		FBSKitHit Hit;
	};

	TArray<FTarget> Targets;
	TArray<FOrb> Orbs;
	TArray<FLog> Log;
	/** Mur : tout ce qui passe X = WallX est arrêté 0,08 m avant (comme `_clip_path`). */
	bool bWall = false;
	float WallX = 0.f;
	/** Critique imposé (les tests ne dépendent d'aucun hasard). */
	bool bCrit = false;

	uint64 AddTarget(const FVector& At, float Health = 1e6f)
	{
		FTarget T;
		T.Id = static_cast<uint64>(Targets.Num() + 1);
		T.Feet = At;
		T.Health = Health;
		Targets.Add(T);
		return T.Id;
	}
	FTarget* Find(uint64 Id)
	{
		for (FTarget& T : Targets) { if (T.Id == Id) { return &T; } }
		return nullptr;
	}
	const FTarget* Find(uint64 Id) const
	{
		for (const FTarget& T : Targets) { if (T.Id == Id) { return &T; } }
		return nullptr;
	}
	/** Coups reçus avec cette étiquette (par toutes les cibles, ou par Only). */
	int32 CountTag(const FString& Tag, uint64 Only = 0) const
	{
		int32 N = 0;
		for (const FLog& L : Log) { N += L.Hit.Tag == Tag && (Only == 0 || L.Target == Only) ? 1 : 0; }
		return N;
	}
	/** Premier coup portant cette étiquette (coup vide si aucun). */
	FBSKitHit FirstTag(const FString& Tag) const
	{
		for (const FLog& L : Log) { if (L.Hit.Tag == Tag) { return L.Hit; } }
		return FBSKitHit();
	}

	virtual FVector ClipPath(const FVector& From, const FVector& To) const override
	{
		if (!bWall || (From.X - WallX) * (To.X - WallX) >= 0.0)
		{
			return To;
		}
		const double T = (WallX - From.X) / (To.X - From.X);
		return From + (To - From) * T - (To - From).GetSafeNormal() * 0.08;
	}
	virtual FVector FloorPoint(const FVector& P) const override
	{
		return P.Z > -0.5 && P.Z < 6.0 ? FVector(P.X, P.Y, 0.0) : P;
	}
	virtual FVector FloorPointWithin(const FVector& P, float Depth) const override
	{
		return P.Z > -0.5 && P.Z < Depth ? FVector(P.X, P.Y, 0.0) : P;
	}
	virtual void QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const override
	{
		Collect(CenterFeet, Out, [&](const FTarget& T) { return BSHitGeometry::DiscHits(CenterFeet, Radius, 2.4f, T.Feet, T.Radius, T.Height); });
	}
	virtual void QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override
	{
		Collect(From, Out, [&](const FTarget& T) { return BSHitGeometry::SweepHits(From, To, Radius, T.Feet, T.Radius, T.Height); });
	}
	virtual void QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const override
	{
		Collect(OriginFeet, Out, [&](const FTarget& T)
		{
			return BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, -0.4f, 2.2f, T.Feet, T.Radius, T.Height);
		});
	}
	virtual void QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const override
	{
		const FVector Side(-Dir.Y, Dir.X, 0.0);
		Collect(OriginFeet, Out, [&](const FTarget& T)
		{
			const FVector D = T.Feet - OriginFeet;
			const double Along = FVector::DotProduct(D, Dir);
			const double Across = FMath::Abs(FVector::DotProduct(D, Side));
			return Along >= -T.Radius && Along <= Length + T.Radius && Across <= HalfWidth + T.Radius;
		});
	}
	virtual bool TargetFeet(uint64 Id, FVector& OutFeet) const override
	{
		const FTarget* T = Find(Id);
		if (T == nullptr) { return false; }
		OutFeet = T->Feet;
		return true;
	}
	virtual bool TargetCenter(uint64 Id, FVector& OutCenter) const override
	{
		const FTarget* T = Find(Id);
		if (T == nullptr) { return false; }
		OutCenter = T->Feet + FVector(0, 0, T->Height * 0.5);
		return true;
	}
	virtual bool IsAlive(uint64 Id) const override
	{
		const FTarget* T = Find(Id);
		return T != nullptr && T->Health > 0.f;
	}
	virtual bool IsWindingUp(uint64 Id) const override
	{
		const FTarget* T = Find(Id);
		return T != nullptr && T->bWindingUp;
	}
	virtual bool InterruptWindup(uint64 Id) override
	{
		FTarget* T = Find(Id);
		if (T == nullptr || !T->bWindingUp) { return false; }
		T->bWindingUp = false;
		return true;
	}
	virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) override
	{
		FBSKitHitResult R;
		FTarget* T = Find(Id);
		if (T == nullptr || T->Health <= 0.f) { return R; }
		FLog L;
		L.Target = Id;
		L.Hit = Hit;
		Log.Add(L);
		R.bCrit = bCrit && Hit.bCanCrit;
		R.Final = FMath::Max(FMath::RoundToInt(Hit.Damage), 1);
		R.bInterrupted = T->bWindingUp && Hit.Knockback > 0.f;
		T->bWindingUp = T->bWindingUp && !R.bInterrupted;
		T->Health -= static_cast<float>(R.Final);
		R.bKilled = T->Health <= 0.f;
		return R;
	}
	virtual void Stun(uint64 Id, float Seconds) override {}
	virtual void PullToward(uint64 Id, const FVector& Center, float Strength) override {}
	virtual void QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override
	{
		Out.Reset();
		for (const FOrb& O : Orbs)
		{
			if (!O.bReflected && BSHitGeometry::SweepHits(From, To, Radius, O.Pos - FVector(0, 0, 0.2), 0.2f, 0.4f)) { Out.Add(O.Id); }
		}
	}
	virtual bool ReflectProjectile(uint64 Id, const FVector& Dir) override
	{
		for (FOrb& O : Orbs)
		{
			if (O.Id == Id && !O.bReflected)
			{
				O.bReflected = true;
				O.ReflectDir = Dir;
				return true;
			}
		}
		return false;
	}
	virtual int32 BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness) override { return 0; }
	/** Déplacement sec (Aller-retour) : le banc qui laisse marcher son héros (bHeroWalks) donne ses pieds et les relit après. */
	bool bHeroWalks = false;
	FVector HeroAt = FVector(0, 0, 0);
	virtual FVector MoveHero(const FVector& Delta) override
	{
		if (!bHeroWalks) { return Delta; }
		HeroAt = HeroAt + Delta;
		return HeroAt;
	}
	virtual float RandomUnit() override { return 0.5f; }

private:
	/** Cibles vivantes triées par distance au point de départ, puis identifiant (contrat de IBSHeroWorld). */
	template <typename TPred>
	void Collect(const FVector& Origin, TArray<uint64>& Out, TPred Pred) const
	{
		struct FEntry
		{
			uint64 Id;
			double Dist;
		};
		TArray<FEntry> Found;
		for (const FTarget& T : Targets)
		{
			if (T.Health > 0.f && Pred(T)) { Found.Add({T.Id, (T.Feet - Origin).SizeSquared()}); }
		}
		Found.Sort([](const FEntry& A, const FEntry& B) { return A.Dist != B.Dist ? A.Dist < B.Dist : A.Id < B.Id; });
		Out.Reset();
		for (const FEntry& E : Found) { Out.Add(E.Id); }
	}
};

using FBSFakeHeroWorld = TBSFakeHeroWorld<IBSHeroWorld>;
