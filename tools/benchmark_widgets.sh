#!/bin/bash
# Copyright (c) 2026 Peter Fors
# SPDX-License-Identifier: MIT

set -euo pipefail
cd "$(dirname "$0")/.."

iterations=${1:-200}
width=${2:-1024}
height=${3:-640}
binary=${MKGUI_BENCH:-out/linux/mkguibench}
export MKWIN_SCALE=${MKWIN_SCALE:-1}

run() {
	chrt -f 99 taskset -c 9 "$binary" "$1" "$2" "$3" "$width" "$height" "$iterations"
}

while read -r name type data variant; do
	items=16

	if [[ "$data" == data=1 ]]; then
		items=1000
	fi

	case "$name" in
		clipped|scrolled) continue ;;
		menu|menuitem|tabs|tab|toolbar|dropdown|combobox) items=8 ;;
		group|panel|column|row|form|split-tb|split-lr) items=16 ;;
	esac

	for mode in layout render dirty partial hit; do
		run "$mode" "$name" "$items"
	done
done < <("$binary" --list)

for name in listview gridview richlist itemview item-thumbnail item-compact item-detail textarea logview treelist treelist-collapsed; do
	for items in 1000 100000; do
		for mode in render scroll resize; do
			run "$mode" "$name" "$items"
		done
	done
done

for name in button input checkbox dropdown slider listview gridview richlist treeview treelist spinbox radio textarea itemview tabs pathbar ipinput toggle combobox datepicker; do
	items=16

	case "$name" in
		dropdown|combobox|tabs) items=8 ;;
		listview|gridview|richlist|treeview|treelist|textarea|itemview) items=1000 ;;
	esac

	run key "$name" "$items"
done

for name in input textarea; do
	run edit "$name" 16
done
run edit textarea 100000

for name in treeview treelist group; do
	run expand "$name" 16
done
run expand treeview 1000
run expand treelist 100000

for name in dropdown combobox datepicker menu menuitem; do
	run popup "$name" 8
done

for state in disabled pressed; do
	for name in button input checkbox radio toggle slider icons; do
		MKGUI_BENCH_STATE=$state run render "$name" 16
	done
done
