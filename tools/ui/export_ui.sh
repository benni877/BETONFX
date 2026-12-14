#!/bin/bash
# Renders the four layers the plugin needs: static background, lit states, glass maps (content black / white).
set -e
cd /tmp/claude-0/sf
export NOSTEPWEAR=1 SURF=S4g BG=B8 MARGIN=28 PSTYLE=P1 LIGHT=1 VIG=PO REAL=1 EXPDIR=/tmp/claude-0/sf/export
mkdir -p export/raw
run() {
  MODE=$1 python3 full2.py 16 export/raw/$1_film.png > /dev/null
  python3 -c "
import numpy as np; from PIL import Image
a=np.asarray(Image.open('export/raw/$1_film.png').convert('RGB'),np.float32)/255
l=(a@np.array([0.2126,0.7152,0.0722],np.float32))[...,None]
Image.fromarray((np.clip(l+(a-l)*0.78,0,1)*255).astype(np.uint8)).save('export/raw/$1_s1.png')"
  BASE=/tmp/claude-0/sf/export/raw/$1_s1.png OVER="00=1.0,01=1.0,02=1.0,16=0" python3 combo.py 0.6 export/raw/$1_final.png > /dev/null
  echo "done $1"
}
run static & run lit & run black & run white & wait
