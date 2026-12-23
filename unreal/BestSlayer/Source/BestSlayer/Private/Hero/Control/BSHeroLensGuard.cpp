#include "Hero/Control/BSHeroLensGuard.h"

#include "Hero/Control/BSHeroLensComponent.h"

bool UBSHeroLensGuard::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	// Un plan, une entrée de boss ou l'écran de fin a sa propre caméra : rien à garder
	if (UBSHeroLensComponent* Mine = Lens.Get(); Mine && Mine->GetOwner() == GetViewTarget())
	{
		InOutPOV.Location = Mine->KeepClear(InOutPOV.Location, DeltaTime);
	}
	return false;
}
