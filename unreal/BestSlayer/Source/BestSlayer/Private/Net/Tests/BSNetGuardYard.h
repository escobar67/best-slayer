#pragma once

#include "Hero/Breche/BSBrecheKit.h"

namespace BSNetGuardYard
{
	/** Un seul ennemi, étourdi par une garde parfaite. */
	class FYard : public IBSBrecheWorld
	{
	public:
		static constexpr uint64 Foe = 1;
		float StunS = 0.f;

		virtual FVector ClipPath(const FVector&, const FVector& To) const override { return To; }
		virtual bool HasClearLineTo(const FVector&, const FVector&, uint64) const override { return true; }
		virtual FVector FloorPoint(const FVector& P) const override { return FVector(P.X, P.Y, 0.0); }
		virtual void QueryDisc(const FVector&, float, TArray<uint64>&) const override {}
		virtual void QuerySweep(const FVector&, const FVector&, float, TArray<uint64>&) const override {}
		virtual void QueryWedge(const FVector&, const FVector&, float, float, TArray<uint64>&) const override {}
		virtual void QueryBox(const FVector&, const FVector&, float, float, TArray<uint64>&) const override {}
		virtual bool TargetFeet(uint64, FVector& Out) const override { Out = FVector(3.0, 0.0, 0.0); return true; }
		virtual bool TargetCenter(uint64, FVector& Out) const override { Out = FVector(3.0, 0.0, 0.9); return true; }
		virtual bool IsAlive(uint64) const override { return true; }
		virtual bool IsWindingUp(uint64) const override { return false; }
		virtual bool InterruptWindup(uint64) override { return false; }
		virtual FBSKitHitResult ApplyHit(uint64, const FBSKitHit&) override { return FBSKitHitResult(); }
		virtual void Stun(uint64, float Seconds) override { StunS = Seconds; }
		virtual void PullToward(uint64, const FVector&, float) override {}
		virtual void QueryProjectiles(const FVector&, const FVector&, float, TArray<uint64>&) const override {}
		virtual bool ReflectProjectile(uint64, const FVector&) override { return false; }
		virtual int32 BlockProjectilesInBox(const FVector&, const FVector&, float, float) override { return 0; }
		virtual FVector MoveHero(const FVector& Delta) override { return Delta; }
		virtual float RandomUnit() override { return 0.5f; }
	};
}
