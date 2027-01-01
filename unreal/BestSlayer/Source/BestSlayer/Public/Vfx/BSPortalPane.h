#pragma once

#include "ProceduralMeshComponent.h"
#include "Vfx/BSAaaTear.h"
#include "Vfx/BSHubPortal.h"
#include "BSPortalPane.generated.h"

class UMaterialInstanceDynamic;

/**
 * Vitre d'un portail : un seul rectangle, tout le dessin est dans la matière (tools/portail-preview/portail.hlsl, créée par
 * setup_portal_materials.py). Volume lu le long du regard, fils de foudre, arène vue au travers. Sans la matière, Hang rend nul
 * et l'appelant garde le dessin en maillage (BSAaaTear, BSHubPortal).
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API UBSPortalPane : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	/** Accroche une vitre à Host, avec la matière M_Portail… de ce nom ; nul si elle n'est pas importée. */
	static UBSPortalPane* Hang(AActor& Host, const TCHAR* Material);
	/** Porte des vagues ou Faille de partie, réglée à chaque image. */
	void ShowTear(const FBSVfxSheet& Cfg, const BSAaaTear::FTear& Tear);
	/** Porte de l'Arène, ou son souffle posé AheadCm devant les pierres. */
	void ShowGate(const BSHubPortal::FPortal& Portal, float AheadCm = 0.f);

private:
	/** Rectangle debout : milieu du bas en Low, tourné vers Toward (à plat, unitaire). */
	void Stand(const FVector& Low, const FVector& Toward, float WideCm, float TallCm);
	void Set(const TCHAR* Name, float Value);

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Skin;
};
