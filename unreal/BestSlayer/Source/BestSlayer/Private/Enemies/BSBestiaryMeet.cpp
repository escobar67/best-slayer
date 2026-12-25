#include "Enemies/BSBestiaryMeet.h"

#include "Core/BSProfileSubsystem.h"
#include "Enemies/BSEnemyBase.h"

void FBSBestiaryMeet::Watch(ABSEnemyBase* Foe)
{
	FString Title, Sub;
	if (!Foe || !BSBestiaryLines::Line(Foe->EnemyId.ToString(), Title, Sub) || Told.Contains(Foe->EnemyId.ToString()))
	{
		return;
	}
	const UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get();
	if (Kept && Kept->GetStore().IsGuideSeen(TCHAR_TO_UTF8(*BSBestiaryLines::Flag(Foe->EnemyId.ToString()))))
	{
		return;
	}
	Coming.Add(Foe);
}

bool FBSBestiaryMeet::Step(const FVector& Hero, FString& OutTitle, FString& OutSub)
{
	for (int32 I = Coming.Num() - 1; I >= 0; --I)
	{
		const ABSEnemyBase* Foe = Coming[I].Get();
		const FString Id = Foe ? Foe->EnemyId.ToString() : FString();
		if (!Foe || Foe->IsDead() || Told.Contains(Id))
		{
			Coming.RemoveAt(I);
			continue;
		}
		if (FVector::DistSquared2D(Foe->GetActorLocation(), Hero) > FMath::Square(BSBestiaryLines::MeetCm) || !BSBestiaryLines::Line(Id, OutTitle, OutSub))
		{
			continue;
		}
		Told.Add(Id);
		Coming.RemoveAt(I);
		if (UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get())
		{
			Kept->GetStore().MarkGuideSeen(TCHAR_TO_UTF8(*BSBestiaryLines::Flag(Id)));
		}
		return true;
	}
	return false;
}
