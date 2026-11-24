#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
build_dir=$(mktemp -d)
trap 'rm -rf "$build_dir"' EXIT HUP INT TERM

build_and_run() {
    "${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -Itest/s3/host "$@" \
        test/s3/host/test_car.c car/drive.c car/battery.c car/fx.c \
        -o "$build_dir/test_car"
    "$build_dir/test_car"
}

build_and_run -DNODE_ID=1 -DUART_STUB=1
build_and_run -DNODE_ID=2 -DUART_STUB=1 -DFREE_DRIVE=1
build_and_run -DNODE_ID=1
build_and_run -DNODE_ID=2
