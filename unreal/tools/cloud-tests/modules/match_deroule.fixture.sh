#!/usr/bin/env bash
# Module match_deroule : mêmes données aplaties que le module match.
bash "$BS_HERE/modules/match.fixture.sh"
# La chaîne épreuve, suspension, reprise lit les réglages d'Unreal et le profil : données du module foyer en plus
bash "$BS_HERE/modules/foyer.fixture.sh"
