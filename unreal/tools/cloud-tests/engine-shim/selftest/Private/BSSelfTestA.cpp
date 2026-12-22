#include "BSSelfTest.h"
#include "Dom/JsonObject.h"
#include "Fonts/SlateFontInfo.h"
namespace { float Doublon(float V) { return V; } }
void ABSSelfTest::PasReflechie(AActor* Acteur)
{
	const int32 Interne = 3;   // ATTENDU: 'Interne' shadows a field
	OnDestroyed.AddDynamic(this, &ABSSelfTest::PasReflechie);   // ATTENDU: n'est pas une UFUNCTION
	for (int32 I = 0; I < Interne; ++I) { { const int32 I = 2; (void)I; } }   // ATTENDU: shadows a local
	const int64 Grand = FMath::RoundToInt(2.0);
	(void)FMath::Max(1, 2.f);   // ATTENDU: no matching function
	const FString T = FString::Printf(TEXT("%d"), 2.0);   // ATTENDU: consteval
	UE_LOG(LogTemp, Log, TEXT("%s"), T);   // ATTENDU: consteval
	GetCharacterMovement()->MaxWalkSpeed = 1.f;   // ATTENDU: incomplete type
	Acteur->MethodeInventee();   // ATTENDU: no member named
	AActor* Owner = Acteur; (void)Owner;   // ATTENDU: Owner
	FJsonObject Json;
	for (const TPair<FString, TSharedPtr<FJsonValue>>& P : Json.Values) { (void)P; }
	(void)Doublon(static_cast<float>(Grand));
}
bool FBSSelfPlain::Load(const FString& Path)
{
	const int32 A = Path.Len();   // ATTENDU: (statique)
	return A > 0;
}
