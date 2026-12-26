#!/bin/sh
set -eu
cd "$(dirname "$0")"
weather=../../firmware/modules/weather
json="${IDF_PATH:?Set IDF_PATH to the ESP-IDF checkout}/components/json/cJSON"
out=$(mktemp)
trap 'rm -f "$out"' EXIT
cc -std=c11 -Wall -Wextra -Werror -I"$weather" -I"$json" weather_test.c \
    "$weather/weather_data.c" "$json/cJSON.c" -lm -o "$out"
"$out"
