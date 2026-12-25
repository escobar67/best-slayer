#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Enemies/Elites/BSEliteRules.h"
#include "Hero/Common/BSFlatJson.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BSEliteComponent.generated.h"

class ABSEnemyBase;
struct FBSEnemyAIData;
struct FBSEnemyData;
struct FBSVfxMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/** Réglages des Élites (enemies.json > elite), lus une fois par lancement du jeu. */
UCLASS()
class BESTSLAYER_API UBSEliteDataSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	const FBSEliteTables& GetTables() const { return Tables; }
	/** Data/trophees_elite.json ; vide si le fichier manque. */
	const FBSFlatJson& GetTrophies() const { return Trophies; }
	bool IsReady() const { return bReady; }

	/** Tables de la partie de ce contexte ; nullptr si elles ne sont pas lues. */
	static const FBSEliteTables* Find(const UObject* WorldContext);

private:
	FBSEliteTables Tables;
	FBSFlatJson Trophies;
	bool bReady = false;
};

/**
 * Ce qui fait d'un ennemi un Élite : affixes, valeurs, taille, étiquette au-dessus de la tête, flaque et éclat. Porté par
 * les classes ABSElite* (BSEliteEnemies.h), qui lui passent leurs valeurs au moment de SetupFromData.
 * En plus de Godot : les trophées plantés dans son dos (FBSEliteTrophy), qui le désignent sans dépendre de la lumière.
 * Manques par rapport à Godot, qui dépendent du socle ou des effets : barre de vie permanente, élan d'apparition, ciblage par menace en coop (elite.targeting),
 * étiquette visible à travers le décor avec contour (demande un matériau de texte du projet).
 */
UCLASS(ClassGroup = (BestSlayer))
class BESTSLAYER_API UBSEliteComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSEliteComponent();

	/** Affixes voulus par les vagues (ids de enemies.json > elite > affixes), posés avant BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Élite") FString Affix;
	/** Second affixe, à trois héros ou plus ; vide sinon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Élite") FString Affix2;

	/** Hauteur de l'étiquette au-dessus de la tête, et taille du texte (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Élite") float LabelLiftCm = 45.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Élite") float LabelSizeCm = 26.f;

	/**
	 * Applique l'Élite aux valeurs communes, à la taille du corps et à son étiquette. Faux si enemies.json n'a pas été lu :
	 * l'ennemi reste alors un ennemi normal. SpeedCm : vitesse de marche en cm/s.
	 */
	bool Promote(FName TypeId, int32 AISeed, FBSEnemyData& Data, FBSEnemyAIData& AI, float& Health, float& MaxHealth, float& SpeedCm);

	/** Règle le cerveau du type (à appeler après Promote). */
	template <typename FTuning>
	void TuneBrain(FTuning& Brain) const
	{
		BSEliteRules::Tune(Brain, Mods, Worn, Tables);
	}

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Élite") bool HasAffix(const FString& Id) const { return Worn.Has(Id); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Élite") float GetBodyScale() const { return bPromoted ? static_cast<float>(Tables.Scale) : 1.f; }
	/** D'où compter la hauteur de la carte volée, au-dessus des pieds (cm) : elle passe au-dessus de l'étiquette. */
	double GetCardFromCm() const;
	/** Copie d'un ennemi ordinaire chez l'invité : elle porte ce composant mais ne sera jamais promue. Posé avant l'apparition. */
	bool bStaysPlain = false;
	/** « Ton bourreau » : dit devant ses affixes. Posé avant l'apparition. */
	bool bNemesis = false;
	/** Vrai une fois les valeurs d'Élite appliquées. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Élite") bool IsPromoted() const { return bPromoted; }
	/** Valeur des gemmes : × 8 pour un Élite. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Élite") int32 GetXpMult() const { return bPromoted ? Tables.XpMult : 1; }
	/** Libellés des affixes (« RAPIDE · BLINDÉ »). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Élite") FString GetLabel() const { return LabelText; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Élite") FLinearColor GetAffixColor() const;

	/** Incendiaire : flaque à At (cm) quand l'attaque du type porte ou se déclenche. */
	void NotifyAttack(const FVector& At, float WaveDamageScale);
	/** Parasite : son voisin prend une part du coup ; renvoie ce que l'Élite garde. */
	float PassOn(float Damage, AActor* Source);
	/** Permutant : un coup de héros reçu ; assez de coups de suite et il change de place avec un allié. */
	void NotifyStruck(float Now);
	/** Image et son de l'échange, chez l'hôte comme chez l'invité (pieds, cm). */
	static void ShowSwap(const AActor& Elite, const FVector& FromFeet, const FVector& ToFeet);
	/** Un Galvanisant vivant se tient-il près de cet ennemi ? */
	static bool IsHardened(const ABSEnemyBase& Enemy);

	/** Instable : éclat à At (cm) à la mort, quelle qu'en soit la cause. L'étiquette disparaît. */
	void NotifyDeath(const FVector& At, float WaveDamageScale);

	/** Montre ou cache l'étiquette (Fissureur sous terre). */
	void SetLabelShown(bool bShown);

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Composants que la dissolution du corps emporte avec lui. */
	static const FName TrophyTag;

private:
	void BuildLabel();
	/** Étiquette au-dessus du corps et des trophées (BSEliteStack). */
	void PlaceLabel(double TrophyTopCm);
	/** Plante les trophées dans le dos, dès que le modèle est là ; l'étiquette passe au-dessus. */
	void PlantTrophy();
	/** Ennemis autour, vus par ses affixes ; OutActors suit les mêmes rangs. bSwap : seulement ceux dont il peut prendre la place. */
	void LookAround(TArray<BSEliteRules::FNear>& OutNear, TArray<ABSEnemyBase*>& OutActors, bool bSwap) const;
	/** Permutant : l'allié avec qui il échange, le plus loin dont les deux corps ont la place ; nul si aucun. Le lien et l'échange le lisent. */
	ABSEnemyBase* SwapPartner(const ABSEnemyBase& Self) const;
	/** Liens de ses affixes vers ses voisins, dessinés à chaque image chez l'hôte comme chez l'invité. */
	void DrawBonds(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow) const;
	/** Rémanent : l'entaille qui frappera encore là où il vient de frapper. */
	void LeaveEcho(const FVector& At, float WaveDamageScale);
	FBSEliteSwapCount SwapCount;
	bool bBondsShown = false;
	bool bTrophySought = false;

	FBSEliteTables Tables;
	FBSEliteTypeMods Mods;
	FBSEliteAffixPair Worn;
	FString LabelText;
	bool bPromoted = false;
	/** Haut du corps et milieu de l'étiquette au-dessus des pieds (cm) ; 0 avant la promotion. */
	float HeadCm = 0.f;
	float LabelAtCm = 0.f;

	UPROPERTY(Transient) TObjectPtr<UTextRenderComponent> LabelComponent;
};
