#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Hero/Control/BSHeroInput.h"
#include "Hero/Control/BSHeroKitPort.h"
#include "Templates/Function.h"
#include "BSHeroInputComponent.generated.h"

/** D'où viennent les commandes du héros. */
UENUM(BlueprintType)
enum class EBSHeroInputSource : uint8
{
	/** Le contrôleur parle lui-même au volant : ce composant ne touche à rien. */
	None,
	/** Joueur de cette machine : TOUTES ses commandes passent par GetBuffer(), le contrôleur ne parle plus au volant. */
	Local,
	/** Motif déterministe (coop locale, essais), ou PilotFrame s'il est posé. */
	Bot,
	/** Trames venues d'ailleurs (réseau, rejeu), une par pas. */
	External
};

DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnHeroFrame, const FBSHeroInputFrame&);

/**
 * Commandes d'un héros, d'où qu'elles viennent : joueur, bot, réseau ou rejeu passent par la même trame
 * (FBSHeroInputFrame) et le même chemin jusqu'au kit (input_frame.gd, local_input.gd, bot_driver.gd, ADR-0010).
 *
 * Exemple (bot de l'emplacement 2) : Input->UseBot(2);
 * Exemple (réseau) : Input->Source = External; Input->Submit(Frame); puis le composant en applique une par pas.
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSHeroInputComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSHeroInputComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Commandes") EBSHeroInputSource Source = EBSHeroInputSource::None;

	/** Bot de l'emplacement Slot (1 à 4) : son motif est décalé de celui des autres. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Commandes") void UseBot(int32 Slot);

	/** Source externe : trame suivante. Un pas la consomme ; au-delà de MaxQueued, les plus vieilles sont fusionnées. */
	void Submit(const FBSHeroInputFrame& Frame);
	/** Applique Frame au kit tout de suite, pour un pas ; le réseau peut l'appeler lui-même, 0, 1 ou 2 fois par image. */
	void ApplyFrame(const FBSHeroInputFrame& Frame);
	/**
	 * Aucune trame n'est arrivée pour ce pas : la dernière continue sans ses appuis (player.gd). Une charge ne part pas
	 * toute seule pour 17 ms de retard. Le gel d'un invité prédit (ADR-0015) reste au réseau : il n'appelle rien.
	 */
	void ApplyMissing();

	/** Tampon du joueur local : Press, SetAttackHeld, SetMove, Hold (menu ouvert), CanStickLook. */
	FBSHeroInputBuffer& GetBuffer() { return Buffer; }
	FBSHeroBotScript& GetBot() { return Bot; }
	int32 GetTickIndex() const { return TickIndex; }
	/** Pas sans trame depuis la dernière reçue (source externe). */
	int32 GetMissedTicks() const { return MissedTicks; }

	/** Pilote d'un bot, avant le motif : remplit la trame et rend vrai (ex. pilote PvP). */
	TFunction<bool(int32 /*Tick*/, FBSHeroInputFrame&)> PilotFrame;
	/** Héros à terre qu'un bot peut relever ; vide : il n'en cherche pas. */
	TFunction<TArray<FBSDownedAlly>()> FindDowned;
	/** Visée du joueur local (degrés) ; sans elle, il vise dans l'axe de la caméra. */
	TFunction<bool(float& /*YawDeg*/, float& /*PitchDeg*/)> SolveAim;

	/** Vrai : le héros attend sur place, les trames partent quand même (l'arrivée retient les commandes). */
	TFunction<bool()> IsHeldBack;

	/** Une trame par pas de 60 Hz, numéros sans trou ni doublon : envoi au serveur, enregistrement d'un rejeu. */
	FBSOnHeroFrame OnFrame;

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	FBSHeroInputFrame BotFrame();
	void StepLocal(int32 Steps);
	void DriveKit(const FBSHeroInputFrame& Frame);
	/** Lit les commandes de cette image, pas de la précédente : passe après le contrôleur du moment. */
	void FollowController();
	TWeakObjectPtr<class AController> Followed;

	/** Trames gardées en attente : 100 ms, au-delà le retard se rattrape. */
	static constexpr int32 MaxQueued = 6;

	FBSHeroKitPort Kit;
	FBSHeroInputBuffer Buffer;
	FBSHeroFrameClock FrameClock;
	FBSHeroInputFrame LastFrame;
	FBSHeroBotScript Bot;
	TArray<FBSHeroInputFrame> Queue;
	int32 BotSlot = 1;
	int32 TickIndex = 0;
	int32 MissedTicks = 0;
	float Clock = 0.f;
};
