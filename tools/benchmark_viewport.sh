#!/bin/bash
# Copyright (c) 2026 Peter Fors
# SPDX-License-Identifier: MIT

set -euo pipefail
cd "$(dirname "$0")/.."

iterations=${1:-200}
width=${2:-1920}
height=${3:-1080}
binary=${MKGUI_BENCH:-out/linux/mkguibench}
export MKWIN_SCALE=${MKWIN_SCALE:-1}
export MKWIN_SWAP_INTERVAL=0
unset MKGUI_BENCH_STATE

for backend in xshm upload gpu; do
	for workload in clipped scrolled; do
		for items in 256 1024 4096; do
			for mode in layout render dirty partial frame frame-dirty frame-partial scroll; do
				if [[ "$mode" == scroll && "$workload" != scrolled ]]; then
					continue
				fi

				case "$backend" in
					xshm) MKGUI_RENDER=software MKWIN_PRESENT=software chrt -f 99 taskset -c 9 "$binary" "$mode" "$workload" "$items" "$width" "$height" "$iterations" ;;
					upload) MKGUI_RENDER=software MKWIN_PRESENT=opengl chrt -f 99 taskset -c 9 "$binary" "$mode" "$workload" "$items" "$width" "$height" "$iterations" ;;
					gpu) MKGUI_RENDER=gpu MKWIN_PRESENT=opengl chrt -f 99 taskset -c 9 "$binary" "$mode" "$workload" "$items" "$width" "$height" "$iterations" ;;
				esac
			done
		done
	done
done
