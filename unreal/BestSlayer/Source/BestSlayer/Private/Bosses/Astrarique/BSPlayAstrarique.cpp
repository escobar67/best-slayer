#include "Bosses/Astrarique/BSPlayAstrarique.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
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
	GetMesh()->SetVisibility(false, true);
}
