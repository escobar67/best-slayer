#include "Items/BSItemFeed.h"

namespace BSItemFeedDetail
{
	/** Avancée du point d'impact annoncé par une ruée (m, `hero_rush.gd`). */
	constexpr double RushReach = 1.2;
}

FBSItemFeedRules FBSItemFeedRules::ForHero(const FString& HeroId)
{
	FBSItemFeedRules R;
	if (HeroId == TEXT("fantassin"))
	{
		R.Grouped = {TEXT("combo"), TEXT("finisher"), TEXT("moulinet")};
		R.Rush = {TEXT("dash_attack"), TEXT("estoc_charge")};
	}
	else if (HeroId == TEXT("demain_9"))
	{
		R.Grouped = {TEXT("combo"), TEXT("finisher")};
		R.Rush = {TEXT("dash_attack"), TEXT("elan")};
	}
	else if (HeroId == TEXT("severe"))
	{
		R.Each = {TEXT("combo"), TEXT("finisher")};
		R.Rush = {TEXT("dash_attack")};
	}
	else if (HeroId == TEXT("breche"))
	{
		R.bEachByDefault = true;
		R.Excluded = {TEXT("remparts"), TEXT("remparts_charges"), TEXT("citadelle"), TEXT("unique_guard_burst"),
			TEXT("poussee"), TEXT("plunge"), TEXT("faille_ligne"), TEXT("ancre_rempart")};
	}
	return R;
}

void FBSItemFeed::NoteHit(uint64 TargetId, const FVector& Feet, const FString& Tag, int32 Final, bool bKilled, int32 Blow)
{
	if (Final <= 0)
	{
		return;
	}
	FNote N;
	N.Id = TargetId;
	N.Feet = Feet;
	N.Tag = Tag;
	N.Final = Final;
	N.bKilled = bKilled;
	N.Blow = Blow;
	Notes.Add(N);
}

void FBSItemFeed::NoteKill(uint64 TargetId, const FVector& Feet, const FString& Tag)
{
	FNote N;
	N.Id = TargetId;
	N.Feet = Feet;
	N.Tag = Tag;
	Kills.Add(N);
}

void FBSItemFeed::NoteFinisher(const FVector& Center, bool bAddToHits)
{
	FBlast B;
	B.Center = Center;
	B.bAddToHits = bAddToHits;
	Finishers.Add(B);
}

void FBSItemFeed::RunAttacks(const TArray<FNote>& Hits, const TArray<FBlast>& Blasts, const FBSItemFeedFrame& Frame)
{
	int32 Melee = 0;
	int32 Rush = 0;
	int32 MeleeBlow = FBSItemEffects::NotABlow; // l'explosion du finisher seule ne vaut pas une frappe
	int32 RushBlow = 0;
	FVector MeleeAt(0, 0, 0);
	for (const FBlast& B : Blasts)
	{
		const int32 Blown = Effects->OnFinisher(B.Center);
		if (B.bAddToHits && Blown > 0)
		{
			Melee += Blown;
			MeleeAt = B.Center;
		}
	}
	bool bMeleeSeen = false;
	for (const FNote& N : Hits)
	{
		if (FBSItemEffects::IsEffectTag(N.Tag))
		{
			continue;
		}
		if (Rules.Grouped.Contains(N.Tag))
		{
			if (!bMeleeSeen)
			{
				MeleeAt = N.Feet;
				MeleeBlow = N.Blow;
			}
			bMeleeSeen = true;
			++Melee;
		}
		else if (Rules.Rush.Contains(N.Tag))
		{
			++Rush;
			RushBlow = N.Blow;
		}
		else if (Rules.bEachByDefault ? !Rules.Excluded.Contains(N.Tag) : Rules.Each.Contains(N.Tag))
		{
			Effects->OnAttackHits(1, N.Feet, false, N.Blow);
		}
	}
	if (Melee > 0) { Effects->OnAttackHits(Melee, MeleeAt, false, MeleeBlow); }
	if (Rush > 0) { Effects->OnAttackHits(Rush, Frame.Feet + Frame.AttackDir * BSItemFeedDetail::RushReach, true, RushBlow); }
}

void FBSItemFeed::Advance(const FBSItemFeedFrame& Frame)
{
	// Tout ce qui est noté d'ici la fin (coups des effets) sera lu à la prochaine image
	const TArray<FNote> Hits = Notes;
	const TArray<FNote> Late = Kills;
	const TArray<FBlast> Blasts = Finishers;
	Notes.Reset();
	Kills.Reset();
	Finishers.Reset();
	const bool bSkill = bRecast || (bStarted && Frame.SkillLeft > LastSkillLeft + 1e-3f);
	const bool bDashStart = Frame.bDashing && !bWasDashing;
	const bool bDashEnd = !Frame.bDashing && bWasDashing && !Frame.bLunging;
	if (bDashStart) { DashFrom = bStarted ? LastFeet : Frame.Feet; }
	const FVector From = DashFrom;
	bRecast = false;
	bStarted = true;
	bWasDashing = Frame.bDashing;
	LastFeet = Frame.Feet;
	LastSkillLeft = Frame.SkillLeft;
	if (Frame.bDead)
	{
		Effects->Tick();
		return;
	}
	Effects->Tick();
	for (const FNote& N : Hits) { Effects->OnHitDealt(static_cast<float>(N.Final)); }
	if (bSkill) { Effects->OnSkillUsed(); }
	if (bDashStart) { Effects->OnDashStart(From); }
	RunAttacks(Hits, Blasts, Frame);
	for (const FNote& N : Hits) { Effects->OnKitHit(N.Id, N.Feet, N.Tag); }
	if (bDashEnd) { Effects->OnDashEnd(From, Frame.Feet); }
	for (const FNote& N : Hits)
	{
		if (N.bKilled) { Effects->OnKill(N.Id, N.Feet, N.Tag); }
	}
	for (const FNote& N : Late) { Effects->OnKill(N.Id, N.Feet, N.Tag); }
}

int32 BSItemFeedRules::DashTicksAfterCut(int32 LeftTicks, float CutS, int32 DurationTicks, float ExtraS, int32 AgeTicks)
{
	const int32 Cut = FMath::CeilToInt(FMath::Max(CutS, 0.f) * 60.f - 1e-4f);
	const int32 Floor = FMath::Max(DurationTicks + FMath::CeilToInt(ExtraS * 60.f - 1e-4f) - AgeTicks, 0);
	return FMath::Max(LeftTicks - Cut, FMath::Min(LeftTicks, Floor));
}
