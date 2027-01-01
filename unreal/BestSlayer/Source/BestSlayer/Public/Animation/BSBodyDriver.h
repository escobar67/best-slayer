#pragma once

#include "CoreMinimal.h"
#include "Animation/BSBodyPose.h"
#include "Animation/BSStrikeGlow.h"
#include "BonePose.h"
#include "Templates/SharedPointer.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class UAnimSequence;
class USkeletalMeshComponent;
class UWorld;
struct FAnimInstanceProxy;
struct FPoseContext;

/** Réglages d'un personnage, partagés en lecture seule avec les fils d'animation. */
struct FBSBodySetup
{
	FBSBodyConfig Config;
	FBSBodyGaitFile GaitFile;
	/** Membre allumé pendant l'annonce ; vide : tout le contour. */
	FBSStrikeGlow Glow;
	/** Étiquettes des coups lourds ou finaux (`feedback.json > impact > heavy_tags`). */
	TArray<FString> HeavyTags;

	/** `animation.json > body_motion > profiles > Id` et `strike_glow > Id`, lus une fois par partie ; nul : ni l'un ni l'autre. */
	static TSharedPtr<const FBSBodySetup> Find(FName Id, const UWorld* World);
};

/**
 * Corps vivant côté jeu (fil du jeu) : remplit chaque image ce que FBSBodyPose a besoin de savoir de l'acteur. N'écrit rien
 * dans le gameplay ; le sol est sondé par des rayons sur le décor fixe. Console : bs.Anim.Body 0 rend l'ancien lecteur.
 */
class FBSBodyDriver
{
public:
	/** Base : place et lacet d'import du maillage dans l'acteur, sans penché ni recul. */
	void Configure(const TSharedPtr<const FBSBodySetup>& InSetup, UAnimSequence* InGait, const FTransform& InBase, bool bInHero);
	/** Voulu : personnage réglé et console allumée. Actif : voulu et relié au squelette affiché ; sinon l'ancien lecteur, son penché compris. */
	bool IsWanted() const;
	bool IsActive() const { return IsWanted() && !bRefused; }
	/** Réponse du proxy : un os manque (détail réduit, os cachés, autre modèle). */
	void SetRefused(bool bIn) { bRefused = bIn; }
	bool IsConfigured() const { return Setup.IsValid(); }

	void ClipChanged(const FString& Name, float BlendS);
	/** Le clip qui vient de partir remplace l'ancien sans transition (jusqu'au prochain changement). */
	void Cut() { Input.bCut = true; }
	/** Nom demandé par l'animateur, quand une préparation emprunte le clip d'un autre geste : c'est lui qui dit le rôle. bBorrowed : ce n'est pas son clip à l'écran (emprunt, ou geste d'un pack), son geste écrit ne se joue pas. */
	void Named(const FString& Name, bool bBorrowed = false);
	/** Coup reçu : sens (monde) et force, 1 = léger. */
	void Strike(const FVector& PushWorld, bool bHeavy);
	const FString& GetClipName() const { return Clip; }
	bool OwnsClip() const { return bOwnClip; }
	/** Un geste de riposte est posé, parfois sur le clip d'attente : les appuis sont gardés, le regard et le souffle s'effacent comme pour une attaque. */
	void SetGesturing(bool bIn) { Input.bStance = bIn; }
	/** Pieds que ce geste lève (noms d'os). */
	void SetFreeFeet(const TArray<FString>& Names);
	void SetWeight(float InWeight) { Input.Weight = static_cast<double>(InWeight); }
	/** Acteur regardé ; nul : la visée du joueur, sinon le héros local. */
	void SetLookTarget(AActor* Target) { Look = Target; }

	/** Ennemi ou boss : sa marche voulue (monde, cm/s), sans la poussée d'un coup, et son état du moment. */
	void SetMood(const FBSFoeMood& Mood, const FVector& Walk);
	void Tick(USkeletalMeshComponent* Mesh, float Dt);
	/** Sens de lecture d'un cycle sans jambes articulées : −1 quand le corps recule. */
	float GetClipSign() const { return bReverse ? -1.f : 1.f; }

	TSharedPtr<const FBSBodySetup> Setup;
	UAnimSequence* Gait = nullptr;
	FTransform Base = FTransform::Identity;
	bool bHero = false;
	FBSBodyInput Input;
	/** Contacts de la dernière pose calculée (monde), rendus par le proxy : où sonder le sol. */
	TArray<FVector> Feet;

private:
	TWeakObjectPtr<AActor> Look;
	FString Clip;
	bool bOwnClip = true;
	bool bReverse = false;
	/** Marche donnée par SetMood ; sinon celle de l'acteur. */
	bool bWalkKnown = false;
	/** Faux : il ne regarde personne (boss étourdi). */
	bool bLooks = true;
	FVector OwnWalk = FVector::ZeroVector;
	bool bRefused = false;
	float ProbeIn = 0.f;

	void Probe(const USkeletalMeshComponent& Mesh, const AActor& Owner);
	/** Un os nommé par gestes.json et absent du modèle : dit une fois au journal. */
	void TellLostBones(const USkeletalMeshComponent& Mesh) const;
	void Aim(const AActor& Owner);
};

/** Corps vivant côté pose (fil d'animation) : squelette, cycle échantillonné et état des pieds d'une instance. */
struct FBSBodyRunner
{
	TSharedPtr<const FBSBodySetup> Setup;
	const UAnimSequence* Gait = nullptr;
	FBSBodyInput Input;
	bool bActive = false;
	/** Temps écoulé depuis la dernière pose calculée. */
	float PendingS = 0.f;
	FBSBodyPose Pose;

	/** Dernière liaison refusée ; retentée dès que les os affichés changent. */
	bool IsRefused() const { return BuiltFor.IsValid() && !Pose.IsBound(); }

	/** Clip en cours (Output) → clip et allure mêlés ; faux : corps non relié, Output intact. */
	bool Blend(FPoseContext& Output);
	/** Regard, choc, souffle, bassin et pieds sur des os déjà lus. */
	void Plant(TArray<FBSPoseBone>& Locals);
	void Plant(FPoseContext& Output);

	static FBSPoseBone ToBone(const FTransform& T);
	static FTransform ToTransform(const FBSPoseBone& B);
	static void Read(const FCompactPose& From, TArray<FBSPoseBone>& Out);
	static void Write(const TArray<FBSPoseBone>& From, FCompactPose& Out);

private:
	FBSBodyGaitTable Table;
	TSharedPtr<const FBSBodySetup> BuiltFor;
	int32 BuiltBones = 0;
	int32 BuiltLast = -1;

	bool Ready(FPoseContext& Output);
};
