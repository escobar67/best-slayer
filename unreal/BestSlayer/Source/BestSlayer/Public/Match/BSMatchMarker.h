#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BSMatchMarker.generated.h"

class UPointLightComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UBSPortalPane;

/** Repère de la partie dans l'arène. */
enum class EBSMatchMark : uint8
{
	/** Autel du Pacte : marches, dalle, deux cornes et l'offrande qui flotte. */
	Altar,
	/** Marchand Louche : comptoir, auvent et lanternes. */
	Merchant,
	/** Convoi Écrasé : chariot penché, tourné vers sa destination. */
	Convoy,
	/** Faille Instable encore fermée : roche fendue d'où perce la lueur. */
	Breach,
	/** Portail de la Faille. */
	Rift,
	/** Coffre de la Faille Instable. */
	Chest,
	/** Ennemi annoncé : éclats qui sortent du sol. */
	Spawn,
	/** Porte de la vague : l'air se fend le long d'un éclair, puis s'ouvre en rouge. */
	Gate,
	/** Retour du héros : trait de lumière, puis éclats qui tournent autour de lui tant qu'il est protégé. */
	Return,
	/** Dernier ennemi d'une vague : gerbe brève d'éclats dressés. */
	Finale
};

/**
 * Repère visible, sans collision ni règle : le directeur le pose, le déplace et le retire. Toujours dressé, jamais un
 * cercle plat au sol. Or pour les récompenses, violet pour la Faille, acier froid pour les événements.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSMatchMarker : public AActor
{
	GENERATED_BODY()

public:
	ABSMatchMarker();

	/** Pose un repère, pieds en Feet. Life > 0 : durée de l'annonce (s), qui règle la montée des éclats. Scale : gabarit (Élite, boss).
	 *  Model : maillage importé déjà chargé (épave, autel, marchand, coffre) ; nul : formes simples. */
	static ABSMatchMarker* Drop(UWorld& World, EBSMatchMark Kind, const FVector& Feet, float YawDeg, float Life = 0.f, bool bRift = false, float Scale = 1.f,
		UStaticMesh* Model = nullptr);
	/** Porte : ouverte, en violet pour une vague de Faille. Faille Instable : ouverte, sa cassure s'embrase. */
	void SetOpen(bool bInOpen, bool bRift);
	/** Le repère s'efface en FadeS puis se détruit. */
	void Leave(float FadeS = 0.25f);
	/** Déjà en train de s'effacer : plus rien à y montrer. */
	bool IsLeaving() const { return FadeLeft >= 0.f; }
	/** Retour du héros : seulement les éclats de la protection, sans le trait de lumière (sa mise en scène se voit en entier). */
	void HideBeam() { bBeam = false; }
	/** Reteinte tout ce qui luit (retour d'un héros du PvP à la couleur de son équipe). */
	void Tint(const FLinearColor& InColor);
	/** Ennemi annoncé : teinte de son genre d'attaque, sauf dans une vague de Faille, toute violette. Sans appel : rouge. */
	void Announce(const FString& TypeId);
	/** Même chose avec la teinte d'origine reçue de l'hôte. */
	void AnnounceTint(const FLinearColor& Raw);
	/** Ennemi envoyé par une équipe : son signe flotte au-dessus des éclats, écu plein (allié) ou losange (adverse), pour
	 *  se reconnaître sans la couleur. Avant Tint. */
	void Crest(bool bFoe);
	/** Teinte d'origine de l'ennemi annoncé, avant l'option daltonienne ; c'est elle qui part sur le réseau. */
	const FLinearColor& GetArrival() const { return Arrival; }
	EBSMatchMark GetKind() const { return Kind; }
	/** Porte ou Faille Instable ouverte ; bOutRift : à la lumière de la Faille, même encore fermée. */
	bool IsOpen(bool& bOutRift) const { bOutRift = bOpenRift; return bOpen; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Build();
	/** Trait vers le ciel d'un événement, au-dessus de FromZ (cm) : colonne douce et cœur fin, visibles par-dessus la mêlée. */
	void PutBeam(float FromZ = 400.f);
	/** Arrivée : le sol crève là où l'ennemi va sortir (BSVfxRecipes::GroundBreak), à la place des éclats simples. */
	void BreakGround();
	bool bGroundBroken = false;
	/** Faille : déchirure violette dessinée par les effets, tournée vers le joueur (Vfx/BSAaaRift.h). */
	void TearOpen(float DeltaSeconds, float Fade);
	/** Porte : déchirure électrique (Vfx/BSAaaTear.h), fêlure à l'annonce puis grande ouverte. Rend l'éclat de sa lampe (cd). */
	float GateOpen(float DeltaSeconds, float Fade);
	/** Vitre qui peint la déchirure, accrochée au premier appel ; faux : matière absente, dessin en maillage gardé. */
	bool HangPane();
	UPROPERTY(Transient) TObjectPtr<UBSPortalPane> Pane;
	bool bPaneAsked = false;
	/** Rouge des monstres (adapté au daltonisme), ou violet pour une vague de Faille. */
	FLinearColor GateColor(bool bRift) const;
	/** Tourne la déchirure vers le joueur, sans à-coup. */
	void FaceViewer(const struct FBSVfxSheet& Look, float DeltaSeconds);
	/** Porte ouverte : un ennemi qui vient de naître tout près la fait souffler. Vaut aussi chez l'invité, sans rien envoyer. */
	void WatchBirths(float RadiusCm, float RestS);
	UStaticMeshComponent* Put(int32 Form, const FVector& At, const FVector& Size, const FRotator& Turn, const FLinearColor& Color, float Glow);
	/** Règle l'éclat de pièces lumineuses, chacune gardant sa couleur et sa force propres ; Count < 0 : jusqu'à la dernière. */
	void Shine(float K, int32 First = 0, int32 Count = -1);

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<USceneComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<UPointLightComponent> Light;
	/** Parties lumineuses, animées ensemble. */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Glowing;
	/** Couleur et force de départ de chaque partie lumineuse, dans l'ordre de Glowing. */
	struct FShade
	{
		FLinearColor Color = FLinearColor(0.f, 0.f, 0.f);
		float Glow;
	};
	TArray<FShade> Shades;
	/** Pièce qui flotte et tourne (offrande de l'autel). */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Floating;
	float FloatZ = 0.f;
	/** Le flottant est le sceau du pacte (disque dressé) : il oscille moins et tourne debout. */
	bool FloatingSeal = false;
	/** Pièces du signe d'équipe : hauteur (cm) et taille gardées, quelle que soit la montée des éclats. */
	struct FCrestPart
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		float High = 0.f;
		FVector Size = FVector::ZeroVector;
	};
	TArray<FCrestPart> CrestParts;
	/** Gabarit demandé. */
	float SizeK = 1.f;
	/** Maillage importé qui remplace les formes sombres (convoi, autel, marchand, coffre) ; nul : formes simples. */
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> Model;
	/** Pose le maillage importé, avant vers +X ; faux s'il n'y en a pas. */
	bool PutModel();
	/** Boîtes posées par PutModel (ModelBlocks). */
	UPROPERTY(Transient) TArray<TObjectPtr<class UBoxComponent>> Blocks;
	/** Temps avant de chercher les ennemis proches à faire passer à travers les boîtes. */
	float BlockScanLeft = 0.f;
	/** Les ennemis et boss proches traversent les boîtes : seuls les héros s'y arrêtent. */
	void LetEnemiesThrough(float DeltaSeconds);

	EBSMatchMark Kind = EBSMatchMark::Altar;
	FLinearColor Color = FLinearColor::White;
	FLinearColor Arrival = FLinearColor::White;
	bool bRiftBorn = false;
	float Life = 0.f;
	float Age = 0.f;
	float Opening = 0.f;
	bool bOpen = false;
	bool bOpenRift = false;
	bool bBeam = true;
	float FadeLeft = -1.f;
	float FadeTime = 0.25f;
	/** Faille et porte : cap de la déchirure (degrés). */
	float TearYaw = 0.f;
	/** Porte : temps depuis l'ouverture, puis depuis la dernière sortie d'un monstre (s) ; négatif : pas encore. */
	float OpenS = -1.f;
	float OpenK = 0.f;
	float SurgeS = -1.f;
	/** Ennemis déjà sortis d'ici. */
	TSet<TWeakObjectPtr<const AActor>> Born;
};
