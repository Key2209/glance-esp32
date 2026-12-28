#!/bin/sh
set -eu
cd "$(dirname "$0")"
weather=../../firmware/modules/weather
json=../../firmware/managed_components/espressif__cjson/cJSON
if [ ! -f "$json/cJSON.c" ]; then
    echo "Build firmware first to install espressif/cjson." >&2
    exit 1
fi
out=$(mktemp)
trap 'rm -f "$out"' EXIT
cc -std=c11 -Wall -Wextra -Werror -I"$weather" -I"$json" weather_test.c \
    "$weather/weather_data.c" "$json/cJSON.c" -lm -o "$out"
"$out"
