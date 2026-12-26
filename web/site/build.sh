#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The project's page, as GitHub Pages serves it: build/site/ with index.html (the installer's protocol modules
# inlined), play.html (the browser version, one file), pictures and sounds. CI adds firmware/latest.json and the
# release's package, which the Install button uses.
#   web/site/build.sh
set -e
cd "$(dirname "$0")/../.."
[ -f build/emu/EVI.html ] || sh web/emu/build.sh
rm -rf build/site
mkdir -p build/site
"${PYTHON:-python3}" web/emu/inline_lib.py web/site/index.html build/site/index.html
cp build/emu/EVI.html build/site/play.html
cp -R web/site/a build/site/a
cp docs/img/panel.png docs/img/screens.png build/site/
touch build/site/.nojekyll
echo "site: build/site"
