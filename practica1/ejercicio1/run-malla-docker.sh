#!/bin/bash
# Uso: ./run-malla-docker.sh [N] [M]   ej: ./run-malla-docker.sh 2 2
# Si se peta, se peta el docker (--rm lo borra solo), no tu ordenador.
set -e
N="${1:-2}"
M="${2:-2}"
IMG="malla-jaula"

docker build -t "$IMG" .

echo "== Lanzando $IMG $N $M con jaula: pids-limit=64 mem=256m cpus=0.5 timeout=6s =="
timeout 15s docker run --rm \
  --name "malla-$RANDOM" \
  --network none \
  --pids-limit 64 \
  --memory 256m --memory-swap 256m \
  --cpus 0.5 \
  --ulimit nproc=64:64 \
  --ulimit cpu=10 \
  "$IMG" "$N" "$M"
echo "EXIT:$?"
