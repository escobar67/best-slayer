#include "Arena/BSArenaFade.h"

#include "BestSlayer.h"
#include "Engine/World.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Vfx/BSAaaZoneDecal.h"

namespace
{
	/** Plus petit écart qui vaut une écriture (celui de arena_look.gd). */
	constexpr float ArenaFadeStep = 0.0005f;
	const FName ArenaFadeName(TEXT("DecorSaturation"));
}

void FBSArenaFade::Follow(UWorld& World, double Seconds)
{
	if (!bRead)
	{
		FBSFlatJson Grade;
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadDataFile(TEXT("arena_grade.json"), Grade, Errors);
		Ramp.Load(Grade);
		// Seule la Cour de jour a un plafond dans ses matières (build_cour.py)
		Cap = BSAaaZoneDecal::PlaceOf(&World) == TEXT("cour_jour") ? Grade.NumberOr(TEXT("profiles.day.saturation_cap"), 1.f) : 1.f;
		bRead = true;
		Collection = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/BestSlayer/Materials/MPC_BS_Decor.MPC_BS_Decor"));
		if (!Collection.IsValid())
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Décor : MPC_BS_Decor absent, il garde ses couleurs toute la partie (relancer matin.ps1 -Retour)"));
		}
	}
	const float Now = Ramp.SaturationAt(Seconds, Cap);
	UMaterialParameterCollection* Values = Collection.Get();
	if (!Values || FMath::Abs(Now - Shown) < ArenaFadeStep)
	{
		return;
	}
	// Valeur propre au monde : le hub et la partie suivante repartent en pleine couleur
	if (UMaterialParameterCollectionInstance* Here = World.GetParameterCollectionInstance(Values))
	{
		Here->SetScalarParameterValue(ArenaFadeName, Now);
		Shown = Now;
	}
}
