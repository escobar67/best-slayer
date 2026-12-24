#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Enemies/Elites/BSEliteRules.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BSEliteComponent.generated.h"

struct FBSEnemyAIData;
struct FBSEnemyData;
class UTextRenderComponent;

/** Réglages des Élites (enemies.json > elite), lus une fois par lancement du jeu. */
UCLASS()
class BESTSLAYER_API UBSEliteDataSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	const FBSEliteTables& GetTables() const { return Tables; }
	bool IsReady() const { return bReady; }

	/** Tables de la partie de ce contexte ; nullptr si elles ne sont pas lues. */
	static const FBSEliteTables* Find(const UObject* WorldContext);

private:
	FBSEliteTables Tables;
	bool bReady = false;
};

/**
 * Ce qui fait d'un ennemi un Élite : affixes, valeurs, taille, étiquette au-dessus de la tête, flaque et éclat. Porté par
 * les classes ABSElite* (BSEliteEnemies.h), qui lui passent leurs valeurs au moment de SetupFromData.
 * Manques par rapport à Godot, qui dépendent du socle ou des effets : liseré blanc-argent (elite.visual ; la surcouche du
 * corps sert déjà au télégraphe), barre de vie permanente, élan d'apparition, ciblage par menace en coop (elite.targeting),
 * étiquette visible à travers le décor avec contour (demande un matériau de texte du projet).
 */
UCLASS(ClassGroup = (BestSlayer))
class BESTSLAYER_API UBSEliteComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSEliteComponent();

	/** Affixes voulus par les vagues (rapide, blinde, incendiaire, instable), posés avant BeginPlay. */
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
	/** Copie d'un ennemi ordinaire chez l'invité : elle porte ce composant mais ne sera jamais promue. Posé avant l'apparition. */
	bool bStaysPlain = false;
	/** Vrai une fois les valeurs d'Élite appliquées. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Élite") bool IsPromoted() const { return bPromoted; }
	/** Valeur des gemmes : × 8 pour un Élite. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Élite") int32 GetXpMult() const { return bPromoted ? Tables.XpMult : 1; }
	/** Libellés des affixes (« RAPIDE · BLINDÉ »). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Élite") FString GetLabel() const { return LabelText; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Élite") FLinearColor GetAffixColor() const;

	/** Incendiaire : flaque à At (cm) quand l'attaque du type porte ou se déclenche. */
	void NotifyAttack(const FVector& At, float WaveDamageScale);
	/** Instable : éclat à At (cm) à la mort, quelle qu'en soit la cause. L'étiquette disparaît. */
	void NotifyDeath(const FVector& At, float WaveDamageScale);

	/** Montre ou cache l'étiquette (Fissureur sous terre). */
	void SetLabelShown(bool bShown);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void BuildLabel(float HeadCm);

	FBSEliteTables Tables;
	FBSEliteTypeMods Mods;
	FBSEliteAffixPair Worn;
	FString LabelText;
	bool bPromoted = false;

	UPROPERTY(Transient) TObjectPtr<UTextRenderComponent> LabelComponent;
};
