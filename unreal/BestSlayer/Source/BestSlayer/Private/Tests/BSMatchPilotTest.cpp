// Cerveau du pilote de contrôle (BestSlayer.Match.Pilot*) : ce qu'il presse, et quand.

#include "BSTestMacros.h"

#include "Match/BSMatchPilotBrain.h"

namespace
{
	FBSPilotFoe MatchPilotFoe(int32 Id, double X, double Y)
	{
		FBSPilotFoe F;
		F.Id = Id;
		F.At = FVector2D(X, Y);
		return F;
	}

	FBSPilotView MatchPilotView()
	{
		FBSPilotView V;
		V.Dt = 1.f / 60.f;
		V.bDashReady = true;
		return V;
	}
}

BS_TEST(FBSMatchPilotZoneTest, "BestSlayer.Match.PilotZones")
{
	FBSPilotZone Disc;
	Disc.A = 3.f;
	BS_TRUE("dans le disque", Disc.Holds(FVector2D(2.0, 0.0), 0.f));
	BS_FALSE("hors du disque", Disc.Holds(FVector2D(3.2, 0.0), 0.f));
	BS_NEAR("sort par le plus court", Disc.WayOut(FVector2D(0.0, -2.0)).Y, -1.0, 1e-4);

	FBSPilotZone Lane;
	Lane.Shape = FBSPilotZone::EShape::Corridor;
	Lane.A = 10.f;
	Lane.B = 2.f;
	BS_TRUE("dans le couloir", Lane.Holds(FVector2D(5.0, 0.6), 0.f));
	BS_FALSE("à côté du couloir", Lane.Holds(FVector2D(5.0, 1.4), 0.f));
	BS_FALSE("derrière le couloir", Lane.Holds(FVector2D(-1.0, 0.0), 0.f));
	BS_NEAR("sort de côté, vers le bord le plus proche", Lane.WayOut(FVector2D(5.0, 0.6)).Y, 1.0, 1e-4);

	FBSPilotZone Ring;
	Ring.Shape = FBSPilotZone::EShape::Annulus;
	Ring.A = 4.f;
	Ring.B = 8.f;
	BS_FALSE("au centre de la couronne, à l'abri", Ring.Holds(FVector2D(1.0, 0.0), 0.f));
	BS_NEAR("près du bord intérieur, il rentre", Ring.WayOut(FVector2D(4.5, 0.0)).X, -1.0, 1e-4);
	BS_NEAR("près du bord extérieur, il sort", Ring.WayOut(FVector2D(7.5, 0.0)).X, 1.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSMatchPilotFightTest, "BestSlayer.Match.PilotFight")
{
	FBSMatchPilotBrain Brain;
	Brain.Configure(TEXT("fantassin"));
	FBSPilotView V = MatchPilotView();
	BS_NEAR("personne : il attend", Brain.Think(V).Move.Size(), 0.0, 1e-6);

	V.Foes.Add(MatchPilotFoe(7, 10.0, 0.0));
	FBSPilotOrder O = Brain.Think(V);
	BS_NEAR("il marche vers l'ennemi", O.Move.X, 1.0, 1e-4);
	BS_FALSE("trop loin pour frapper", O.bAttack);
	BS_EQ("il le regarde", O.TargetId, 7);

	V.Foes[0].At = FVector2D(2.0, 0.0);
	int32 Taps = 0;
	for (int32 i = 0; i < 60; ++i) { Taps += Brain.Think(V).bAttack ? 1 : 0; }
	BS_TRUE("cadence d'un joueur", Taps >= 4 && Taps <= 6);

	// Cible gardée : une autre à peine plus près ne la fait pas changer, une nettement plus près si
	V.Foes[0].At = FVector2D(4.0, 0.0);
	V.Foes.Add(MatchPilotFoe(8, 3.0, 0.0));
	BS_EQ("garde sa cible", Brain.Think(V).TargetId, 7);
	V.Foes[1].At = FVector2D(1.0, 0.0);
	BS_EQ("change pour la menace proche", Brain.Think(V).TargetId, 8);

	FBSMatchPilotBrain Gunner;
	Gunner.Configure(TEXT("severe"));
	V.Foes.Reset();
	V.Foes.Add(MatchPilotFoe(1, 2.0, 0.0));
	BS_TRUE("Sévère recule devant le corps à corps", Gunner.Think(V).Move.X < 0.0);
	// Elle se tenait à 8 m avec 7 m de portée : ses coups tombaient devant le boss, et le combat durait trois fois trop
	const FBSPilotStyle Reach = FBSPilotStyle::Of(TEXT("severe"));
	BS_TRUE("Sévère se tient à portée de ses croissants", Reach.KeepM + 1.f <= 7.f && Reach.AttackM <= 7.f);
	BS_PASS;
}

BS_TEST(FBSMatchPilotPowersTest, "BestSlayer.Match.PilotPowers")
{
	FBSMatchPilotBrain Brain;
	Brain.Configure(TEXT("demain_9"));
	FBSPilotView V = MatchPilotView();
	V.bSkillReady = true;
	V.Ultimate = 1.f;
	V.Foes.Add(MatchPilotFoe(1, 2.0, 0.0));
	FBSPilotOrder O = Brain.Think(V);
	BS_TRUE("compétence prête et à portée", O.bSkill);
	BS_FALSE("ultime gardé pour un groupe ou un boss", O.bUltimate);
	BS_FALSE("pas deux appuis de suite", Brain.Think(V).bSkill);
	V.Foes[0].bBoss = true;
	BS_TRUE("ultime sur le boss", Brain.Think(V).bUltimate);

	// Tout le kit doit sortir en vingt secondes de contact : attaque, maintien, saut
	bool bHeld = false;
	bool bJumped = false;
	for (int32 i = 0; i < 1200; ++i)
	{
		V.Me = FVector2D(0.1 * (i % 7), 0.0); // il bouge : jamais « bloqué »
		O = Brain.Think(V);
		bHeld = bHeld || O.bHold;
		bJumped = bJumped || O.bJump;
	}
	BS_TRUE("attaque maintenue montrée", bHeld);
	BS_TRUE("saut montré", bJumped);
	BS_PASS;
}

BS_TEST(FBSMatchPilotDodgeTest, "BestSlayer.Match.PilotDodge")
{
	FBSMatchPilotBrain Brain;
	Brain.Configure(TEXT("breche"));
	FBSPilotView V = MatchPilotView();
	V.Foes.Add(MatchPilotFoe(1, 2.0, 0.0));
	V.Foes[0].bWinding = true;
	FBSPilotOrder O = Brain.Think(V);
	BS_TRUE("dash quand l'ennemi proche prépare un coup", O.bDash);
	BS_NEAR("de côté", O.Move.X, 0.0, 1e-4);
	BS_FALSE("une esquive à la fois", Brain.Think(V).bDash);

	FBSMatchPilotBrain Fresh;
	V.Foes[0].bWinding = false;
	FBSPilotZone Zone;
	Zone.A = 4.f;
	Zone.Center = FVector2D(1.0, 0.0);
	Zone.Progress = 0.2f;
	V.Zones.Add(Zone);
	O = Fresh.Think(V);
	BS_TRUE("sort de la zone de danger", O.Move.X < -0.9);
	BS_FALSE("en marchant tant qu'il a le temps", O.bDash);
	V.Zones[0].Progress = 0.8f;
	BS_TRUE("au dash quand le coup arrive", Fresh.Think(V).bDash);

	V.bDead = true;
	O = Fresh.Think(V);
	BS_FALSE("à terre : aucun appui", O.bDash || O.bAttack || O.bSkill || O.bJump);
	BS_PASS;
}

BS_TEST(FBSMatchPilotGoalTest, "BestSlayer.Match.PilotGoal")
{
	FBSMatchPilotBrain Brain;
	Brain.Configure(TEXT("fantassin"));
	FBSPilotView V = MatchPilotView();
	V.bGoal = true;
	V.Goal = FVector2D(0.0, 10.0);
	V.Foes.Add(MatchPilotFoe(1, 15.0, 0.0));
	BS_NEAR("ennemis loin : il va au point d'intérêt", Brain.Think(V).Move.Y, 1.0, 1e-4);
	V.Foes[0].At = FVector2D(3.5, 0.0);
	BS_TRUE("ennemi proche : il se bat d'abord", Brain.Think(V).Move.Y < 0.9);

	bool bWent = false;
	for (int32 i = 0; i < 660 && !bWent; ++i)
	{
		V.Me = FVector2D(0.0, 0.02 * (i % 60));
		bWent = Brain.Think(V).Move.Y > 0.95;
	}
	BS_TRUE("mais ne laisse pas passer l'événement", bWent);

	V.bPrompt = true;
	V.Me = V.Goal;
	BS_TRUE("appuie sur [Interagir]", Brain.Think(V).bInteract);
	BS_FALSE("une fois par seconde au plus", Brain.Think(V).bInteract);

	// Boss et sbire : il regarde le boss, sauf si le sbire est sur lui
	FBSMatchPilotBrain Watch;
	V = MatchPilotView();
	V.Foes.Add(MatchPilotFoe(1, 6.0, 0.0));
	V.Foes.Add(MatchPilotFoe(2, -4.0, 0.0));
	V.Foes[0].bBoss = true;
	BS_TRUE("garde le boss à l'image", Watch.Think(V).TargetId == 1);

	// Obstacle : il pousse sans avancer, saute puis contourne
	FBSMatchPilotBrain Stuck;
	V = MatchPilotView();
	V.Foes.Add(MatchPilotFoe(1, 12.0, 0.0));
	bool bJump = false;
	for (int32 i = 0; i < 60; ++i) { bJump = bJump || Stuck.Think(V).bJump; }
	BS_TRUE("saute quand il est bloqué", bJump);
	BS_TRUE("et contourne", FMath::Abs(Stuck.Think(V).Move.Y) > 0.5);

	// Bord de l'arène
	FBSMatchPilotBrain Edge;
	V = MatchPilotView();
	V.Me = FVector2D(24.0, 0.0);
	BS_TRUE("revient vers le centre", Edge.Think(V).Move.X < -0.5);
	V.HalfSizeM = 20.f;
	V.Me = FVector2D(18.2, 3.0);
	V.Foes.Add(MatchPilotFoe(1, 24.0, 3.0));
	V.Foes[0].bBoss = true;
	BS_TRUE("mais va chercher un boss resté au bord", FBSMatchPilotBrain().Think(V).Move.X > 0.5);
	BS_PASS;
}
