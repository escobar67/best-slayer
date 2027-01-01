#pragma once

#include "Bosses/BSBossExecution.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/WeakObjectPtr.h"
#include "BSBossExecutionStage.generated.h"

class ABSBossBase;
class ACharacter;
class APlayerController;
class UBSExecutionSignWidget;

/**
 * Exécution d'un boss étourdi, à l'image et à l'oreille : le signe posé sur lui quand elle est offerte, le geste du héros, la
 * caméra qui se resserre, le ralenti, la secousse et la vibration du coup. Même suite en solo, à l'Entraînement, chez l'hôte et
 * chez l'invité : elle ne fait que lire ABSBossBase::GetExecutionStep. Les dégâts, l'élan et le recul sont décidés par le boss.
 */
UCLASS()
class BESTSLAYER_API UBSBossExecutionStage : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	/** Réglages (bosses.json > execution), lus une fois par monde ; nul s'ils manquent ou hors d'une partie. */
	static const FBSBossExecutionConfig* Rules(UWorld* World);
	/** Resserrement de la caméra de ce héros (0 à 1) ; toujours 0 en mouvements réduits. */
	static float CloseUpOf(const AActor& Hero);
	/** Ce que la caméra de ce héros doit tenir pendant son geste : point frappé (monde) et hauteur de son bond (m). Faux : rien. */
	static bool FocusOf(const AActor& Hero, FVector& OutChest, float& OutRiseM);
	/** Torse du boss tel qu'il est posé ; Toward : d'où vient le coup (nul : au centre du torse). */
	static FVector ChestOf(const ABSBossBase& Boss, const FBSBossExecutionConfig& Table, const AActor* Toward);
	/** Le signe à montrer à ce joueur : place dans le monde, âge (s), et son héros est-il assez près. Faux : rien. */
	bool GetSign(const APlayerController& Player, FVector& OutAt, float& OutAgeS, bool& bOutInReach) const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Un boss suivi. */
	struct FAct
	{
		TWeakObjectPtr<ABSBossBase> Boss;
		TWeakObjectPtr<ACharacter> Hero;
		EBSExecutionStep Step = EBSExecutionStep::None;
		float AgeS = 0.f;
		float BlowS = 0.f;
		float EndS = 0.f;
		/** Point frappé (monde), suivi jusqu'au coup ; pieds du héros au départ du bond, fente et bond voulus (m). */
		FVector Chest = FVector::ZeroVector;
		FVector2D Leap = FVector2D::ZeroVector;
		/** Bond à cet instant (m). */
		float RiseM = 0.f;
		/** Un geste est à l'image : son clip tient le corps du héros. */
		bool bShown = false;
		/** Le boss l'a rendu avant la fin : le clip s'arrête dès que le héros bouge. */
		bool bFreed = false;
	};
	TArray<FAct> Acts;
	FBSBossExecutionConfig Config;
	bool bLoaded = false;

	/** En ligne, seuls ces corps ralentissent, jusqu'à SlowUntil (s, temps réel). */
	TArray<TWeakObjectPtr<ACharacter>> Slowed;
	double SlowUntil = -1.0;
	/** Leur allure à cet instant : le geste montré vieillit du même pas que son clip (1 : plein). */
	float BodyPace = 1.f;
	/** Fin de l'arrêt sur image, où le ralenti prend la suite (s, temps réel). */
	double SlowFrom = -1.0;

	UPROPERTY(Transient) TObjectPtr<UBSExecutionSignWidget> Sign;

	void Load();
	void Follow(FAct& Act, ABSBossBase& Boss);
	void BeginGesture(FAct& Act, ABSBossBase& Boss, ACharacter& Hero);
	void ShowBlow(const FAct& Act, ABSBossBase& Boss);
	void EndGesture(FAct& Act);
	void SlowDown(ABSBossBase& Boss, ACharacter& Hero);
	void SetPace(float Pace, float RealS);
	void MoveBody(FAct& Act, const ABSBossBase* Boss);
	void GiveBackPace();
	void SeatSign();
	APlayerController* LocalPlayer() const;
};
