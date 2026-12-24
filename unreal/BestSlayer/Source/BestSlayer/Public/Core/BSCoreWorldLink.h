#pragma once

#include "Core/BSProfileStore.h"
#include "Net/BSNetCareer.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "Waves/BSWaveDirector.h"
#include "BSCoreWorldLink.generated.h"

class ABSMatchDirector;
class UBSSaveNoticeWidget;

/**
 * Lien entre un monde et le joueur : pose ses réglages à l'ouverture (volumes compris, dans le hub aussi) et compte les
 * parties complètes dans son profil ; montre aussi l'indicateur de sauvegarde. Rien à appeler : il écoute UBSMatchFeed.
 *
 * Une partie commence dès sa préparation, finit à la victoire ou à la défaite ; quitter avant compte un abandon. La
 * partie courte (ABSWaveDirector), les écrans sans partie et -BSAutoPlay ne comptent pas.
 */
UCLASS()
class BESTSLAYER_API UBSCoreWorldLink : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	/** La partie vient d'être suspendue : quitter ce monde ne la compte pas comme un abandon. */
	void LetGo();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY(Transient) TObjectPtr<UBSSaveNoticeWidget> NoticeWidget;
	TWeakObjectPtr<ABSMatchDirector> Director;
	FBSMatchMeasures Last;
	bool bLive = false;
	/** Le boss final est tombé, même si sa chute se joue encore. */
	bool bWon = false;
	/** Partie en ligne hébergée ici : comptée comme chez les invités, sans statistique ni historique solo. Vide en solo. */
	FString OnlineId;
	FBSNetCareer Career;
	FBSNetRun OnlineRun;
	FTimerHandle SampleTimer;
	FDelegateHandle ClosingHandle;

	void ShowNotices(UWorld& World);
	void HandlePhase(EBSMatchPhase Phase, int32 Wave);
	/** Relevé chaque seconde : à la fermeture, la partie est déjà défaite et ne peut plus être lue. */
	void Sample();
	/** Le monde ou le jeu se ferme. */
	void Leave();
	void Finish(EBSMatchResult Result);
};
