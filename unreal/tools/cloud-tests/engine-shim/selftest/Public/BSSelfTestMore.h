#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/Interface.h"
#include "AIController.h"   // ATTENDU: module AIModule
#include "BSSelfTestMore.generated.h"
DECLARE_LOG_CATEGORY_EXTERN(LogSelfPerdu, Log, All);   // ATTENDU: sans DEFINE_LOG_CATEGORY
UINTERFACE()
class UBSSelfHittable : public UInterface
{
	GENERATED_BODY()
};
class IBSSelfHittable
{
	GENERATED_BODY()
public:
	virtual void Frappe(float Force) = 0;
};
UCLASS()
class ABSSelfAbstrait : public AActor, public IBSSelfHittable   // ATTENDU: virtuelle pure
{
	GENERATED_BODY()
public:
	UPROPERTY(EditDefaultOnly) float Faute = 0.f;   // ATTENDU: inconnu « editdefaultonly »
	UPROPERTY(BlueprintReadOnly, BlueprintReadWrite) float Deux = 0.f;   // ATTENDU: ensemble
	UPROPERTY(ReplicatedUsing = OnRep_Rien) float Repliquee = 0.f;   // ATTENDU: ReplicatedUsing
	UPROPERTY() const int32 Fige = 1;   // ATTENDU: const refusée
	UFUNCTION(BlueprintPur) float SansCorps() const;   // ATTENDU: inconnu « blueprintpur »
	UFUNCTION(BlueprintNativeEvent) void Oubliee();   // ATTENDU: Oubliee_Implementation déclarée
	UFUNCTION(Server) void Demande();   // ATTENDU: sans Reliable
	UFUNCTION(BlueprintCallable) void Liste(const TArray<int32>& Valeurs = TArray<int32>()) {}   // ATTENDU: conteneur
	void Appelee();   // ATTENDU: Appelee déclarée
private:
	UFUNCTION(BlueprintImplementableEvent) void Cachee();   // ATTENDU: privé
};
class BESTSLAYER_API FBSSelfPlaces   // ATTENDU: copie à interdire
{
	TArray<TUniquePtr<int32>> Places;
};
