#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
clang -arch x86_64 -arch arm64 -mmacosx-version-min=12.0 -fobjc-arc -framework Cocoa -O2 LaunchE5.m -o LaunchE5
file LaunchE5
