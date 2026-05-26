#!/usr/bin/env bash
set -e

cd "$(dirname "$0")"

MODEL="${MODEL:-yolov5n.pt}"
SOURCE="${SOURCE:-8}"
WIDTH="${WIDTH:-320}"
HEIGHT="${HEIGHT:-240}"
IMGSZ="${IMGSZ:-320}"
CONF="${CONF:-0.25}"

python3 app.py \
  --model "$MODEL" \
  --source "$SOURCE" \
  --width "$WIDTH" \
  --height "$HEIGHT" \
  --imgsz "$IMGSZ" \
  --conf "$CONF" \
  "$@"
