#!/usr/bin/env bash
set -euo pipefail

# Optional read-only reference fetcher for inspecting Virtual DS4 backends
# Does NOT modify your PS4 or flash anything.
REF_DIR="${HOME}/ps4_refs"
mkdir -p "${REF_DIR}"

if ! command -v git >/dev/null 2>&1; then
  pkg install -y git
fi

if [ ! -d "${REF_DIR}/Control4Free" ]; then
  git clone --depth=1 https://github.com/MoHadiShibli/Control4Free.git "${REF_DIR}/Control4Free"
else
  echo "Control4Free already exists at ${REF_DIR}/Control4Free"
fi

if [ ! -d "${REF_DIR}/SplashDown" ]; then
  git clone --depth=1 https://github.com/seregonwar/SplashDown.git "${REF_DIR}/SplashDown"
else
  echo "SplashDown already exists at ${REF_DIR}/SplashDown"
fi

echo "Done! Reference sources saved in ${REF_DIR}"
echo "Paste the Virtual DS4 injection files to wire them cleanly to src/hid_translator.c."
