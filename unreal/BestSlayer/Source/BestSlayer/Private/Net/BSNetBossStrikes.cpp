#include "Net/BSNetBossStrikes.h"

#include "Net/BSNetSpace.h"
#include "Vfx/BSVfxWorld.h"

namespace BSNetBossStrikesImpl
{
	int32 Depth = 0;

	float ToM(float Cm) { return static_cast<float>(Cm / BSNetSpace::CmPerM); }
	float ToUnits(float M) { return static_cast<float>(M * BSNetSpace::CmPerM); }
}

BSNetBossStrikes::FOnStrike& BSNetBossStrikes::OnStrike()
{
	static FOnStrike Delegate;
	return Delegate;
}

BSNetBossStrikes::FTell::FTell(const FStrike& Strike)
{
	if (BSNetBossStrikesImpl::Depth++ == 0 && Strike.Boss)
	{
		OnStrike().Broadcast(Strike);
	}
}

BSNetBossStrikes::FTell::~FTell()
{
	--BSNetBossStrikesImpl::Depth;
}

FBSNetStrike BSNetBossStrikes::ToNet(const FStrike& Strike, int32 BossId)
{
	FBSNetStrike Out;
	Out.Boss = BossId;
	Out.Kind = Strike.Kind;
	Out.Feel = Strike.Feel.IsNone() ? FString() : Strike.Feel.ToString();
	Out.At = BSNetSpace::ToNet(Strike.At);
	Out.SizeA = BSNetBossStrikesImpl::ToM(Strike.SizeA);
	Out.SizeB = BSNetBossStrikesImpl::ToM(Strike.SizeB);
	Out.SizeC = BSNetBossStrikesImpl::ToM(Strike.SizeC);
	Out.Seconds = Strike.Seconds;
	for (const FVector& Dir : Strike.Dirs)
	{
		if (Out.Dirs.Num() < FBSNetStrike::MaxDirs) { Out.Dirs.Add(BSNetSpace::DirToNet(Dir.GetSafeNormal())); }
	}
	return Out;
}

void BSNetBossStrikes::Replay(const ABSBossBase& Boss, const FBSNetStrike& Strike)
{
	const FName Feel = Strike.Feel.IsEmpty() ? NAME_None : FName(*Strike.Feel);
	const FVector At = BSNetSpace::ToCm(Strike.At);
	const float A = BSNetBossStrikesImpl::ToUnits(Strike.SizeA);
	const float B = BSNetBossStrikesImpl::ToUnits(Strike.SizeB);
	const float C = BSNetBossStrikesImpl::ToUnits(Strike.SizeC);
	TArray<FVector> Dirs;
	for (const FVector& Dir : Strike.Dirs) { Dirs.Add(BSNetSpace::DirToUnreal(Dir)); }
	const FVector Way = Dirs.Num() > 0 ? Dirs[0] : FVector::ForwardVector;
	switch (Strike.Kind)
	{
	case EBSNetStrike::Impact: ABSVfxWorld::BossImpact(&Boss, Feel, At, A, B); return;
	case EBSNetStrike::Feel: ABSVfxWorld::BossFeel(&Boss, Feel, At); return;
	case EBSNetStrike::Furnace: ABSVfxWorld::Furnace(&Boss, Dirs, A, B, C, Strike.Seconds); return;
	case EBSNetStrike::FurnaceEnd: ABSVfxWorld::FurnaceEnd(&Boss); return;
	case EBSNetStrike::RamStart: ABSVfxWorld::RamStart(&Boss, Way); return;
	case EBSNetStrike::RamCrash: ABSVfxWorld::RamCrash(&Boss, At, Way); return;
	case EBSNetStrike::Press: ABSVfxWorld::PressSlam(&Boss, At, Way, A, B, Feel.IsNone() ? FName(TEXT("press")) : Feel); return;
	case EBSNetStrike::Sectors: ABSVfxWorld::BossSectors(&Boss, Feel, At, Dirs, A, B); return; // B : largeur en degrés
	default: return;
	}
}
