#!/bin/sh
# Builds third_party/rl_achievements (Recomp Achievements SDK: rl_achievements.c, rcheevos runtime/util, cJSON) into a static library.
# Usage: sh tools/build/rl_ach_lib.sh <out.a>   (rebuilt only when a source is newer than the library)
set -e
OUT=$1; R=third_party/rl_achievements
SRCS="$R/src/rl_achievements.c $R/third_party/cjson/cJSON.c $(ls $R/third_party/rcheevos/src/runtime/*.c $R/third_party/rcheevos/src/util/*.c 2>/dev/null)"
if [ -f "$OUT" ] && [ -z "$(find $R -name '*.[ch]' -newer "$OUT")" ]; then exit 0; fi
D=$(dirname "$OUT")/rl_ach_obj; rm -rf "$D"; mkdir -p "$D"
for s in $SRCS; do gcc -O2 -w -DRC_DISABLE_LUA -I$R/include -I$R/third_party/rcheevos/include -I$R/third_party/rcheevos/src -I$R/third_party/cjson -c "$s" -o "$D/$(basename "${s%.c}").o"; done
rm -f "$OUT"; ar rcs "$OUT" "$D"/*.o
echo "rl_achievements: $OUT"
