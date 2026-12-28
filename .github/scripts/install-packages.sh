#!/usr/bin/env bash
# Installs packages in a machine of GitHub: install-packages.sh <package>...
#
# Its mirror takes seconds, but some days it sends 100 KB a second to one of the machines, and that takes more than ten
# minutes. So it has one minute, and what is missing then comes from the servers of Ubuntu.
set -euo pipefail

if ! { sudo timeout 60 apt-get update &&
    sudo timeout 60 apt-get install --yes --no-install-recommends --download-only "$@"; }; then
    echo "::warning::The mirror of GitHub fails or is too slow. The packages come from the servers of Ubuntu"
    sudo sed -i '/azure/d' /etc/apt/apt-mirrors.txt
    sudo apt-get update
fi
sudo apt-get install --yes --no-install-recommends "$@"
