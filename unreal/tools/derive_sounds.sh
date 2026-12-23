#!/usr/bin/env bash
# Sons propres à la version Unreal (contrôle AAA, 2026-12-23 : S26 refus, E27 Soigneur et Volant), dérivés de la banque
# Godot (assets/audio/sfx, jamais modifiée) ou synthétisés. Sortie : unreal/BestSlayer/Audio/sfx/ue_*.wav (48 kHz, mono).
# Les événements qui les jouent sont dans unreal/BestSlayer/Data/audio_cues.json > audio_overlay ; import_audio.py les importe.
# Relancer : bash unreal/tools/derive_sounds.sh (déterministe, écrase les fichiers).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
src="$here/../../assets/audio/sfx"
out="$here/../BestSlayer/Audio/sfx"
mkdir -p "$out"
ff() { ffmpeg -nostdin -hide_banner -loglevel error -y "$@"; }
# pitch <rapport> : hauteur ET durée changées (comme le pitch de Godot)
pitch() { echo "aresample=48000,asetrate=48000*$1,aresample=48000"; }
# Début net : le silence de tête des prises est retiré (attaque des télégraphes < 30 ms)
trim="silenceremove=start_periods=1:start_threshold=-45dB"
# peak <fichier> <dB> : ramène la crête à <dB> (deux passes, sans limiteur qui renormalise)
peak() {
	local m; m=$(ffmpeg -nostdin -i "$1" -af volumedetect -f null - 2>&1 | sed -n 's/.*max_volume: \([-0-9.]*\) dB/\1/p')
	ff -i "$1" -af "volume=$(python3 -c "print(round($2-($m),2))")dB" -c:a pcm_s16le "$1.tmp.wav" && mv "$1.tmp.wav" "$1"
}
# Fin à zéro garantie : court fondu final sur les 12 dernières ms
tail0() {
	local d; d=$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$1")
	ff -i "$1" -af "afade=t=out:st=$(python3 -c "print(max(0,$d-0.012))"):d=0.012" -c:a pcm_s16le "$1.tmp.wav" && mv "$1.tmp.wav" "$1"
}

# --- Refus (interface) : deux notes boisées descendantes, sèches, 0,3 s ; distinct de la validation (hero_lock) -------
# Enveloppes à rampe (4 ms à l'attaque, 10 ms de sortie pour la 1re note) : aucun clic ; chaque note part en phase nulle
ff -f lavfi -i "aevalsrc='min(t/0.004\,1)*exp(-t*26)*clip((0.09-t)/0.01\,0\,1)*(sin(2*PI*370*t)+0.32*sin(2*PI*1110*t)) + gte(t\,0.1)*min((t-0.1)/0.004\,1)*exp(-(t-0.1)*15)*(sin(2*PI*247*(t-0.1))+0.32*sin(2*PI*741*(t-0.1)))':s=48000:d=0.34" \
	-af "lowpass=f=2600,aecho=0.6:0.25:23:0.12" -ac 1 -c:a pcm_s16le "$out/ue_ui_refuse_1.wav"
peak "$out/ue_ui_refuse_1.wav" -3; tail0 "$out/ue_ui_refuse_1.wav"

# --- Soigneur : organique et mouillé, jamais cristallin (pas de parenté avec les récompenses) -------------------------
# Annonce : claque humide immédiate (attaque nette) puis gargouillis qui monte (le soin se prépare)
ff -i "$src/enemy_tireur_hit_1.ogg" -ss 0.4 -t 1.0 -i "$src/mc_gargouille_loop.wav" -filter_complex \
	"[0:a]$trim,$(pitch 0.62),lowpass=f=1500,volume=1.4[a];[1:a]$(pitch 1.35),highpass=f=180,afade=t=in:d=0.12,afade=t=out:st=0.56:d=0.17[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
	-ac 1 -c:a pcm_s16le "$out/ue_soigneur_telegraph_1.wav"
peak "$out/ue_soigneur_telegraph_1.wav" -1; tail0 "$out/ue_soigneur_telegraph_1.wav"
# Soin : souffle aspiré (voix inversée, grave) qui s'ouvre en pulsation sourde
ff -i "$src/enemy_tireur_voc_1.ogg" -af "areverse,$(pitch 0.7),lowpass=f=1800,aecho=0.7:0.5:60|110:0.35|0.2,afade=t=in:d=0.25,volume=2.2" -ac 1 "$out/ue_soigneur_soin_1.wav"
ff -i "$src/enemy_tireur_voc_2.ogg" -af "areverse,$(pitch 0.66),lowpass=f=1600,aecho=0.7:0.5:70|130:0.35|0.2,afade=t=in:d=0.25,volume=2.2" -ac 1 "$out/ue_soigneur_soin_2.wav"
# Voix : gargouillement vibrant
for i in 1 2 3; do
	ff -i "$src/enemy_tireur_voc_$i.ogg" -af "$(pitch 0.84),vibrato=f=11:d=0.35,lowpass=f=3200" -ac 1 "$out/ue_soigneur_voc_$i.wav"
done
# Touché : claque molle et masse humide
for i in 1 2 3; do
	ff -i "$src/enemy_tireur_hit_$i.ogg" -af "$(pitch 0.88),lowpass=f=4200" -ac 1 "$out/ue_soigneur_hit_$i.wav"
	ff -i "$src/enemy_tireur_body_$i.ogg" -af "$(pitch 0.8),lowpass=f=2400" -ac 1 "$out/ue_soigneur_body_$i.wav"
done
# Mort : râle qui retombe dans un gargouillis
for i in 1 2; do
	ff -i "$src/enemy_tireur_death_$i.ogg" -ss 0 -t 0.9 -i "$src/mc_gargouille_loop.wav" -filter_complex \
		"[0:a]$(pitch 0.82)[a];[1:a]$(pitch 1.2),afade=t=in:d=0.2,afade=t=out:st=0.45:d=0.28,volume=0.6,adelay=180|180[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 "$out/ue_soigneur_death_$i.wav"
done

# --- Volant : léger, aigu, rapide ; cri d'oiseau-machine ---------------------------------------------------------------
# Annonce du piqué : sifflement de rapace synthétique (glissando 2,9 → 1,3 kHz, attaque 3 ms) sur un souffle métallique bref
ff -f lavfi -i "aevalsrc='min(t/0.003\,1)*exp(-t*7)*clip((0.3-t)/0.02\,0\,1)*(sin(2*PI*(2900*t-2700*t*t))+0.35*sin(2*PI*2*(2900*t-2700*t*t)))*(1+0.25*sin(2*PI*38*t))':s=48000:d=0.3" \
	-i "$src/enemy_faucheur_hit_2.ogg" -filter_complex "[0:a]highpass=f=600[a];[1:a]$trim,$(pitch 1.6),highpass=f=1500,volume=0.5[b];[a][b]amix=inputs=2:duration=first:normalize=0,aecho=0.5:0.3:31:0.15" \
	-ac 1 -c:a pcm_s16le "$out/ue_volant_telegraph_1.wav"
peak "$out/ue_volant_telegraph_1.wav" -1; tail0 "$out/ue_volant_telegraph_1.wav"
for i in 1 2 3; do
	ff -i "$src/enemy_faucheur_voc_$i.ogg" -af "$(pitch 1.38),highpass=f=350" -ac 1 "$out/ue_volant_voc_$i.wav"
	ff -i "$src/enemy_faucheur_hit_$i.ogg" -af "$(pitch 1.25),highpass=f=250" -ac 1 "$out/ue_volant_hit_$i.wav"
	ff -i "$src/enemy_faucheur_body_$i.ogg" -af "$(pitch 1.2),highpass=f=150" -ac 1 "$out/ue_volant_body_$i.wav"
done
for i in 1 2; do
	ff -i "$src/enemy_faucheur_death_$i.ogg" -af "$(pitch 1.3),highpass=f=200" -ac 1 "$out/ue_volant_death_$i.wav"
done
for f in "$out"/ue_*.wav; do tail0 "$f"; done
ls "$out" | wc -l
