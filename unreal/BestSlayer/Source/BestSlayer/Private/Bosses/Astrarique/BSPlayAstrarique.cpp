#include "Bosses/Astrarique/BSPlayAstrarique.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Presentation/BSBossStage.h"
#include "Presentation/BSDangerZoneDecals.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"

ABSPlayAstrarique::ABSPlayAstrarique()
{
	Model = CreateDefaultSubobject<UBSModelPresenter>(TEXT("Model"));
	Model->ModelId = TEXT("astrarique");
	BSPresentation::ApplyBody(GetCapsuleComponent(), Model->ModelId);
	ZoneDecals = CreateDefaultSubobject<UBSDangerZoneDecals>(TEXT("ZoneDecals"));
}

void ABSPlayAstrarique::OnShattered()
{
	if (!UBSBossStage::HoldsBody(this))
	{
		GetMesh()->SetVisibility(false, true);
		return;
	}
	// Le corps part en morceaux (UBSBossStage) : seuls ses astres et son halo s'éteignent
	for (USceneComponent* Part : GetMesh()->GetAttachChildren())
	{
		if (Part)
		{
			Part->SetVisibility(false, true);
		}
	}
}
