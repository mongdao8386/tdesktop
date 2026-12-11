#!/usr/bin/env bash
# Compiles only the changed sources, using the upstream Linux build image.
set -e
docker run --rm -u "$(id -u)" -v "$PWD:/usr/src/tdesktop" \
    ghcr.io/telegramdesktop/tdesktop/centos_env:latest \
    bash /usr/src/tdesktop/.github/custom/check_inside.sh
