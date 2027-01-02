#!/bin/sh
#
# Parsetree - Structured Text to Trees and Back
#
# Copyright (C) 2027 Tom Cully <mail@tomcully.com>
# Licensed under the MIT License - see LICENSE
#
# One CI step on Debian 13, in GitHub's runner or a local debian:trixie container;
# .github/workflows/ci.yml runs each as its own job.
#
#   tools/ci.sh fetch      the conformance suites, into build/fetched (the test steps fetch first)
#   tools/ci.sh check      the header block on every source, and clang-format
#   tools/ci.sh release    g++ release build, warnings as errors, and the tests
#   tools/ci.sh clang      the same with clang++
#   tools/ci.sh asan       AddressSanitizer and UndefinedBehaviorSanitizer
#   tools/ci.sh package    install, then build and run a consumer (test/package)
#   tools/ci.sh coverage   a coverage build's tests; lcov report build-ci/coverage.info
#
# There is no ThreadSanitizer step: the library starts no thread and takes no lock.
#
# Builds go under build-ci/ (PARSETREE_CI_OUT to move it), with as many jobs as the host has cores
# (PARSETREE_CI_JOBS to set them, on a shared machine). Needs g++ cmake ninja-build git libgtest-dev
# libgmock-dev, and for its step clang, clang-format or lcov.

set -eu

top=$(cd "$(dirname "$0")/.." && pwd)
out=${PARSETREE_CI_OUT:-$top/build-ci}
jobs=${PARSETREE_CI_JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)}
step=${1:-}

configure() {
  dir="$1"
  shift
  cmake -S "$top" -B "$out/$dir" -G Ninja -DPARSETREE_BUILD_TESTING=ON -DPARSETREE_BUILD_BENCH=ON -DPARSETREE_WARNINGS_AS_ERRORS=ON "$@"
  cmake --build "$out/$dir" -j "$jobs" --target parsetree_tests parsetree-bench
}

# The sources the check reads, by git's list. An empty one is a failure: in a tree without its .git
# there is nothing to list, and a check of no files would pass. The test data is other people's and
# other projects' source, kept byte for byte: neither header block nor format.
sources() {
  files=$(git ls-files "$@" ':!:plugins/*/test/data/*') || files=""
  if [ -z "$files" ]; then
    echo "check: git lists no source in $top, so nothing would be checked" >&2
    exit 1
  fi
}

# The conformance suites, each at the commit its results were recorded at, into build/fetched: test data,
# never linked and never copied into the repository (the design, section 11). JSONTestSuite is under the
# MIT licence.
fetch() {
  fetch_one JSONTestSuite https://github.com/nst/JSONTestSuite.git 1ef36fa01286573e846ac449e8683f8833c5b26a test_parsing
}

fetch_one() {
  dir="$top/build/fetched/$1"
  if [ "$(git -C "$dir" rev-parse HEAD 2>/dev/null || true)" = "$3" ]; then
    return
  fi
  rm -rf "$dir"
  git clone --quiet --filter=blob:none --no-checkout "$2" "$dir"
  git -C "$dir" sparse-checkout set "$4"
  git -C "$dir" checkout --quiet "$3"
}

case "$step" in
  fetch)
    fetch
    ;;
  check)
    cd "$top"
    missing=0
    sources '*.h' '*.cpp' '*.h.in'
    for f in $files; do
      if ! head -3 "$f" | grep -qx '// Parsetree - Structured Text to Trees and Back'; then
        echo "no header block: $f"
        missing=1
      fi
    done
    [ "$missing" = 0 ]
    echo "check: the header block is on all $(echo "$files" | wc -l) files"
    sources '*.h' '*.cpp'
    echo "$files" | xargs clang-format --dry-run -Werror
    echo "check: $(echo "$files" | wc -l) files are formatted"
    ;;
  release)
    fetch
    configure release -DCMAKE_BUILD_TYPE=Release
    "$out/release/parsetree_tests"
    ;;
  clang)
    fetch
    CXX=clang++ configure clang -DCMAKE_BUILD_TYPE=Release
    "$out/clang/parsetree_tests"
    ;;
  asan)
    fetch
    configure asan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPARSETREE_WARNINGS_AS_ERRORS=OFF \
      -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined" \
      -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
    ASAN_OPTIONS=detect_stack_use_after_return=1 UBSAN_OPTIONS=print_stacktrace=1 "$out/asan/parsetree_tests"
    ;;
  package)
    version=$(sed -n 's/^project(parsetree VERSION \([0-9.]*\).*/\1/p' "$top/CMakeLists.txt")
    rm -rf "$out/package"
    cmake -S "$top" -B "$out/package/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$out/package/prefix"
    cmake --build "$out/package/build" -j "$jobs"
    # The library and the one plugin the consumer names, each by its component: nothing else is installed.
    cmake --install "$out/package/build" --component core
    cmake --install "$out/package/build" --component json
    cmake -S "$top/test/package" -B "$out/package/consumer" -G Ninja -DCMAKE_PREFIX_PATH="$out/package/prefix" -DPARSETREE_EXPECTED_VERSION="$version"
    cmake --build "$out/package/consumer"
    "$out/package/consumer/consumer" "$version"
    # The library alone holds no plugin: the same consumer, which names one, must not configure against it.
    cmake --install "$out/package/build" --component core --prefix "$out/package/core"
    if find "$out/package/core" -path '*plugins*' | grep -q .; then
      echo "package: the core component installed a plugin" >&2
      exit 1
    fi
    if cmake -S "$top/test/package" -B "$out/package/refused" -G Ninja -DCMAKE_PREFIX_PATH="$out/package/core" -DPARSETREE_EXPECTED_VERSION="$version" >"$out/package/refused.log" 2>&1; then
      echo "package: a consumer naming a plugin configured against the library alone" >&2
      exit 1
    fi
    if ! grep -q 'parsetree_FOUND to FALSE' "$out/package/refused.log"; then
      echo "package: the consumer was refused, but not for the plugin it lacks:" >&2
      cat "$out/package/refused.log" >&2
      exit 1
    fi
    echo "package: the library installs alone, and a plugin only where it is named"
    ;;
  coverage)
    fetch
    configure coverage -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS=--coverage -DCMAKE_EXE_LINKER_FLAGS=--coverage
    find "$out/coverage" -name '*.gcda' -delete
    (cd "$out/coverage" && ./parsetree_tests)
    ignore=inconsistent,inconsistent,mismatch,negative,unused,empty
    lcov --quiet --capture --directory "$out/coverage" --ignore-errors "$ignore" --output-file "$out/all.info"
    lcov --quiet --extract "$out/all.info" "$top/parsetree/*" "$top/plugins/*" --ignore-errors "$ignore" --output-file "$out/library.info"
    lcov --quiet --remove "$out/library.info" "$top/parsetree/test/*" "$top/parsetree/fuzz/*" "$top/plugins/*/test/*" "$top/plugins/*/fuzz/*" --ignore-errors "$ignore" --output-file "$out/coverage.info"
    rm "$out/all.info" "$out/library.info"
    lcov --summary "$out/coverage.info" --ignore-errors "$ignore"
    ;;
  *)
    echo "usage: tools/ci.sh fetch|check|release|clang|asan|package|coverage" >&2
    exit 2
    ;;
esac
