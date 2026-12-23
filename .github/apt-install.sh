#!/usr/bin/env bash
# Install signed Ubuntu packages. Usage: apt-install.sh PACKAGE...
#
# The download normally takes about 25 seconds, but on a few runners the mirror
# sent 80 MB over 52 to 67 minutes, and one required job hit its limit (#2454).
# Stop a slow download early, keep what arrived, and go on from another mirror.
set -euo pipefail

mirrors=${APT_MIRRORS:-/etc/apt/apt-mirrors.txt}
limit=${APT_DOWNLOAD_SECONDS:-120}
sources=/etc/apt/sources.list.d/ubuntu.sources
test -r "$sources"
# Ignore package feeds preconfigured by the runner image.
apt=(apt-get -o "Dir::Etc::sourcelist=$sources" -o Dir::Etc::sourceparts=-)

download() {
    sudo timeout -k 10 "$limit" "${apt[@]}" update &&
        sudo timeout -k 10 "$limit" "${apt[@]}" install --download-only --no-install-recommends -y "$@"
}

for attempt in 1 2 3; do
    if download "$@"; then
        sudo "${apt[@]}" install --no-install-recommends -y "$@"
        exit
    fi
    echo "::warning title=Slow package download::attempt $attempt failed or passed $limit seconds"
    # The image lists the nearest mirror first. Try the main archive instead.
    if test -f "$mirrors"; then
        sudo sed -i '/azure/d' "$mirrors"
        test -s "$mirrors" || echo http://archive.ubuntu.com/ubuntu/ | sudo tee "$mirrors"
    fi
done
echo "::error title=Slow package download::no attempt finished"
exit 1
