#pragma once

// Écran du Forgeron, SANS moteur (forge_sheet.gd, maquette v3 « fer forgé » validée) : à gauche les voies de l'arme et les
// mutations, au centre l'arme sur sa braise, à droite la fiche de la ligne choisie, son prix et le bouton. Second onglet :
// les objets détenus et leurs bonus. L'écran ne décide rien : il demande, puis on lui redonne l'état (Refresh).

#include "CoreMinimal.h"
#include "Hub/BSForgeSheetModel.h"
#include "UI/Menus/BSMenuPage.h"

/**
 * Événements : « forge_buy » (demande : voir FBSForgeSession::Ask), « close ».
 * Clavier et manette : haut / bas choisit, gauche / droite change d'objet, Q et E (LB, RB) change d'onglet, Entrée achète.
 * Souris : un clic sur une ligne la choisit, seul le bouton paie.
 */
class BESTSLAYER_API FBSForgeScreen : public FBSMenuScreen
{
public:
	FBSForgeScreen(const FBSMenuTexts& InTexts, const FBSForgeSheet& InSheet);

	/** Nouvel état après un achat, un refus ou un gain. */
	void Refresh(const FBSForgeSheet& NewSheet);
	/** Réponse à une demande : phrase du pied d'écran ; un achat réussi fait frapper le marteau sur la ligne d'Order (vide : la ligne choisie). */
	void Answer(const FString& Text, bool bOk, const FString& Order = FString());
	/** Ferme avec le son de retour (touche Interagir). */
	void Close() { OnBack(); }

	/** Touche Interagir du joueur au clavier : elle referme aussi l'écran. */
	FString InteractKey = TEXT("F");
	/** La même à la manette. */
	FString InteractPad = TEXT("X");
	virtual bool ClosesOnInteract() const override { return true; }
	/** Fermé par la touche qui l'avait ouvert. */
	bool IsClosedByInteract() const { return bClosedByInteract; }

	bool IsOnItems() const { return bItems; }
	bool IsOnMutations() const { return bMutations; }
	const FBSForgeSheet& GetSheet() const { return Sheet; }
	/** Ligne montrée dans la fiche ; nullptr sans ligne. */
	const FBSForgeSheetRow* SelectedRow() const;
	const FBSForgeSheetItem* ShownItem() const { return Sheet.Items.IsValidIndex(ItemIndex) ? &Sheet.Items[ItemIndex] : nullptr; }

	/** Planche de l'arme du héros (chemin relatif à assets/ui). */
	static FString WeaponImage(const FString& HeroId);

	/** Demi-période du balancement de l'arme et nombre d'images de sa planche (render_forge_weapons.py). */
	static constexpr float SwayS = 4.f;
	static constexpr int32 SheetCols = 6;
	static constexpr int32 SheetRows = 4;
	/** Durée de la frappe : étincelles, métal qui refroidit, bourse qui se vide. */
	static constexpr float StrikeS = 0.95f;
	/** Durée de la fête quand un rang ouvre les mutations. */
	static constexpr float UnlockS = 1.8f;
	/** Vrai si le dernier état reçu vient d'ouvrir les mutations (son de l'annonce). */
	bool JustUnlocked() const { return Time - UnlockAt < 0.05f; }

protected:
	virtual void Rebuild() override;
	virtual void OnTick(float Dt) override;
	virtual void OnRelease() override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override { Sound(EBSMenuSound::Back); Emit(TEXT("close")); }
	virtual bool OnInput(EBSMenuInput In) override;
	virtual EBSMatter Stuff() const override;
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	/** Colonnes de l'écran : 1920 px centrés, resserrées sur un écran moins large. */
	struct FLayout
	{
		float Left = 96.f;
		float Right = 1824.f;
		FBSMenuRect List;
		FBSMenuRect Show;
		FBSMenuRect Detail;
	};

	/** Touches d'onglet encore libres. */
	TArray<FString> TabKeys() const;
	/** Prix alignés à droite, ce qui manque en rouille : la ligne dit d'elle-même ce qu'elle coûte. Renvoie la largeur prise. */
	float PaintPrice(IBSMenuCanvas& C, float Right, float Y, const FBSForgeSheetRow& Row) const;
	/** Phrase de l'onglet Objets. */
	FString ItemsHint() const;

	FBSForgeSheet Sheet;
	bool bClosedByInteract = false;
	bool bItems = false;
	/** Mutations propres au héros : troisième onglet, absent quand la forge n'en propose pas. */
	bool bMutations = false;
	int32 ItemIndex = -1;
	int32 Selected = -1;
	/** Ligne d'arme gardée quand on passe par l'autre onglet. */
	int32 WeaponRow = -1;
	FString Status;
	bool bStatusOk = true;
	float StatusAt = -10.f;
	/** Instant de la dernière frappe ; ligne et rang forgés, bourse d'avant. */
	float StrikeAt = -10.f;
	FString StruckAction;
	int32 StruckRank = 0;
	TArray<int32> PurseBefore;
	float UnlockAt = -10.f;
	/** Changement de ligne, d'objet ou d'onglet : la fiche se repose. */
	float ChangeAt = -10.f;
	/** Brasier : objet dont on tient la touche, depuis combien de temps ; vide : aucun maintien. */
	FString HoldAction;
	float HoldS = 0.f;
	bool bHoldByPointer = false;

	const TArray<FBSForgeSheetRow>& Rows() const;
	FLayout Layout() const;
	void Choose(int32 Index, bool bSilent = false);
	void StepRow(int32 Way);
	void StepItem(int32 Way);
	/** 0 arme, 1 mutations, 2 objets. */
	void SetTab(int32 Tab);
	void StepTab(int32 Way);
	int32 TabIndex() const { return bItems ? 2 : (bMutations ? 1 : 0); }
	FBSMenuRect RowRect(const FLayout& L, int32 Index) const;
	/** Mot d'une ligne déjà prise. */
	FString DoneWord(const FBSForgeSheetRow& Row) const;
	/** bPointer : demandé par un clic sur le bouton ; le quitter arrête un maintien. */
	void Pay(bool bPointer = false);
	/** Brasier : le maintien avance, ou s'arrête si la ligne, le prix ou le pointeur ont bougé. */
	void TickHold(float Dt);
	FString Verb() const;
	/** 1 à la frappe, 0 quand le métal est froid. */
	float Heat() const;

	void PaintHeader(IBSMenuCanvas& C, const FLayout& L) const;
	void PaintRows(IBSMenuCanvas& C, const FLayout& L) const;
	void PaintMutations(IBSMenuCanvas& C, const FLayout& L) const;
	void PaintWeapon(IBSMenuCanvas& C, const FLayout& L) const;
	void PaintItem(IBSMenuCanvas& C, const FLayout& L) const;
	/** Gerbe du coup de marteau, éteinte à Reach px de X. */
	void PaintSparks(IBSMenuCanvas& C, float X, float Y, float Reach) const;
	void PaintDetail(IBSMenuCanvas& C, const FLayout& L) const;
	void PaintFooter(IBSMenuCanvas& C, const FLayout& L) const;
};
