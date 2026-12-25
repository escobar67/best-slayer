#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuPage.h"

/** Un article de l'étal, prêt à lire. */
struct FBSMerchantRow
{
	FString Name;
	/** Identifiant des données (« super_rare ») : écrit en toutes lettres sur la carte. */
	FString Rarity;
	FString Description;
	/** Inconvénient caché, annoncé avant l'achat ; vide : objet sain. */
	FString Curse;
	FString Pitch;
	/** Image relative à assets/ui. */
	FString Emblem;
	int32 Price = 0;
	/** Remise, 0 à 1. */
	double Discount = 0.0;
	bool bSold = false;
};

struct FBSMerchantView
{
	int32 Gold = 0;
	TArray<FBSMerchantRow> Rows;
	/** Touche Interagir du joueur, qui referme l'étal : clavier puis manette. */
	FString CloseKey[2] = {FString(TEXT("Échap")), FString(TEXT("B"))};
};

/** Mots de l'étal, communs à l'écran (solo) et au panneau du HUD (coop). */
namespace BSMerchantWords
{
	/** « Super rare  ·  −45 % ». */
	BESTSLAYER_API FString RarityAndDiscount(const FString& Rarity, double Discount);
}

/**
 * Étal du Marchand Louche en solo (merchant_shop.gd), SANS moteur : la partie attend pendant qu'on lit. Événements :
 * « buy » (rang de l'article), « close ». Le jeu répond par SetView, puis Answer.
 */
class BESTSLAYER_API FBSMerchantScreen : public FBSMenuScreen
{
public:
	FBSMerchantScreen(const FBSMenuTexts& InTexts, const FBSMerchantView& InView);
	void SetView(const FBSMerchantView& InView);
	/** Résultat d'un achat ; Refusal vide : conclu. */
	void Answer(const FString& Refusal);
	const FString& GetStatus() const { return Status; }

protected:
	virtual void Rebuild() override;
	virtual bool AcceptsInput() const override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override;
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	FBSMerchantView View;
	FString Status;
	bool bStatusBad = false;
	float StatusAt = -10.f;
	float BoughtAt = -10.f;
	void PaintRow(IBSMenuCanvas& C, const FBSMenuItem& Item, const FBSMerchantRow& Row, int32 Index, float ArtTall) const;
};
