#!/bin/sh
# Clones Pokemon Showdown at a pinned commit into sim/vendor and builds it.
# The npm package is far behind (0.11.x); only the repo has the Champions Reg M-D format.
set -e
cd "$(dirname "$0")"

PS_COMMIT=54ec6f0868122a11932f820f89494ad6acb0f733
DIR=vendor/pokemon-showdown

if [ ! -d "$DIR/.git" ]; then
    mkdir -p vendor
    git clone https://github.com/smogon/pokemon-showdown.git "$DIR"
fi

cd "$DIR"
git fetch --quiet origin "$PS_COMMIT" 2>/dev/null || git fetch --quiet origin
git checkout --quiet "$PS_COMMIT"
npm install --no-audit --no-fund
node build
cd ../..
node export_data.js
echo "pokemon-showdown $PS_COMMIT built in sim/$DIR"
