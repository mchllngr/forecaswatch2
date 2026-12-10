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
          profile = ''
            export PATH="${pkgs.mise}/bin:$PATH"
            export MISE_NODE_COMPILE=false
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
                '  install-simulator  Install the release in the Pebble emulator (basalt)'
            fi
          '';
          packages =
            [
              pkgs.pipx
              pkgs.gnupg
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
                exec mise exec -- pebble install build/forecaswatch2.pbw --emulator "''${PEBBLE_EMULATOR:-basalt}" "$@"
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
