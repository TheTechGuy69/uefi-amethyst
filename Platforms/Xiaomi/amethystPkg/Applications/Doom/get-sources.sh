#!/bin/bash
# Fetches the DOOM engine source (GPL-2.0) at the tested commit into ./doomgeneric
set -e; cd "$(dirname "$0")"; [ -d doomgeneric ] && exit 0
git clone -q https://github.com/ozkl/doomgeneric.git doomgeneric; git -C doomgeneric checkout -q e257a09
