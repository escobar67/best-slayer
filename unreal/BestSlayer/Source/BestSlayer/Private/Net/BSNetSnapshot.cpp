#include "Net/BSNetSnapshot.h"
#include "Net/BSNetWire.h"

namespace BSNetSnapshotCodec
{
	int32 HpQ(double Ratio)
	{
		return BSNetWire::Q16(Ratio, 0.0, 1.0);
	}

	TArray<uint8> Encode(const FBSNetSnapshot& Snap, const FVector& Lo, const FVector& Hi)
	{
		const int32 HeroNum = FMath::Min(Snap.Heroes.Num(), MaxHeroes);
		const int32 EntityNum = FMath::Min(Snap.Entities.Num(), MaxEntities(HeroNum));
		FBSNetWriter W;
		W.U32(Snap.Tick);
		W.U8(Snap.bHasHash ? 1 : 0);
		W.U8(HeroNum);
		W.U16(EntityNum);
		W.U32(Snap.bHasHash ? Snap.Hash : 0u);
		for (int32 I = 0; I < HeroNum; ++I)
		{
			const FBSNetHeroState& H = Snap.Heroes[I];
			W.U8(FMath::Clamp(H.Slot, 0, 255));
			W.VecQ(H.Pos, Lo, Hi);
			W.U16(BSNetWire::Q16(BSNetWire::PosMod(H.Yaw, BSNetWire::TwoPi), 0.0, BSNetWire::TwoPi));
			W.U16(BSNetWire::RoundAway(FMath::Clamp(H.Hp, 0.f, 65535.f)));
			W.U16(BSNetWire::RoundAway(FMath::Clamp(H.HpMax, 0.f, 65535.f)));
			W.U8(H.Flags);
			W.U8(BSNetWire::Q8(H.Ult));
			W.U8(BSNetWire::Q8(H.DashCd));
			W.U8(BSNetWire::Q8(H.SkillCd));
			W.U8(0);
			W.U16(0);
		}
		for (int32 I = 0; I < EntityNum; ++I)
		{
			const FBSNetEntityState& En = Snap.Entities[I];
			W.U16(En.Id);
			W.VecQ(En.Pos, Lo, Hi);
			W.U8(static_cast<int32>(BSNetWire::PosMod(BSNetWire::Finite(En.Yaw) ? En.Yaw : 0.0, BSNetWire::TwoPi) / BSNetWire::TwoPi * 256.0));
			W.U16(HpQ(En.HpRatio));
			W.U8(En.State);
		}
		return W.Bytes;
	}

	bool Decode(const TArray<uint8>& Bytes, const FVector& Lo, const FVector& Hi, FBSNetSnapshot& Out)
	{
		if (Bytes.Num() < HeaderBytes || Bytes.Num() > MaxBytes)
		{
			return false;
		}
		FBSNetReader R(Bytes);
		FBSNetSnapshot Snap;
		Snap.Tick = R.U32();
		Snap.bHasHash = (R.U8() & 1) != 0;
		const int32 HeroNum = R.U8();
		const int32 EntityNum = R.U16();
		Snap.Hash = R.U32();
		if (HeroNum > MaxHeroes || Bytes.Num() != HeaderBytes + HeroNum * HeroBytes + EntityNum * EntityBytes)
		{
			return false;
		}
		for (int32 I = 0; I < HeroNum; ++I)
		{
			FBSNetHeroState H;
			H.Slot = R.U8();
			H.Pos = R.VecQ(Lo, Hi);
			H.Yaw = BSNetWire::DQ16(R.U16(), 0.0, BSNetWire::TwoPi);
			H.Hp = static_cast<float>(R.U16());
			H.HpMax = static_cast<float>(R.U16());
			H.Flags = R.U8();
			H.Ult = static_cast<float>(R.U8()) / 255.f;
			H.DashCd = static_cast<float>(R.U8()) / 255.f;
			H.SkillCd = static_cast<float>(R.U8()) / 255.f;
			R.U8();
			R.U16();
			Snap.Heroes.Add(H);
		}
		for (int32 I = 0; I < EntityNum; ++I)
		{
			FBSNetEntityState En;
			En.Id = R.U16();
			En.Pos = R.VecQ(Lo, Hi);
			En.Yaw = static_cast<double>(R.U8()) / 256.0 * BSNetWire::TwoPi;
			En.HpQ = R.U16();
			En.HpRatio = static_cast<float>(En.HpQ) / 65535.f;
			En.State = R.U8();
			Snap.Entities.Add(En);
		}
		if (!R.Done())
		{
			return false;
		}
		Out = Snap;
		return true;
	}

	uint32 HashOf(const TArray<FBSNetEntityState>& Entities)
	{
		struct FPair { int32 Id; int32 Hp; };
		TArray<FPair> Pairs;
		for (const FBSNetEntityState& En : Entities)
		{
			Pairs.Add(FPair{ En.Id & 0xFFFF, HpQ(En.HpRatio) });
		}
		Pairs.Sort([](const FPair& A, const FPair& B) { return A.Id < B.Id; });
		uint32 H = 2166136261u;
		const auto Mix = [&H](int32 V)
		{
			H = (H ^ static_cast<uint32>(V & 0xFF)) * 16777619u;
			H = (H ^ static_cast<uint32>((V >> 8) & 0xFF)) * 16777619u;
		};
		for (const FPair& P : Pairs)
		{
			Mix(P.Id);
			Mix(P.Hp);
		}
		return H;
	}
}
