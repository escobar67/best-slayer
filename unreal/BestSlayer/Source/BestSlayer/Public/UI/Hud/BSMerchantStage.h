#pragma once

#include "CoreMinimal.h"

class ABSMatchDirector;

/** Ouvre l'étal du marchand en écran : la partie est en pause tant qu'on lit. Solo seulement, une coop n'attend personne. */
namespace BSMerchantStage
{
	/** Faux : pas d'étal à portée, coop, ou un autre écran est ouvert. */
	bool Open(ABSMatchDirector& Director);
}
