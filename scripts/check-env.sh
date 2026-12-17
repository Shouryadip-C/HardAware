#!/usr/bin/env bash

status=0
row() {
    local name=$1 req=$2; shift 2
    local v; v=$("$@" 2>&1 | head -1) && printf "  %-20s %s\n" "$name" "$v" && return
    if [ "$req" = yes ]; then printf "  %-20s MISSING (required)\n" "$name"; status=1
    else printf "  %-20s missing (optional)\n" "$name"; fi
}
echo "HardAware toolchain:"
row gcc yes gcc --version
row z3 yes z3 --version
row cmake no cmake --version
row "g++" no g++ --version
row arm-none-eabi-gcc no arm-none-eabi-gcc --version
row openocd no openocd --version
row renode no renode --version
exit $status
