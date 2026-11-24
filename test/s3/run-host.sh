#!/bin/sh
# Linux／macOS 的桌面測試入口。編譯或執行出錯時停止。
set -eu
cd "$(dirname "$0")/../.."
# 每次建立獨立暫存目錄，結束時清除編譯產物。
build_dir=$(mktemp -d)
trap 'rm -rf "$build_dir"' EXIT HUP INT TERM

# 傳入的參數是本組的 -D 巨集。選用 CC 指定的編譯器，預設為 cc。
build_and_run() {
    # 以 C99 編譯，將警告視為錯誤。-I 讓韌體找到桌面測試的 xc.h。
    "${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -Itest/s3/host "$@" \
        test/s3/host/test_car.c car/drive.c car/battery.c car/fx.c \
        -o "$build_dir/test_car"
    "$build_dir/test_car"
}

# 依序測一般 UART、UART 快速試車、車 1 無線與車 2 無線。
build_and_run -DNODE_ID=1 -DUART_STUB=1
build_and_run -DNODE_ID=2 -DUART_STUB=1 -DFREE_DRIVE=1
build_and_run -DNODE_ID=1
build_and_run -DNODE_ID=2
