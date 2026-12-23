# Incremental development: dependencies, environment and tfx-* helper scripts.
# Helpers are programs, not shell functions, so `nix develop -c tfx-run` works.
{ pkgs, package }:
let
  inherit (pkgs) lib;

  helper = name: text: pkgs.writeShellScriptBin name ''
    set -euo pipefail
    if [[ -z "''${TFX_SOURCE:-}" ]]; then
      echo "${name}: TFX_SOURCE is not set (enter the shell with: nix develop)" >&2
      exit 1
    fi
    build_type=''${CMAKE_BUILD_TYPE:-Debug}
    build_dir=''${TFX_BUILD_DIR:-$TFX_SOURCE/build-nix-''${build_type,,}}
    ${text}
  '';

  # Everything that invalidates a configured tree. The nixpkgs path covers the
  # compiler and all libraries; the flags cover the fetched dependencies.
  stamp = ''
    stamp=$(printf '%s\n' "$TFX_SOURCE" "$build_type" ${lib.escapeShellArgs ([ "${pkgs.path}" ] ++ package.cmakeFlags)})
  '';

  configure = helper "tfx-configure" ''
    ${stamp}
    rm -f -- "$build_dir/.tfx-stamp"
    cmake --fresh -S "$TFX_SOURCE" -B "$build_dir" -G Ninja \
      -DCMAKE_BUILD_TYPE="$build_type" \
      -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
      -DCMAKE_C_COMPILER_LAUNCHER=ccache \
      -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
      ${lib.escapeShellArgs package.cmakeFlags} "$@"
    printf '%s\n' "$stamp" > "$build_dir/.tfx-stamp"
  '';

  # Only the game by default: the hundreds of test programs dominate a full build.
  build = helper "tfx-build" ''
    ${stamp}
    if [[ "$(cat -- "$build_dir/.tfx-stamp" 2>/dev/null)" != "$stamp" ]]; then
      echo "tfx-build: configuring $build_dir" >&2
      ${configure}/bin/tfx-configure
    fi
    if (( $# == 0 )); then set -- tfx; fi
    exec cmake --build "$build_dir" --target "$@"
  '';

  test = helper "tfx-test" ''
    ${build}/bin/tfx-build all
    exec ctest --test-dir "$build_dir" --output-on-failure -j "$(nproc)" "$@"
  '';

  # Miniaudio loads its Linux backends dynamically, as in the package wrapper.
  audioPath = lib.makeLibraryPath (with pkgs; [ alsa-lib libpulseaudio ]);

  run = helper "tfx-run" ''
    ${build}/bin/tfx-build
    export LD_LIBRARY_PATH="${audioPath}''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    exec "$build_dir/tfx" "$@"
  '';

  # Start immediately, leave gdb after a clean exit, stay for a crash.
  runGdb = helper "tfx-run-gdb" ''
    ${build}/bin/tfx-build
    exec gdb -q \
      -ex "set pagination off" \
      -ex "set confirm off" \
      -ex "set debuginfod enabled off" \
      -ex "set environment LD_LIBRARY_PATH ${audioPath}''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
      -ex run \
      -ex 'python
    try:
      if int(gdb.parse_and_eval("$_exitcode")) == 0:
        gdb.execute("quit")
    except gdb.error:
      pass
    ' \
      --args "$build_dir/tfx" "$@"
  '';
in
pkgs.mkShell.override { stdenv = pkgs.gcc16Stdenv; } {
  inputsFrom = [ package ];
  packages = [ pkgs.ccache pkgs.gdb pkgs.curl pkgs.unzip configure build test run runGdb ];

  # Fortify needs optimisation and only produces warnings in Debug builds.
  hardeningDisable = [ "fortify" ];

  # Store files share one timestamp, so ccache's default mtime check cannot
  # notice a compiler update.
  CCACHE_COMPILERCHECK = "string:${pkgs.gcc16Stdenv.cc}";

  shellHook = ''
    export TFX_SOURCE="$(git rev-parse --show-toplevel 2>/dev/null || pwd)"
    if [[ $- == *i* ]]; then
      echo "tfx-configure | tfx-build [TARGET...] | tfx-test [CTEST ARGS] | tfx-run [ARGS] | tfx-run-gdb [ARGS]"
    fi
  '';
}
