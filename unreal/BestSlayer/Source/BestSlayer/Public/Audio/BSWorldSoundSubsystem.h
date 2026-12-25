#pragma once

#include "CoreMinimal.h"
#include "Audio/BSWorldSoundRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "BSWorldSoundSubsystem.generated.h"

class ABSEnemyBase;
class ABSEnemyProjectile;
class ACharacter;
class UBSAudioSubsystem;
class UBSMatchHeroRig;

/**
 * Le corps, le danger proche et le lieu (audit du 2026-12-24, S1, S2, S9, S10, S13). Chaque joueur observe ce qu'il voit
 * chez lui (corps, pieds, jauges, tirs) et le fait entendre : rien ne passe par le réseau, un allié s'entend plus bas
 * (UBSMatchHeroRig::GetAsideDb), et rien n'est écrit dans le jeu. Règles : BSWorldSoundRules.h ; sons et réglages :
 * audio_cues.json > audio_overlay (`bodies`, `voices`, `near_miss`, `places`).
 */
UCLASS()
class BESTSLAYER_API UBSWorldSoundSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** La frappe d'un ennemi part : si elle passe tout près du héros local sans le toucher, elle s'entendra. */
	void NoteStrike(const ABSEnemyBase& Enemy);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Un corps écouté. */
	struct FHeardBody
	{
		TWeakObjectPtr<ACharacter> Who;
		TWeakObjectPtr<UBSMatchHeroRig> Rig;
		FString Id;
		int32 Walker = INDEX_NONE;
		bool bHero = false;
		FName Foot[2];
		FVector Last = FVector::ZeroVector;
		bool bSeen = false;
		FBSBodyTracker Tracker;
		FBSEffortCounter Effort;
		FBSReadyWatch Skill;
		float Ultimate = -1.f;
		bool bDead = false;
		bool bLifeKnown = false;
	};
	struct FHeardShot
	{
		TWeakObjectPtr<ABSEnemyProjectile> Shot;
		FBSPassBy Pass;
	};

	/** Un ennemi qui frappe vers moi. */
	struct FHeardStrike
	{
		TWeakObjectPtr<const ABSEnemyBase> Enemy;
		FBSMissWatch Watch;
	};

	void FindBodies(const UBSAudioSubsystem& Audio);
	/** Un point est-il devant ma caméra. */
	bool Seen(const FVector& At) const;
	/** Ennemis vivants qui marchent plus près de moi que ce point. */
	int32 CloserFoes(const FVector& At) const;
	void TickBody(UBSAudioSubsystem& Audio, FHeardBody& Body, float Dt);
	void TickHero(UBSAudioSubsystem& Audio, FHeardBody& Body, float Dt);
	void TickShots(UBSAudioSubsystem& Audio, const ACharacter& Hero, float Dt);
	void TickStrikes(UBSAudioSubsystem& Audio, const ACharacter& Hero, float Dt);
	void TickPlaces(UBSAudioSubsystem& Audio, float Dt);
	/** Touché : aucun coup ni tir en cours n'est plus « raté de peu ». */
	void HandleStruck(const FVector& From);
	/** Le héros que ce joueur tient ; nullptr sinon. */
	ACharacter* MyHero() const;

	TArray<FHeardBody> Bodies;
	float FindLeftS = 0.f;
	TArray<FHeardShot> Shots;
	TArray<FHeardStrike> Strikes;
	/** Mon héros, dont on écoute les coups reçus. */
	TWeakObjectPtr<UBSMatchHeroRig> Mine;
	/** Lieu en train de sonner, et l'heure de chacun de ses événements rares. */
	FString PlacesMap;
	TArray<float> RareLeftS;
	TArray<int32> RareCount;
};
