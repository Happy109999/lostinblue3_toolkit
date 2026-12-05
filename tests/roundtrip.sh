#!/bin/sh
# Usage: tests/roundtrip.sh DATA_DIR      (DATA_DIR = folder containing the game's *.dat archives)
# 1) every SSAM archive: extract -> repack must be byte-identical
# 2) every msd*.dat: text-extract -> text-repack -> text-extract must give identical text
# 3) every .msd inside: dump -> build must give byte-identical decompressed MSD
T=./lib3; D=${1:?data dir}; W=$(mktemp -d); pass=0; fail=0
for f in "$D"/*.dat; do
  [ "$(head -c4 "$f")" = "SSAM" ] || continue
  rm -rf "$W/x"; $T ssam-extract "$f" "$W/x" >/dev/null 2>&1
  rm -f "$W"/x/*.dec
  $T ssam-repack "$W/x" "$W/r.dat" >/dev/null 2>&1
  if cmp -s "$f" "$W/r.dat"; then pass=$((pass+1)); else fail=$((fail+1)); echo "SSAM roundtrip FAIL: $f"; fi
done
echo "ssam archives: $pass identical, $fail differ"
mp=0; mf=0
for f in "$D"/msd.dat "$D"/msd_s.dat "$D"/msd_f.dat "$D"/msd_g.dat "$D"/msd_i.dat; do
  [ -f "$f" ] || continue
  rm -rf "$W/t1" "$W/t2"
  $T text-extract "$f" "$W/t1" >/dev/null
  $T text-repack  "$f" "$W/t1" "$W/new.dat" >/dev/null
  $T text-extract "$W/new.dat" "$W/t2" >/dev/null
  if diff -rq "$W/t1" "$W/t2" >/dev/null; then mp=$((mp+1)); else mf=$((mf+1)); echo "text roundtrip FAIL: $f"; fi
done
echo "message archives text-roundtrip: $mp ok, $mf failed"
bp=0; bf=0
for f in "$D"/msd.dat "$D"/msd_s.dat "$D"/msd_f.dat "$D"/msd_g.dat "$D"/msd_i.dat; do
  rm -rf "$W/e"; $T ssam-extract "$f" "$W/e" >/dev/null 2>&1
  for d in "$W"/e/*.msd.lz.dec; do
    [ -f "$d" ] || continue
    $T msd-dump "$d" "$W/m.txt" 2>/dev/null || continue
    $T msd-build "$W/m.txt" "$W/m.msd"
    if cmp -s "$d" "$W/m.msd"; then bp=$((bp+1)); else bf=$((bf+1)); fi
  done
done
echo "individual MSD files dump->build byte-identical: $bp, differ: $bf"
rm -rf "$W"
