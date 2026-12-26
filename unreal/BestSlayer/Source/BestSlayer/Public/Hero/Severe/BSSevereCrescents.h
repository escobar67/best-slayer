#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroWorld.h"
#include "Hero/Severe/BSSevereConfig.h"

/**
 * Croissants de Sévère, portés de `src/gameplay/player/severe_crescents.gd` (GDD Héros & compétences, Sévère ;
 * décision du créateur du 2026-11-12 : un clic lance UN croissant, à gauche puis à droite ; quand tous sont partis,
 * le clic suivant les écarte = finisher). Les positions sont celles du monde (m, Z en haut) : les fragments visibles
 * suivent EXACTEMENT les trajectoires des requêtes de collision.
 *
 * Phases d'un croissant :
 * | Phase     | Entrée                                   | Sortie                                                   |
 * |-----------|------------------------------------------|----------------------------------------------------------|
 * | Orbit     | départ, fin d'un retour                  | Cast → Outbound ; Slam → Slam ; ChargeUltimate → Charging |
 * | Outbound  | Cast (coup 0 ou 1)                       | arrivée ou mur → Parked                                  |
 * | Parked    | fin de l'aller                           | pose écoulée (sans écart armé) → Returning ; écart → Split |
 * | Split     | tous posés et écart armé (coup 2)        | arrivée ou mur → Returning                               |
 * | Charging  | préparation de l'ultime                  | ReleaseUltimate → Ultimate                               |
 * | Ultimate  | sortie de l'ultime                       | arrivée → Returning                                      |
 * | Slam      | Frappe céleste                           | arrivée → Returning                                      |
 * | Returning | fin d'une course                         | arrivée → Orbit                                          |
 *
 * Repère : l'orbite est calculée dans le repère Godot du modèle (−Z devant, X à droite, Y en haut), puis passée au
 * repère Unreal (X devant, Y à droite, Z en haut) par (x, y, z) → (−z, x, y) et tournée du lacet du corps.
 */
class BESTSLAYER_API IBSSevereCrescentHandler
{
public:
	virtual ~IBSSevereCrescentHandler() = default;
	/** `on_hit(enemy, step, origin)` : Step 0, 1, 2 (combo) ou UltimateHit (vague de l'ultime). */
	virtual void OnCrescentHit(uint64 Enemy, int32 Step, const FVector& Origin) = 0;
	/** `on_split(center)` : les croissants s'écartent (finisher), Center = moyenne de leurs positions. */
	virtual void OnCrescentSplit(const FVector& Center) = 0;
	/** Un croissant a renvoyé une orbe ennemie (Contre-sort). */
	virtual void OnProjectileReflected(uint64 Orb) = 0;
};

class BESTSLAYER_API FBSSevereCrescents
{
public:
	enum class EPhase : uint8 { Orbit, Outbound, Parked, Split, Charging, Ultimate, Returning, Slam };

	/** Pas de coup « vague de l'ultime » (`ULTIMATE_HIT`). */
	static constexpr int32 UltimateHit = 3;

	struct FFragment
	{
		/** Rang dans la chaîne (0 = tête) = ordre de lancer. */
		int32 Slot = 0;
		/** Côté du lancer (0 = gauche, 1 = droite) = coup du combo. */
		int32 Volley = 0;
		/** Rang de son côté (place dans l'éventail du lancer). */
		int32 Rank = 0;
		/** −1 à gauche, +1 à droite. */
		float Side = -1.f;
		int32 Step = 0;
		EPhase Phase = EPhase::Orbit;
		float Elapsed = 0.f;
		float Hold = 0.f;
		FVector Pos = FVector(0, 0, 0);
		FVector Start = FVector(0, 0, 0);
		FVector Control = FVector(0, 0, 0);
		FVector End = FVector(0, 0, 0);
		FVector Direction = FVector(1, 0, 0);
		TArray<uint64> Hits;
		/** Retour brûlant : il a pris une pulsation du Sceau pendant ce retour. */
		bool bBurning = false;
		TArray<uint64> BurnHits;
		/** Coup que ce retour rattrape (`attack.return_radius`) : -1 aucun, 2 celui du finisher, sinon seulement son lancer. */
		int32 CatchStep = -1;
		/** Position au tick précédent (lue par le kit pour balayer le retour). */
		FVector LastPos = FVector(0, 0, 0);
	};

	/** Vague de l'ultime (`cone_state`) : valide seulement si bActive. */
	struct FCone
	{
		bool bActive = false;
		FVector Origin = FVector(0, 0, 0);
		FVector Direction = FVector(1, 0, 0);
		float Reach = 0.f;
		float HalfAngleDeg = 0.f;
	};

	void Configure(const FBSSevereConfig& InConfig);
	/** Pose du corps du tick (pieds, lacet Unreal en degrés) : l'orbite et la charge s'y accrochent. */
	void SetBody(const FVector& Feet, float YawDeg);

	/** Nombre = 2 + Extra (sans plafond). Un changement de nombre les rappelle tous en orbite. */
	void SetExtraFragments(int32 Extra);
	/** Le fil : la cible touchée au bout de la course l'est par le croissant qui s'écarte, pas par son retour. */
	bool IsOnEdge() const { return bOnEdge; }
	/** Vitesse d'attaque du héros : le vol suit le geste (FBSSevereConfig::FlightHasteFloor), la portée ne change pas. */
	void SetHaste(float Haste);
	/** Part de leur durée que gardent l'attente, l'aller, l'écart et le retour (1 = vol normal). */
	float FlightPace() const { return Pace; }
	/** Replace les croissants sur la chaîne, autour du corps actuel. */
	void SnapToOrbit();
	/** Fait flotter le modèle (appelé par Tick) ; morte, il se pose au sol. */
	void UpdateLift(float Dt, bool bDead);
	/** Hauteur du modèle flottant au-dessus des pieds (m). */
	float GetLift() const { return Lift; }
	int32 Count() const { return Fragments.Num(); }
	float FinisherBonus() const;

	/** Prochain coup : 0 ou 1 (lance le suivant, à gauche ou à droite), 2 (finisher) ou −1 (retour, écart en cours). */
	int32 NextStep() const;
	/** Croissants encore en orbite (aide du HUD : « Croissants à lancer n / total »). */
	int32 ReadyCount() const;
	/** Les croissants partis attendent au moins Duration + 0,10 s (préparation d'un coup). */
	void Reserve(float Duration);
	/** Lance le prochain croissant (Step 0 ou 1) vers Direction, ou arme l'écart (2). Faux : rien ne part. */
	bool Cast(int32 Step, const FVector& Direction);
	/** Frappe céleste : les croissants en orbite piquent vers Ground en Duration s (visuel seulement). */
	void Slam(const FVector& Ground, float Duration);
	void ChargeUltimate();
	/** Sortie de l'ultime : vague en cône depuis Origin (sol) + croissants en éventail. */
	void ReleaseUltimate(const FVector& Dir, float Distance, float HalfAngleDeg, float TravelTime, const FVector& Origin,
		const IBSHeroWorld& World);
	/** Vague seule (seconde vague de « Double couronne »), mêmes touches que l'ultime. */
	void ReleaseCone(const FVector& Dir, float Distance, float HalfAngleDeg, float TravelTime, const FVector& Origin);
	/** Avance d'un pas : vague, écart, croissants. Touches et renvois passent par Handler. */
	void Tick(float Dt, IBSHeroWorld& World, IBSSevereCrescentHandler& Handler);
	void Reset();
	/** Fin de partie : vague et écart s'arrêtent, les croissants partis reviennent en orbite sans plus rien toucher. */
	void Recall();

	TArray<FFragment>& GetFragments() { return Fragments; }
	const TArray<FFragment>& GetFragments() const { return Fragments; }
	FCone ConeState() const;
	bool IsSplitPending() const { return bSplitPending; }
	float Clock() const { return ClockTime; }

	/** Point de l'orbite dans le repère GODOT du modèle (pur, testable) : `orbit_point(orbit, time, slot, total)`. */
	static FVector OrbitPointGodot(const FBSSevereOrbit& Orbit, float Time, int32 Slot, int32 Total);
	/** Passe un point du repère Godot du modèle au monde Unreal (pieds Feet, lacet YawDeg). */
	static FVector ModelToWorld(const FVector& GodotLocal, const FVector& Feet, float YawDeg);
	/** Bézier quadratique de `_curve` (lerp de lerps). */
	static FVector Curve(const FVector& S, const FVector& C, const FVector& E, float T);
	/** `AimRules.clamp_above_floor` : arrivée d'un tir jamais sous FloorZ + Clearance. */
	static FVector ClampAboveFloor(const FVector& Origin, const FVector& Dir, float Reach, float FloorZ, float Clearance);

private:
	/** Le retour coupe ce que l'aller a manqué : de près, les croissants se referment sur la cible comme une mâchoire. */
	void CatchMissed(FFragment& F, const FVector& Previous, IBSHeroWorld& World, IBSSevereCrescentHandler& Handler);
	bool bOnEdge = false;
	FVector ModelFeet() const { return BodyFeet + FVector(0, 0, Lift); }
	FVector OrbitPosition(const FFragment& F, float Ahead = 0.f) const;
	void Trajectory(FFragment& F, EPhase Phase, const FVector& Start, const FVector& Control, const FVector& Finish);
	void BeginReturn(FFragment& F);
	void StartSplit(IBSSevereCrescentHandler& Handler);
	bool Advance(FFragment& F, float Duration, int32 Step, TArray<uint64>& Hits, IBSHeroWorld& World,
		IBSSevereCrescentHandler& Handler);
	void TickCone(float Dt, IBSHeroWorld& World, IBSSevereCrescentHandler& Handler);
	void AssignVolleys();

	FBSSevereConfig Config;
	TArray<FFragment> Fragments;
	TArray<uint64> SplitHits;
	FVector BodyFeet = FVector(0, 0, 0);
	float BodyYawDeg = 0.f;
	float Lift = 0.f;
	float ClockTime = 0.f;
	bool bSplitPending = false;
	float SlamTime = 0.2f;
	float Pace = 1.f;

	bool bConeActive = false;
	FVector ConeOrigin = FVector(0, 0, 0);
	FVector ConeDirection = FVector(1, 0, 0);
	float ConeDistance = 0.f;
	float ConeHalfAngleDeg = 0.f;
	float ConeTravelTime = 0.34f;
	float ConeElapsed = 0.f;
	TArray<uint64> ConeHits;
	/** Durée de la course d'ultime des croissants (celle de la dernière vague lancée, `_cone_config.travel_time`). */
	float UltimateTravelTime = 0.34f;
};
