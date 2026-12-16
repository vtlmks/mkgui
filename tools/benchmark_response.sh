#!/bin/bash
# Copyright (c) 2026 Peter Fors
# SPDX-License-Identifier: MIT

set -eo pipefail
cd "$(dirname "$0")/.."
set -- normal
source <(sed '/^mkdir -p out\/linux out\/windows/,$d' build.sh)
if [[ ! -e out/linux/libmkguiicons.so ]]; then
	./build.sh icons
fi

$CC $CFLAGS tools/benchmark_response.c -o out/linux/benchmark_response $LINUX_LIBS -Lout/linux -lmkguiicons -Wl,-rpath,'$ORIGIN' $LDFLAGS

export MKWIN_SCALE=1 MKWIN_SWAP_INTERVAL=0 MKGUI_GL_RETAIN=1 MKGUI_RENDER=gpu MKWIN_PRESENT=opengl
unset MKGUI_GL_STREAM

for scene in small large list all one; do
	echo "$scene"
	taskset -c 9 chrt --other 0 out/linux/benchmark_response "$scene"
done

taskset -c 9 chrt --other 0 python3 - <<'PY'
import statistics
import subprocess
import time

samples = []
for i in range(10):
	args = ["out/linux/benchmark_response", "idle" if i == 9 else "settings"]
	start = time.monotonic_ns()
	lines = subprocess.check_output(args, text=True, timeout=75).splitlines()
	values = dict(pair.split("=") for line in lines for pair in line.split())
	samples.append(((int(values["ready"]) - start) / 1e6, int(values["cpu"]) / 1e6, int(values["rss_kib"]) / 1024, int(values["pss_kib"]) / 1024))
	print(*lines, flush=True)

print("settings medians (launch ms, process ms, RSS MiB, PSS MiB)", *map(statistics.median, zip(*samples)))
PY
