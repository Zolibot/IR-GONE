#!/bin/bash
# Сборка рендерера скриншотов: исходники u8g2 clib (библиотека U8g2) + render_screens.c
set -e
cd "$(dirname "$0")"
U8G2="$HOME/Arduino/libraries/U8g2/src/clib"
mkdir -p obj
for f in "$U8G2"/*.c; do
  b=$(basename "$f" .c)
  if [ ! -f "obj/$b.o" ] || [ "$f" -nt "obj/$b.o" ]; then
    gcc -O1 -w -I"$U8G2" -c "$f" -o "obj/$b.o"
  fi
done
gcc -O1 -w -I"$U8G2" -o render_screens render_screens.c obj/*.o -lm
./render_screens