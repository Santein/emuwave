#!/bin/bash
# Xcode's pre-build step: the Rust core as a static library for the app to link.
set -euo pipefail
cd "$(dirname "$0")/core"
export PATH="$HOME/.cargo/bin:/opt/homebrew/bin:$PATH"
# keep this Mac's paths (user name, folders) out of the app: Rust bakes source paths into its error messages
ROOT="$(cd ../.. && pwd)"
export RUSTFLAGS="--remap-path-prefix=$ROOT=emuwave --remap-path-prefix=$HOME/.cargo=cargo --remap-path-prefix=$HOME/.rustup=rustup --remap-path-prefix=$HOME=~"
cargo build --release --lib --target aarch64-apple-darwin
