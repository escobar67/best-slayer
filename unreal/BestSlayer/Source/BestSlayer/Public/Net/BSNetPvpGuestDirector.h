#pragma once

#include "CoreMinimal.h"
#include "PvP/BSDebordementSends.h"
#include "PvP/BSPvpDirector.h"
#include "PvP/BSPvpMirror.h"
#include "BSNetPvpGuestDirector.generated.h"

/**
 * Partie de Débordement chez un invité : le même directeur que chez l'hôte pour les Fanaux, les Brèches, les effets, les
 * sons et la fin, mais aucune règle. FBSNetGuestWorld lui donne les héros, l'état de l'hôte, ses évènements et ses monstres.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetPvpGuestDirector : public ABSPvpDirector
{
	GENERATED_BODY()

public:
	/** Un héros assis par le réseau, posé à sa place de départ : la Rank-ième des Count de son équipe. */
	void SeatFromNet(int32 Slot, const FString& HeroId, bool bBot, ACharacter& Body, int32 Rank, int32 Count);
	/** Relevé de l'hôte ; le dernier arrivé sert au prochain pas. */
	void HearState(const FBSPvpMirrorState& Told);
	void HearFact(const FBSPvpEvent& Fact);
	/** Un monstre de la partie vient d'arriver ici ; M : ce que l'hôte en dit. bLive faux : il était déjà là. */
	void HearFoe(ABSEnemyBase& Enemy, const FBSPvpMonster& M, bool bLive);
	void HearForge(int32 Slot, bool bGreat) { ShowForged(Slot, bGreat); }
	/** Transformation d'un des quatre. bQuiet : reprise en cours de partie, elle est posée sans être fêtée. */
	void HearForm(int32 Slot, const FBSTransformationDef& Form, bool bQuiet);
	/** Renvoyé ou revenu chez lui : son corps suit l'hôte, il reste le regard, les éclats et le son. */
	void HearHome(int32 Slot, float GuardS);
	/** Boss commun sorti chez l'hôte. */
	void HearBoss(ABSBossBase* Big);
	/** Le réseau retire cette copie. Vrai : le directeur la garde le temps qu'elle s'enfonce, puis l'efface. */
	bool KeepsLeaving(const AActor& Actor) const;
	/** Le joueur vient d'être touché depuis From, selon l'hôte. */
	void HearHurt(const FVector& From);
	void NoteKill(int32 Slot);
	/** Ce que le salon et l'instantané savent d'un joueur. */
	void NoteMate(int32 Slot, int32 Level, bool bAway);
	/** Bilan de l'hôte : ferme la partie si son évènement s'est perdu. */
	void Conclude(EBSPvpWinner Winner, const FString& Reason);
	/** Liaison perdue : tout se fige, sans vainqueur ni écran de victoire. */
	void Freeze();

	virtual void Tick(float DeltaSeconds) override;
	virtual void Abandon() override;
	virtual IBSPvpDesk& Desk() override;
	virtual bool HurtOrigin(float AgeS, FVector& Out) const override;

	/** Tick de l'hôte auquel la prochaine trame du héros prédit sera jouée. */
	TFunction<double()> HostTick;
	/** Envoi demandé ou confirmé par le joueur. */
	TFunction<void(const FBSPvpAsk&)> OnAsk;
	TFunction<void()> OnAbandon;
	/** Comptoir du joueur ; vit au moins autant que la partie. */
	IBSPvpDesk* NetDesk = nullptr;
	/** Reprise en cours de partie : ni arrivée, ni annonce de ce qui était déjà là. */
	bool bResumed = false;

protected:
	virtual void BeginPlay() override;
	/** Les corps viennent du réseau (SeatFromNet). */
	virtual void SeatFighters() override {}
	virtual bool TryStart() override;
	virtual void Step(float Dt) override;
	virtual void Play(const FBSPvpEvent& E) override;

private:
	struct FKnown
	{
		int32 Slot = 0;
		int32 Level = 1;
	};
	void WireGuest(FBSPvpFighter& F);
	/** Coup montré tout de suite sur le héros adverse que le joueur touche ; 1 : montré. */
	int32 Foresee(int32 Slot, const FBSHitPacket& Packet) const;
	void ShowParty();
	void ShowFoes();
	void SyncTags();
	/** Malédictions, cadeaux et boss tenus par l'état : une reprise ou un évènement perdu ne laisse rien derrière. */
	void SyncCourt();
	void ShowBlast(const FBSPvpEvent& E);

	FBSPvpMirrorState Told;
	bool bTold = false;
	bool bFresh = false;
	TArray<FBSPvpEvent> Facts;
	TArray<FBSPvpMonster> Foes;
	TArray<FKnown> Known;
	/** Cadeaux déjà partis : un état plus ancien ne les fait pas revenir. */
	TArray<int32> GiftsGone;
	bool bHeavyShown[2] = {false, false};
	bool bFogShown = false;
	bool bGlided = false;
	/** Horloge de l'hôte déjà atteinte : elle ne recule pas pour une secousse de la liaison. */
	double Reached = 0.0;
	FBSFanalHitLimiter Taps[2];
	FVector HurtFrom = FVector::ZeroVector;
	double HurtAt = -1.0;
};
