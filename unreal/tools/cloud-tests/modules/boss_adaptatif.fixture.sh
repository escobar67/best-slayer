#!/usr/bin/env bash
# Mêmes données que les modules match (bosses.json aplati) et boss (attaques des boss).
bash "$(dirname "$0")/match.fixture.sh"
bash "$(dirname "$0")/boss.fixture.sh"
