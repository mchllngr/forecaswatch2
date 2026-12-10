{
  description = "A new Pebble app";

  inputs = {
    pebble.url = "github:pebble-dev/pebble.nix";
    flake-utils.url = "github:numtide/flake-utils";
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";
  };

  outputs =
    { pebble, flake-utils, nixpkgs, ... }:
    flake-utils.lib.eachDefaultSystem (
      system:
      let
        pkgs = nixpkgs.legacyPackages.${system};
        miseShell = pkgs.buildFHSEnv {
          name = "mise-shell";
          # Runtime libraries for the QEMU binary bundled with the Pebble SDK.
          targetPkgs = pkgs: [
            pkgs.alsa-lib
            pkgs.glib
            pkgs.libpng
            pkgs.libpulseaudio
            pkgs.pixman
            pkgs.SDL2
            pkgs.zlib
          ];
          profile = ''
            unset PEBBLE_EXTRA_PATH
            export PATH="${pkgs.mise}/bin:$PATH"
            export MISE_NODE_COMPILE=false

            # Pebble stores the running emulator registry in TMPDIR.
            runtime_dir="''${XDG_RUNTIME_DIR:-/run/user/$UID}"
            if [[ -d "$runtime_dir" && -w "$runtime_dir" ]]; then
              export TMPDIR="$runtime_dir"
            fi
          '';
        };
        miseInShell = pkgs.writeShellScriptBin "mise" ''
          exec "${pkgs.lib.getExe miseShell}" -c 'exec "$@"' mise "${pkgs.lib.getExe pkgs.mise}" "$@"
        '';
      in
      {
        devShell = pebble.pebbleEnv.${system} {
          shellHook = ''
            if [[ $- == *i* ]]; then
              printf '%s\n' \
                'Pebble development commands' \
                '  prepare            Install the toolchain and JavaScript dependencies' \
                '  build-release      Build the release' \
                '  install-simulator  Install the release in the Pebble Time 2 emulator by default' \
                '  install-time-2     Install the release in the Pebble Time 2 emulator (emery)' \
                '  install-round-2    Install the release in the Pebble Round 2 emulator (gabbro)'
            fi
          '';
          packages =
            [
              pkgs.pipx
              pkgs.gnupg
              pkgs.uv
              (pkgs.writeShellScriptBin "prepare" ''
                set -e
                mise install
                mise run prepare-package
                exec mise exec -- npm ci
              '')
              (pkgs.writeShellScriptBin "build-release" ''
                exec mise run build -- release "$@"
              '')
              (pkgs.writeShellScriptBin "install-simulator" ''
                exec mise exec -- pebble install build/forecaswatch2.pbw --emulator "''${PEBBLE_EMULATOR:-emery}" "$@"
              '')
              (pkgs.writeShellScriptBin "install-time-2" ''
                export PEBBLE_EMULATOR=emery
                exec install-simulator "$@"
              '')
              (pkgs.writeShellScriptBin "install-round-2" ''
                export PEBBLE_EMULATOR=gabbro
                exec install-simulator "$@"
              '')
            ]
            ++ (
              if pkgs.stdenv.hostPlatform.isLinux then
                [ miseInShell miseShell ]
              else
                [ pkgs.mise ]
            );
        };
      }
    );
}
