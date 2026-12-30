#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
build=$(mktemp -d)
trap 'rm -f "$build/preferences_test"; rmdir "$build"' EXIT
export TZ=UTC0
"${CC:-cc}" -std=gnu11 -Wall -Wextra -Werror -Dtime=test_time -Dsettimeofday=test_settimeofday \
    -Itests/preferences -Ifirmware/main -Ifirmware/app/include \
    -Ifirmware/modules/radio/include -Ifirmware/modules/usb_screen/include \
    tests/preferences/preferences_test.c firmware/main/preferences.c firmware/app/app.c \
    -o "$build/preferences_test"
for scenario in missing damaged restored debounce before_restart retry unavailable offline pc_clock network_clock checkpoint failed_clock; do
    "$build/preferences_test" "$scenario"
    echo "PASS $scenario"
done
