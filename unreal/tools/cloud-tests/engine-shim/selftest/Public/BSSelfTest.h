#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "BSSelfTest.generated.h"
class UNiagaraComponent;
USTRUCT(BlueprintType)
struct FBSSelfRow
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) uint32 Compteur = 0;   // ATTENDU: uint32 n'est pas utilisable
	UPROPERTY() TArray<TArray<int32>> Grille;   // ATTENDU: conteneurs imbriqués
};
struct FBSSelfPlain { int32 A = 0; static bool Load(const FString& Path); };
UCLASS()
class ABSSelfTest : public ACharacter
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintReadOnly) float Vie = 1.f;
	UFUNCTION(BlueprintImplementableEvent) void OnVie(float Vie);   // ATTENDU: porte le nom de la propriété
	UFUNCTION(BlueprintImplementableEvent) void OnBouge(FVector PivotOffset);   // ATTENDU: PivotOffset
	UFUNCTION(BlueprintCallable) void Donne(FBSSelfPlain Valeur);   // ATTENDU: inconnu d'UHT
	void PasReflechie(AActor* Acteur);
	int32 Interne = 0;
	float Somme(float A) const;
private:
	UPROPERTY(BlueprintReadOnly) int32 Cache = 0;   // ATTENDU: membre privé
};
