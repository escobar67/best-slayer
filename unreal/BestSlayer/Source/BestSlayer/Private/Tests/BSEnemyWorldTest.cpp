// Orbe renvoyé dans un vrai monde Unreal (Unreal seulement, pas en cloud) : le type de dégât arrive jusqu'aux résistances.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSCombatMath.h"
#include "Data/BSGameDataTypes.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Enemies/BSEnemySpecials.h"
#include "Enemies/BSEnemyTypes.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSReflectedOrbPacketTest, "BestSlayer.Enemies.World.ReflectedOrbKeepsItsType",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBSReflectedOrbPacketTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Monde"), World))
	{
		return false;
	}
	ABSEnemyProjectile* Orb = World->SpawnActor<ABSEnemyProjectile>();
	if (TestNotNull(TEXT("Orbe"), Orb))
	{
		FBSOrbState State;
		State.Damage = 100.f;
		Orb->Launch(State, TEXT("faille"), nullptr);
		const FBSHitPacket Rift = Orb->ReflectedHit();
		TestEqual(TEXT("Type gardé"), Rift.DamageType, FName(TEXT("faille")));
		TestFalse(TEXT("Pas un coup physique"), Rift.bPhysical);

		FBSEnemyData Tank;
		Tank.Armor = 40.f;
		Tank.Resist.Add(TEXT("physique"), 0.25f);
		FBSEnemyData Healer;
		Healer.Resist.Add(TEXT("faille"), -0.2f);
		auto Final = [&Rift](const FBSEnemyData& D)
		{
			return BSCombatMath::ResolveDamage(Rift.BaseDamage, 1.f, false, 2.f, D.GetResistance(Rift.DamageType), D.Armor, Rift.bPhysical);
		};
		TestEqual(TEXT("Tank : dégâts entiers"), Final(Tank), 100);
		TestEqual(TEXT("Soigneur : 20 % de plus"), Final(Healer), 120);

		Orb->Launch(State, TEXT("physique"), nullptr);
		TestTrue(TEXT("Un orbe physique le reste"), Orb->ReflectedHit().bPhysical);
	}
	World->DestroyWorld(false);
	return true;
}

#endif
