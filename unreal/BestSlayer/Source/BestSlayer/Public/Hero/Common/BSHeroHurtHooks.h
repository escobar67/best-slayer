#pragma once

#include "CoreMinimal.h"

/**
 * Coup reçu par un héros, vu par les modificateurs (IBSHeroHurtHook). Structure à part, sans lien avec un combat précis :
 * FBSHeroBody la remplit pour le roster, FBSHeroCombat peut la remplir pour le Fantassin. Mètres.
 */
struct FBSHeroHurtView
{
	/**
	 * Ennemi qui frappe ; 0 = inconnu (piège, zone, tireur déjà mort). Pour un tir, c'est le tireur (Godot n'en donne
	 * pas) : un effet réservé au corps à corps doit aussi vérifier bFromProjectile.
	 */
	uint64 SourceId = 0;
	/** Coup d'un projectile, pas d'un corps à corps. */
	bool bFromProjectile = false;
	/** Coup doux (brûlure, zone au sol) : aucune réaction. */
	bool bSoft = false;
	bool bPhysical = true;
	/** Origine du coup et pieds du héros. */
	FVector From = FVector(0, 0, 0);
	FVector HeroPosition = FVector(0, 0, 0);

	/** Dégâts bruts de l'ennemi, avant multiplicateurs et armure (`packet.base` de Godot). */
	float RawDamage = 0.f;
	/** Dégâts entiers après l'armure, avant tout modificateur. */
	int32 AfterArmor = 0;
	/** Dégâts retenus à cette étape (0 si tout est absorbé, parfois fractionnaires). */
	float Damage = 0.f;
	/** PV avant le coup. */
	float HealthBefore = 0.f;
	/** PV après le coup, relus avant chaque OnHeroHurt ; égal à HealthBefore tant que la perte n'est pas appliquée. */
	float HealthAfter = 0.f;
};

/**
 * Modificateur de coup reçu : objet, carte, augment ou mutateur. Il s'ajoute au corps du héros par AddHurtHook, et ne
 * remplit que les étapes utiles. Aucune étape n'est appelée pour un coup esquivé, réduit à 0 par l'armure, ou reçu mort.
 *
 * Ordre, comme `hero_hurt.gd > on_damage` :
 *   armure → ModifyHeroHurt → (coup mortel) PreventHeroDeath → perte de PV → OnHeroHurt → réactions → mort
 *
 * Une étape peut frapper des ennemis : si l'un d'eux riposte tout de suite, le coup imbriqué est résolu en entier avant la
 * suite, et s'il tue ou sauve le héros, le premier coup s'arrête là (UBSRosterKitComponent, lui, garde la riposte pour la
 * fin du tick).
 */
class IBSHeroHurtHook
{
public:
	virtual ~IBSHeroHurtHook() = default;

	/** Avant la perte de PV : renvoie les dégâts qui passent (bouclier, réduction, plafond). Par défaut, tout passe. */
	virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) { return Hurt.Damage; }

	/**
	 * Le coup viderait les PV. Vrai = mort annulée et coup terminé : ni perte de PV, ni OnHeroHurt, ni recul, ni
	 * interruption. Appeler d'abord SurviveLethalHit du héros (PV laissés, invulnérabilité), puis seulement les effets
	 * qui frappent ; sans cet appel, le héros reste à 1 PV sans invulnérabilité. Le premier modificateur qui répond vrai
	 * arrête la recherche.
	 */
	virtual bool PreventHeroDeath(const FBSHeroHurtView& Hurt) { return false; }

	/**
	 * Après la perte de PV, avant les réactions et la mort : renvoi de dégâts, onde, recharge. Appelée aussi si tout est
	 * absorbé (Damage = 0) et si le coup est mortel (HealthAfter = 0). Un soin donné ici sur un coup mortel sauve le héros,
	 * comme dans Godot : vérifier HealthAfter > 0 avant de soigner si ce n'est pas voulu.
	 */
	virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) {}
};

/** Suite à donner au coup après FBSHeroHurtHooks::Resolve. */
enum class EBSHeroHurtOutcome : uint8
{
	/** PV retirés : le combat joue ses réactions, puis la mort si les PV sont à 0. */
	Landed,
	/** Mort annulée par un modificateur : ni réaction, ni mort. */
	DeathPrevented,
	/** Un coup imbriqué a tué ou sauvé le héros, son résultat est déjà rendu : ni réaction, ni mort. */
	Interrupted
};

/**
 * Modificateurs branchés sur un héros. Vide = aucun effet. Ne possède pas les modificateurs : chacun se retire avant
 * d'être détruit. Tout est dans l'en-tête : aucun fichier à ajouter aux modules de test. Se brancher ou se retirer pendant un coup est permis (un nouveau ne sert qu'à l'étape suivante).
 */
class FBSHeroHurtHooks
{
public:
	/** Order croissant, puis ordre d'ajout (0 = objets communs ; plus grand = après eux). Un doublon est ignoré. */
	void Add(IBSHeroHurtHook* Hook, int32 Order = 0);
	void Remove(IBSHeroHurtHook* Hook);
	bool IsEmpty() const { return Entries.IsEmpty(); }

	/**
	 * Déroule tout le coup après l'armure et retire les PV. Hurt arrive avec AfterArmor et la description du coup ; il
	 * repart avec les dégâts passés et les PV. Health et bDead sont les champs du combat, relus à chaque étape.
	 */
	EBSHeroHurtOutcome Resolve(FBSHeroHurtView& Hurt, float& Health, const bool& bDead);
	/** Partie commune de SurviveLethalHit : PV laissés, bornés de 1 au maximum. L'invulnérabilité reste au combat. */
	void Survive(float& Health, float HealthLeft, float MaxHealth);

private:
	/** Fait passer Hurt.Damage par chaque modificateur ; jamais négatif. */
	void RunModify(FBSHeroHurtView& Hurt) const;
	/** Vrai si un modificateur annule la mort. */
	bool RunPreventDeath(const FBSHeroHurtView& Hurt) const;

	struct FEntry
	{
		IBSHeroHurtHook* Hook = nullptr;
		int32 Order = 0;
	};
	bool Has(const IBSHeroHurtHook* Hook) const;

	TArray<FEntry> Entries;
	/** Nombre de morts évitées : change si un coup imbriqué a sauvé le héros. */
	int32 Survivals = 0;
};

inline bool FBSHeroHurtHooks::Has(const IBSHeroHurtHook* Hook) const
{
	for (const FEntry& Entry : Entries)
	{
		if (Entry.Hook == Hook)
		{
			return true;
		}
	}
	return false;
}

inline void FBSHeroHurtHooks::Add(IBSHeroHurtHook* Hook, int32 Order)
{
	if (!Hook || Has(Hook))
	{
		return;
	}
	int32 At = 0;
	while (At < Entries.Num() && Entries[At].Order <= Order)
	{
		++At;
	}
	FEntry Entry;
	Entry.Hook = Hook;
	Entry.Order = Order;
	Entries.Insert(Entry, At);
}

inline void FBSHeroHurtHooks::Remove(IBSHeroHurtHook* Hook)
{
	for (int32 i = Entries.Num() - 1; i >= 0; --i)
	{
		if (Entries[i].Hook == Hook)
		{
			Entries.RemoveAt(i);
		}
	}
}

// Chaque étape parcourt une copie : un modificateur peut en brancher ou en retirer un autre pendant son appel. Un retiré
// (peut-être déjà détruit) n'est plus appelé.

inline void FBSHeroHurtHooks::RunModify(FBSHeroHurtView& Hurt) const
{
	const TArray<FEntry> Snapshot = Entries;
	for (const FEntry& Entry : Snapshot)
	{
		if (Has(Entry.Hook))
		{
			Hurt.Damage = FMath::Max(Entry.Hook->ModifyHeroHurt(Hurt), 0.f);
		}
	}
}

inline bool FBSHeroHurtHooks::RunPreventDeath(const FBSHeroHurtView& Hurt) const
{
	const TArray<FEntry> Snapshot = Entries;
	for (const FEntry& Entry : Snapshot)
	{
		if (Has(Entry.Hook) && Entry.Hook->PreventHeroDeath(Hurt))
		{
			return true;
		}
	}
	return false;
}

inline void FBSHeroHurtHooks::Survive(float& Health, float HealthLeft, float MaxHealth)
{
	Health = FMath::Clamp(HealthLeft, 1.f, FMath::Max(MaxHealth, 1.f));
	++Survivals;
}

inline EBSHeroHurtOutcome FBSHeroHurtHooks::Resolve(FBSHeroHurtView& Hurt, float& Health, const bool& bDead)
{
	const int32 SurvivalsBefore = Survivals;
	Hurt.Damage = static_cast<float>(Hurt.AfterArmor);
	Hurt.HealthBefore = Health;
	Hurt.HealthAfter = Health;
	RunModify(Hurt);
	if (bDead || Survivals != SurvivalsBefore)
	{
		Hurt.Damage = 0.f; // aucun PV retiré par ce coup-ci
		return EBSHeroHurtOutcome::Interrupted;
	}
	// Relus : un modificateur a pu soigner
	Hurt.HealthBefore = Health;
	Hurt.HealthAfter = Health;
	if (Health - Hurt.Damage <= 0.f)
	{
		const bool bPrevented = RunPreventDeath(Hurt);
		if (bDead)
		{
			Hurt.Damage = 0.f; // aucun PV retiré par ce coup-ci
			return EBSHeroHurtOutcome::Interrupted;
		}
		if (bPrevented)
		{
			if (Survivals == SurvivalsBefore)
			{
				Survive(Health, 1.f, 1.f);
			}
			Hurt.HealthAfter = Health;
			return EBSHeroHurtOutcome::DeathPrevented;
		}
		if (Survivals != SurvivalsBefore)
		{
			Hurt.Damage = 0.f; // aucun PV retiré par ce coup-ci
			return EBSHeroHurtOutcome::Interrupted;
		}
	}
	Health = FMath::Max(Health - Hurt.Damage, 0.f);
	const TArray<FEntry> Snapshot = Entries;
	for (const FEntry& Entry : Snapshot)
	{
		if (Has(Entry.Hook))
		{
			Hurt.HealthAfter = Health;
			Entry.Hook->OnHeroHurt(Hurt);
			if (bDead || Survivals != SurvivalsBefore)
			{
				return EBSHeroHurtOutcome::Interrupted;
			}
		}
	}
	Hurt.HealthAfter = Health;
	return EBSHeroHurtOutcome::Landed;
}
