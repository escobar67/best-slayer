// La caméra de jeu ne bute sur aucun combattant (Unreal seulement : lit les vraies réponses de collision).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Camera.World; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Bosses/Astrarique/BSAstrarique.h"
#include "Bosses/BSContremaitre.h"
#include "Bosses/BSCrapaud.h"
#include "Bosses/BSRecycleur.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/BSEnemySpecials.h"
#include "Enemies/BSEnemyTypes.h"
#include "Game/BSPlayableHero.h"
#include "Hero/Breche/BSBrecheCharacter.h"
#include "Hero/Demain9/BSDemain9Character.h"
#include "Hero/Severe/BSSevereCharacter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSCameraClearOfFightersTest, "BestSlayer.Camera.World.NoFighterStopsTheArm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBSCameraClearOfFightersTest::RunTest(const FString& Parameters)
{
	const ACharacter* Fighters[] = {
		GetDefault<ABSFaucheur>(), GetDefault<ABSTank>(), GetDefault<ABSPetard>(), GetDefault<ABSTireur>(),
		GetDefault<ABSFissureur>(), GetDefault<ABSSoigneur>(), GetDefault<ABSVolant>(),
		GetDefault<ABSContremaitre>(), GetDefault<ABSCrapaud>(), GetDefault<ABSGrandRecycleur>(), GetDefault<ABSAstrarique>(),
		GetDefault<ABSPlayableHero>(), GetDefault<ABSSevereCharacter>(), GetDefault<ABSDemain9Character>(), GetDefault<ABSBrecheCharacter>() };
	for (const ACharacter* Fighter : Fighters)
	{
		const UCapsuleComponent* Capsule = Fighter->GetCapsuleComponent();
		TestTrue(Fighter->GetName() + TEXT(" laisse passer la caméra"), Capsule && Capsule->GetCollisionResponseToChannel(ECC_Camera) == ECR_Ignore);
	}
	return true;
}

#endif
