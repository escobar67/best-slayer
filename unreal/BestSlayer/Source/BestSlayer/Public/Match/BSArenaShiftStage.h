#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Match/BSArenaShift.h"
#include "BSArenaShiftStage.generated.h"

class ABSEnemyBase;
class UCapsuleComponent;
class UPointLightComponent;
class USceneComponent;
class UStaticMesh;

/**
 * Pièges laissés dans l'arène par les boss vaincus : les fait sortir du sol, les anime, annonce chaque coup et le porte.
 * Règles : FBSArenaShift ; réglages : Data/arena_mue.json. Un seul par monde. L'hôte (ou le solo) blesse ; chez un invité,
 * il ne fait que montrer, à partir du texte et de l'horloge reçus (Take).
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSArenaShift : public AActor
{
	GENERATED_BODY()

public:
	ABSArenaShift();

	/** Celui de ce monde ; nul si l'arène ne change pas. */
	static ABSArenaShift* Find(const UWorld* World);
	/** Le crée au centre de l'arène Place, au sol ; nul si Data/arena_mue.json manque ou est éteint. bHurts : il porte les coups. */
	static ABSArenaShift* Ensure(UWorld& World, const FVector& Origin, bool bHurts, const FString& Place);

	const FBSArenaShift& GetRules() const { return Rules; }
	/** Pose le piège de ce boss (FBSArenaShift::Add). Ground : point libre, dans le repère de l'arène. */
	bool Arise(const FString& Boss, uint64 Seed, const FBSArenaShift::FFree& Free, const TArray<FVector2D>& Busy, bool bFormed);
	/** Partie reprise : les pièges gardés par la sauvegarde (FBSArenaShift::Restore). */
	bool Recall(const FString& Packed);
	/** Les pièges ne frappent qu'éveillés : pendant une vague ou un boss, jamais entre les deux. */
	void SetAwake(bool bAwake);
	/** Reprend l'arène de l'hôte (invité). Faux si le texte est mal formé. */
	bool Take(const FString& Packed, bool bAwake, float Clock);
	/** Change à chaque piège posé et à chaque réveil : l'hôte renvoie alors l'arène à ses alliés. */
	int32 GetSerial() const { return Serial; }

	/** Vrai si un piège occupe ce point du monde (cm) : rien n'y apparaît. */
	bool Covers(const FVector& At) const;
	/** Vrai si un piège peut frapper ce point du monde (cm), à MarginM près. */
	bool Reaches(const FVector& At, double MarginM) const;
	/** Où un corps de rayon BodyCm atterrit à côté des pièges solides au lieu de tomber dedans ; At si rien ne gêne. */
	static FVector LandingFor(const UWorld* World, const FVector& At, float BodyCm);
	/** Fosses éveillées, calmes ou non (elles débordent l'une après l'autre) : centres au sol (cm) ; rend leur rayon (cm), 0 s'il n'y en a pas. */
	float ListPits(TArray<FVector>& Out) const;

	/** Éclat d'une prise (un piège achève un ennemi poussé), chez l'hôte comme chez l'invité ; sans effet pour un autre son. */
	static void ShowCatch(const UObject* Context, const FString& Sound, const FVector& At);

	virtual void Tick(float DeltaSeconds) override;

private:
	/** Un marteau, une fosse ou un pylône posé. */
	struct FPiece
	{
		int32 Set = 0;
		int32 Unit = 0;
		FVector Feet = FVector::ZeroVector;
		TWeakObjectPtr<USceneComponent> Base;
		/** Bras du marteau, à la hauteur de son axe. */
		TWeakObjectPtr<USceneComponent> Arm;
		TWeakObjectPtr<UPointLightComponent> Lamp;
		TWeakObjectPtr<UCapsuleComponent> Body;
		/** Tête du marteau : solide tant qu'elle est au sol. */
		TWeakObjectPtr<UCapsuleComponent> Head;
		EBSTrapPhase Shown = EBSTrapPhase::Rest;
		bool bBroke = false;
		bool bSettled = false;
		/** Prochain grésillement de la foudre (temps du monde). */
		double NextCrackle = 0.0;
		/** Début du repos (temps du monde), et repos déjà vus : la zone d'un coup fini s'éteint sans devenir le repère suivant. */
		double RestFrom = 0.0;
		int32 Round = 0;
		/** Zone d'effets de la fosse, allumée. */
		bool bBurning = false;
		/** Corps déjà foudroyés pendant ce passage. */
		int32 StruckTurn = -1;
		TSet<uint32> Struck;
	};

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> HammerBase;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> HammerArm;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> Pit;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> Pylon;

	FBSArenaShift Rules;
	TArray<FPiece> Pieces;
	/** Pierre commune des pièges (arena_mue.json > look.mark) ; opacité 0 : la couleur de chaque attaque. */
	FLinearColor Chalk = FLinearColor(0.f, 0.f, 0.f, 0.f);
	int32 Serial = 0;
	bool bHurts = false;
	double Accumulated = 0.0;
	FBSTrapCatch Catch;
	/** Vie que les pièges ont déjà prise à chaque boss. */
	TMap<TWeakObjectPtr<AActor>, float> BossTaken;

	bool Load(const FString& Place);
	void Build();
	void BuildPiece(const FBSTrapSet& Set, FPiece& Piece);
	void AddMesh(USceneComponent& Parent, UStaticMesh& Mesh);
	FVector FloorUnder(const FVector2D& Point) const;
	FVector ToWorld(const FVector2D& Point) const;

	/** Sortie du sol : montée, poussière, sons ; puis le corps devient solide. */
	void Rise(FPiece& Piece, const FBSTrapSet& Set, float DeltaSeconds);
	/** Montre où en est ce piège : bras, annonce au sol, éclairs, lampe. */
	void Show(FPiece& Piece, const FBSTrapSet& Set);
	void ShowZone(FPiece& Piece, const FBSTrapStrike& Where, const FBSTrapBeat& Beat, const FLinearColor& Color);
	/** Au repos : la limite du prochain coup, basse et sans remplissage. */
	void ShowRest(FPiece& Piece, const FBSTrapStrike& Where);
	/** Le sol se fend sous un piège qui sort, K de 0 à 1. */
	void ShowBreak(const FPiece& Piece, const FBSTrapSet& Set, float K);
	/** Secousse de ce poste, caméra et manette : l'hôte et l'invité la sentent chacun de leur place. */
	void Feel(float Trauma) const;
	/** La foudre, tenue image par image : un trait qui s'épaissit pendant l'annonce, puis se brise tant qu'il blesse. */
	void ShowArc(const FPiece& Piece, const FBSTrapStrike& Where, const FBSTrapBeat& Beat);
	void Burn(FPiece& Piece, bool bOn, float RadiusCm);

	/** Porte ce coup aux ennemis, aux boss et aux héros. */
	void Strike(const FBSTrapStrike& Hit);
	UCapsuleComponent* MakeBody(const FVector& Feet, const FVector2D& Size);
	/** Rend ce corps solide dès que personne n'est dedans : un piège n'enferme et n'éjecte aucun corps. */
	void Harden(UCapsuleComponent* Body) const;
};
