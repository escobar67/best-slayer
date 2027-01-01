#include "Bosses/BSBossExecution.h"

#include "Bosses/BSBossLogic.h"

void FBSBossExecutionConfig::Load(const FBSFlatJson& Bosses, TArray<FString>& OutErrors)
{
	*this = FBSBossExecutionConfig();
	const FString Root(TEXT("execution"));
	if (!Bosses.HasObject(Root))
	{
		return;
	}
	const int32 Before = OutErrors.Num();
	const FBSFlatReader R(Bosses, TEXT("bosses.json"), OutErrors);
	const auto At = [&Root](const TCHAR* Field) { return Root + TEXT(".") + Field; };
	ArmS = R.Num(At(TEXT("arm_s")));
	HealthShare = R.Num(At(TEXT("health_share")));
	RecoilM = R.Num(At(TEXT("recoil_m")));
	RecoilS = R.Num(At(TEXT("recoil_s")));
	AfterS = R.Num(At(TEXT("after_s")));
	SlowPace = FMath::Clamp(R.Num(At(TEXT("slow.pace"))), 0.05f, 1.f);
	SlowS = R.Num(At(TEXT("slow.real_s")));
	CloseM = R.Num(At(TEXT("camera.close_m")));
	CloseFovDeg = R.Num(At(TEXT("camera.fov_deg")));
	CloseInS = R.Num(At(TEXT("camera.in_s")));
	CloseOutS = R.Num(At(TEXT("camera.out_s")));
	HeroKeepM = R.Num(At(TEXT("camera.hero_keep_m")));
	HeroScreen = R.Num(At(TEXT("camera.hero_screen")));
	Trauma = R.Num(At(TEXT("trauma")));
	RushSound = Bosses.TextOr(At(TEXT("sounds.rush")), FString());
	BlowSounds = Bosses.Texts(At(TEXT("sounds.blow")));
	for (const FString& Tag : Bosses.Texts(At(TEXT("tags")))) { Tags.Add(FName(*Tag)); }
	const TCHAR* const Ids[] = {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")};
	for (const TCHAR* Id : Ids)
	{
		const FString Hero = At(TEXT("heroes.")) + Id + TEXT(".");
		FBSExecutionGesture G;
		G.Clip = Bosses.TextOr(At(TEXT("clip")), FString());
		G.Fallback = Bosses.TextOr(Hero + TEXT("fallback"), FString());
		G.ReachM = R.Num(Hero + TEXT("reach_m"));
		G.StandM = R.Num(Hero + TEXT("stand_m"));
		G.RushS = R.Num(Hero + TEXT("rush_s"));
		G.BlowS = R.Num(Hero + TEXT("blow_s"));
		G.EndS = R.Num(Hero + TEXT("end_s"));
		G.ClipHitShare = FMath::Clamp(R.Opt(Hero + TEXT("clip_hit_share"), G.ClipHitShare), 0.05f, 0.95f);
		if (G.Fallback.IsEmpty()) { OutErrors.Add(FString(TEXT("bosses.json > ")) + Hero + TEXT("fallback")); }
		Heroes.Add(FName(Id), G);
	}
	if (Tags.Num() == 0) { OutErrors.Add(FString(TEXT("bosses.json > execution.tags"))); }
	if (OutErrors.Num() > Before) { Heroes.Reset(); }
}

float FBSBossExecutionConfig::RealSeconds(FName HeroId, bool bSlowed) const
{
	const FBSExecutionGesture* G = Of(HeroId);
	return G ? G->EndS + (bSlowed ? SlowS * (1.f - SlowPace) : 0.f) : 0.f;
}

FString FBSBossExecutionConfig::ClipFor(FName HeroId, const TFunction<bool(const FString&)>& Has) const
{
	const FBSExecutionGesture* G = Of(HeroId);
	return !G ? FString() : !G->Clip.IsEmpty() && Has(G->Clip) ? G->Clip : G->Fallback;
}

float FBSBossExecutionConfig::CloseUp(float AgeS, float BlowS, float EndS) const
{
	if (AgeS <= 0.f || AgeS >= EndS) { return 0.f; }
	// Serré pour le coup, puis rendu avant la fin : le joueur retrouve sa caméra en même temps que ses mains
	const float In = FMath::Clamp((AgeS - (BlowS - CloseInS)) / FMath::Max(CloseInS, 0.01f), 0.f, 1.f);
	const float Out = FMath::Clamp((EndS - AgeS) / FMath::Max(CloseOutS, 0.01f), 0.f, 1.f);
	const float K = FMath::Min(In, Out);
	return K * K * (3.f - 2.f * K);
}

void FBSBossExecution::StunBegan(const FBSBossExecutionConfig& Config)
{
	Step = EBSExecutionStep::None;
	bPending = Config.IsOn();
	ArmTicks = BSBossRules::ToTicks(Config.ArmS);
	Ticks = 0;
}

bool FBSBossExecution::Accepts(const FBSBossExecutionConfig& Config, FName HeroId, FName Tag, float GapM) const
{
	const FBSExecutionGesture* G = Config.Of(HeroId);
	return Step == EBSExecutionStep::Open && G && GapM <= G->ReachM && Config.Tags.Contains(Tag);
}

bool FBSBossExecution::Begin(const FBSBossExecutionConfig& Config, FName HeroId)
{
	const FBSExecutionGesture* G = Config.Of(HeroId);
	if (Step != EBSExecutionStep::Open || !G)
	{
		return false;
	}
	Step = EBSExecutionStep::Rush;
	Ticks = 0;
	BlowTicks = FMath::Max(BSBossRules::ToTicks(G->BlowS), 1);
	EndTicks = FMath::Max(BSBossRules::ToTicks(G->EndS), BlowTicks + 1);
	return true;
}

EBSExecutionBeat FBSBossExecution::Tick()
{
	if (Step == EBSExecutionStep::None && bPending)
	{
		if (++Ticks < ArmTicks) { return EBSExecutionBeat::None; }
		bPending = false;
		Step = EBSExecutionStep::Open;
		return EBSExecutionBeat::Opened;
	}
	if (!IsPlaying())
	{
		return EBSExecutionBeat::None;
	}
	++Ticks;
	if (Step == EBSExecutionStep::Rush && Ticks >= BlowTicks)
	{
		Step = EBSExecutionStep::Struck;
		return EBSExecutionBeat::Blow;
	}
	if (Step == EBSExecutionStep::Struck && Ticks >= EndTicks)
	{
		Step = EBSExecutionStep::Done;
		return EBSExecutionBeat::Over;
	}
	return EBSExecutionBeat::None;
}

bool FBSBossExecution::Cancel()
{
	const bool bWas = IsPlaying();
	bPending = false;
	if (bWas) { Step = Step == EBSExecutionStep::Struck ? EBSExecutionStep::Done : EBSExecutionStep::Cancelled; }
	else if (Step == EBSExecutionStep::Open) { Step = EBSExecutionStep::None; }
	return bWas;
}

void FBSBossExecution::StunEnded()
{
	bPending = false;
	if (!IsPlaying()) { Step = EBSExecutionStep::None; }
}
