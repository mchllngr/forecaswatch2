#!/usr/bin/env bash

set -euo pipefail

profile="dev"

if [[ "${1:-}" == "release" || "${1:-}" == "dev" ]]; then
  profile="$1"
  shift
fi

if [[ "${1:-}" == "--" ]]; then
  shift
fi

scripts/ensure-pebble-sdk.sh
mise run prepare-package -- "$profile"
node scripts/prepare-fixture.js

# Let Pebble use the active SDK's ARM tools instead of Nix's compiler overrides.
env -u CC -u AR -u PEBBLE_EXTRA_PATH pebble build "$@"

if [[ "$profile" == "dev" ]]; then
  cp build/forecaswatch2.pbw build/forecaswatch2-dev.pbw
fi
