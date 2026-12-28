#!/usr/bin/env bash
if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    echo "Please source this script with . \"$0\"" >&2
    exit 1
fi

glance_root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P) || return 1
glance_idf=$(cd -- "$glance_root/../../esp-idf" && pwd -P) || return 1
unset IDF_PYTHON_ENV_PATH
if ! . "$glance_idf/export.sh" || [[ ${IDF_PATH:-} != "$glance_idf" || -z ${IDF_PYTHON_ENV_PATH:-} ]]; then
    unset glance_root glance_idf
    return 1
fi
cd -- "$glance_root/firmware" || return 1
unset glance_root glance_idf
