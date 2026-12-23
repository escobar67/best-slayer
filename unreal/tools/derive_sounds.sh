#!/usr/bin/env bash
# Sons propres à la version Unreal (contrôle AAA, 2026-12-23 : S26 refus, E27 Soigneur et Volant), dérivés de la banque
# Godot (assets/audio/sfx, jamais modifiée) ou synthétisés. Sortie : unreal/BestSlayer/Audio/sfx/ue_*.wav (48 kHz, mono).
# Les événements qui les jouent sont dans unreal/BestSlayer/Data/audio_cues.json > audio_overlay ; import_audio.py les importe.
# Relancer : bash unreal/tools/derive_sounds.sh (écrase les fichiers ; bruits à graine fixe ; le rendu peut varier un peu
# selon la version de ffmpeg : écouter avant de remplacer).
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
# lufs <fichier> <LUFS> : sonie intégrée ramenée à <LUFS>, crêtes tenues à -1 dBFS (limiteur sans renormalisation)
lufs() {
	local l; l=$(ffmpeg -nostdin -i "$1" -af "apad=pad_dur=0.5,ebur128" -f null - 2>&1 | grep -E '^\s+I:' | tail -1 | awk '{print $2}')
	ff -i "$1" -af "volume=$(python3 -c "print(round($2-($l),2))")dB,alimiter=limit=0.89:level=0:latency=1:attack=1:release=40" -c:a pcm_s16le "$1.tmp.wav" && mv "$1.tmp.wav" "$1"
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
peak "$out/ue_ui_refuse_1.wav" -3

# --- Soigneur : organique et mouillé, jamais cristallin (pas de parenté avec les récompenses), ni Tireur ni boss -------
# Matières : battement sourd (synthèse), souffle rose filtré (anoisesrc, graine fixe), claques basses ; la voix seule
# vient d'une prise d'ennemi (Tireur très transposé et modulé).
beat="aevalsrc='0.9*exp(-t*22)*sin(2*PI*(58*t-30*t*t)) + gte(t\,0.2)*0.75*exp(-(t-0.2)*22)*sin(2*PI*(52*(t-0.2)-26*(t-0.2)*(t-0.2)))':s=48000:d=0.6"
# Annonce (2 variantes) : claque humide immédiate, puis souffle aspiré qui monte (bande 500 → 2 200 Hz) : le soin se prépare
for v in 1 2; do
	seed=$((10+v)); hi=$((2000+300*v))
	ff -i "$src/enemy_tank_hit_$((2*v-1)).ogg" -f lavfi -i "anoisesrc=d=0.75:c=pink:r=48000:a=0.6:seed=$seed" -filter_complex \
		"[0:a]$trim,$(pitch 0.7),lowpass=f=1400,volume=1.3[a];[1:a]bandpass=f=900:w=1.2,highpass=f=400,lowpass=f=$hi,afade=t=in:st=0.02:d=0.45:curve=exp,afade=t=out:st=0.6:d=0.15,volume=2.2[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 -c:a pcm_s16le "$out/ue_soigneur_telegraph_$v.wav"
	lufs "$out/ue_soigneur_telegraph_$v.wav" -17
done
# Soin (2 variantes) : double battement sourd (cœur) sous une expiration qui s'ouvre puis retombe ; trait propre, lisible
for v in 1 2; do
	seed=$((20+v)); f0=$((1300+250*v))
	ff -f lavfi -i "$beat" -f lavfi -i "anoisesrc=d=0.7:c=pink:r=48000:a=0.7:seed=$seed" -filter_complex \
		"[0:a]lowpass=f=220,volume=1.6[a];[1:a]bandpass=f=$f0:w=0.9,afade=t=in:d=0.18,afade=t=out:st=0.3:d=0.38,aecho=0.6:0.4:45:0.3[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 -c:a pcm_s16le "$out/ue_soigneur_soin_$v.wav"
	lufs "$out/ue_soigneur_soin_$v.wav" -17
done
# Voix : Tireur très transposé (0,72) et modulé : hors de la plage de hauteur du Tireur (0,91-1,09)
for i in 1 2 3; do
	ff -i "$src/enemy_tireur_voc_$i.ogg" -af "$trim,$(pitch 0.72),vibrato=f=9:d=0.45,lowpass=f=2600,aecho=0.5:0.3:18:0.2" -ac 1 "$out/ue_soigneur_voc_$i.wav"
	peak "$out/ue_soigneur_voc_$i.wav" -1.5
done
# Touché : claque grave (Tank 0,8) + écrasement mouillé (bruit filtré 40 ms) ; masse : coup sourd du Tank adouci
for i in 1 2 3; do
	ff -i "$src/enemy_tank_hit_$i.ogg" -f lavfi -i "anoisesrc=d=0.06:c=pink:r=48000:a=0.5:seed=$((30+i))" -filter_complex \
		"[0:a]$trim,$(pitch 0.8),lowpass=f=3800[a];[1:a]bandpass=f=750:w=1.5,afade=t=out:d=0.05[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 "$out/ue_soigneur_hit_$i.wav"
	peak "$out/ue_soigneur_hit_$i.wav" -1.5
	ff -i "$src/enemy_tank_body_$i.ogg" -af "$trim,$(pitch 0.92),lowpass=f=1800" -ac 1 "$out/ue_soigneur_body_$i.wav"
	peak "$out/ue_soigneur_body_$i.wav" -1.5
done
# Mort : râle grave qui retombe dans un souffle qui se vide (bruit rose descendant)
for i in 1 2; do
	ff -i "$src/enemy_tireur_death_$i.ogg" -f lavfi -i "anoisesrc=d=0.9:c=pink:r=48000:a=0.5:seed=$((40+i))" -filter_complex \
		"[0:a]$trim,$(pitch 0.74),lowpass=f=2400[a];[1:a]lowpass=f=900,afade=t=in:d=0.15,afade=t=out:st=0.35:d=0.5,adelay=200|200[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 -c:a pcm_s16le "$out/ue_soigneur_death_$i.wav"
	peak "$out/ue_soigneur_death_$i.wav" -1.5
done

# --- Volant : léger, aigu, rapide ; cri d'oiseau-machine ---------------------------------------------------------------
# Annonce du piqué (2 variantes) : cri de rapace synthétique (glissando, attaque 3 ms, rauque) sur un souffle d'air
# qui fend (bruit rose filtré) et un claquement métallique bref : une créature qui plonge, pas un son d'interface
for v in 1 2; do
	f1=$((2700+300*v)); g=$((2500+250*v))
	ff -f lavfi -i "aevalsrc='min(t/0.003\,1)*exp(-t*7)*clip((0.3-t)/0.02\,0\,1)*(sin(2*PI*($f1*t-$g*t*t))+0.35*sin(2*PI*2*($f1*t-$g*t*t))+0.2*sin(2*PI*3.01*($f1*t-$g*t*t)))*(1+0.45*sin(2*PI*41*t))':s=48000:d=0.3" \
		-f lavfi -i "anoisesrc=d=0.3:c=pink:r=48000:a=0.8:seed=$((50+v))" -i "$src/enemy_faucheur_hit_2.ogg" -filter_complex \
		"[0:a]highpass=f=600[a];[1:a]bandpass=f=1800:w=1.4,afade=t=in:d=0.02,afade=t=out:st=0.12:d=0.16,volume=0.9[n];[2:a]$trim,$(pitch 1.6),highpass=f=1500,volume=0.5[b];[a][n][b]amix=inputs=3:duration=first:normalize=0,aecho=0.5:0.3:31:0.15" \
		-ac 1 -c:a pcm_s16le "$out/ue_volant_telegraph_$v.wav"
	lufs "$out/ue_volant_telegraph_$v.wav" -16
done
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
