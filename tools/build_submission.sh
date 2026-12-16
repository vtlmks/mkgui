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
platform=mkwin
if [[ "$CFLAGS" == *-I../mkwin* ]]; then
	platform=../mkwin
fi

python3 - "$platform" <<'PY'
import ast
import re
import subprocess
import sys
from pathlib import Path

widgets = Path("mkgui_gpu.c").read_text()
present = Path(sys.argv[1], "mkwin_opengl.c").read_text()
for stage, name in (("vert", "vertex"), ("frag", "fragment")):
	start = widgets.index("static char gpu_" + name + "_source[] =")
	source = "".join(ast.literal_eval(line.strip().removesuffix(";")) for line in widgets[start:].split("\n\n")[0].splitlines()[1:])
	triangle = ast.literal_eval(re.search(r"mkwin_gl_shader\(GL_" + name.upper() + r"_SHADER, (.*)\);", present)[1])
	for shader, text in (("widgets", source), ("present", triangle)):
		text = text.replace("#version 330 core", "#version 450").replace("gl_VertexID", "gl_VertexIndex")
		text = text.replace("uniform vec2 screen_size;", "layout(push_constant) uniform View { vec2 screen_size; };")
		text = text.replace("uniform sampler2D", "layout(binding = 0) uniform sampler2D")
		text = text.replace("uv = vec2(p.x, 1.0 - p.y);", "uv = p;")
		subprocess.run(["glslc", "--target-env=vulkan1.3", "-fauto-map-locations", "-fshader-stage=" + stage, "-mfmt=c", "-", "-o", f"out/linux/submission_{shader}_{stage}.inc"], input=text, text=True, check=True)
PY

$CC $CFLAGS -Iout/linux tools/benchmark_submission.c -o out/linux/benchmark_submission $LINUX_LIBS -Lout/linux -lmkguiicons -Wl,-rpath,'$ORIGIN' -lvulkan $LDFLAGS
