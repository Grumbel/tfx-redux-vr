#!/usr/bin/env bash
set -euo pipefail

arch=$(uname -m)
if [[ $arch == x86_64 ]]; then
  # Intel Tahoe no longer gets new Homebrew bottles. Use the GCC 16.2.0
  # bottle recorded in homebrew-core at 2c53e56b93f21113d5d7cb8b34cb44ffdd5aa68c.
  export HOMEBREW_NO_AUTO_UPDATE=1 HOMEBREW_NO_INSTALL_CLEANUP=1 HOMEBREW_NO_INSTALLED_DEPENDENTS_CHECK=1
  tool_dir=$(mktemp -d "$RUNNER_TEMP/tfx-intel-toolchain.XXXXXX")
  cd "$tool_dir"
  gcc_prefix="$(brew --cellar)/gcc/16.2.0"
  if [[ ! -x "$gcc_prefix/bin/g++-16" ]]; then
    gcc_sha=41f93e52b5b4c817e6713905f295272d70630166337da22cfceade121cef8937
    bottle=gcc--16.2.0.tahoe.bottle.tar.gz
    # Homebrew's public GHCR bottles accept this anonymous bearer value.
    curl --fail --silent --show-error --location --retry 3 --header 'Authorization: Bearer QQ==' \
      --output "$bottle" "https://ghcr.io/v2/homebrew/core/gcc/blobs/sha256:$gcc_sha"
    printf '%s  %s\n' "$gcc_sha" "$bottle" | shasum -a 256 --check

    # The runner's other GCC versions already supply these runtime libraries.
    # Only ask Homebrew for a binary if a library is missing.
    brew_prefix=$(brew --prefix)
    for dep in gmp isl libmpc mpfr zstd; do
      if [[ ! -d "$brew_prefix/opt/$dep/lib" ]]; then
        brew install --force-bottle "$dep"
      fi
    done
    brew install --force-bottle --ignore-dependencies "$PWD/$bottle"
  fi

  ccache_release=ccache-4.14.4-darwin
  ccache_sha=de1429cbcd37d761c5b01153aa99f6f7df7b9a6796d0bd6661bea72782954c72
  curl --fail --silent --show-error --location --retry 3 --output "$ccache_release.tar.gz" \
    "https://github.com/ccache/ccache/releases/download/v4.14.4/$ccache_release.tar.gz"
  printf '%s  %s\n' "$ccache_sha" "$ccache_release.tar.gz" | shasum -a 256 --check
  tar -xzf "$ccache_release.tar.gz" "$ccache_release/ccache"
  echo "$PWD/$ccache_release" >> "$GITHUB_PATH"
  "$ccache_release/ccache" --version
  if ! command -v ninja >/dev/null; then
    brew install --force-bottle ninja
  fi

  # Check the bottle's compiler, C++ headers, runtime libraries and SDK together.
  printf '%s\n' '#include <iostream>' \
    'static_assert(__GNUC__ == 16 && __GNUC_MINOR__ == 2 && __GNUC_PATCHLEVEL__ == 0);' \
    'int main() { std::cout << __VERSION__ << std::endl; }' |
    "$gcc_prefix/bin/g++-16" -std=c++23 -x c++ - -o check-gcc
  ./check-gcc
else
  brew install gcc@16 ccache ninja
  gcc_prefix=$(brew --prefix gcc@16)
fi

{
  echo "CC=$gcc_prefix/bin/gcc-16"
  echo "CXX=$gcc_prefix/bin/g++-16"
  # GLFW's Cocoa integration uses Apple's Objective-C compiler.
  echo "OBJC=$(xcrun --find clang)"
  echo "ARCHFLAGS=-arch $arch"
  echo MACOSX_DEPLOYMENT_TARGET=15.0
} >> "$GITHUB_ENV"
