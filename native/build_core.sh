#!/bin/bash
# Xcode's pre-build step: the Rust core as a static library for the app to link.
set -euo pipefail
cd "$(dirname "$0")/core"
export PATH="$HOME/.cargo/bin:/opt/homebrew/bin:$PATH"
cargo build --release --lib --target aarch64-apple-darwin
