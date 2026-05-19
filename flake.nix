{
  description = "ESP32-C6 Zigbee end device template";
  inputs.nixpkgs.url = "github:nixos/nixpkgs";
  inputs.flake-utils.url = "github:numtide/flake-utils";

  outputs = { self, flake-utils, nixpkgs }:
    flake-utils.lib.eachDefaultSystem (
      system:
      let
        pkgs = nixpkgs.legacyPackages.${system};

        fhsPkgs = p: with p; [
          python3
          python3Packages.pip
          libusb1
          udev
          zlib
          stdenv.cc.cc.lib
          git
          wget
          curl
          cacert
          clang-tools
        ];

        devFHS = pkgs.buildFHSEnv {
          name = "zigbee-dev";
          targetPkgs = fhsPkgs;
          runScript = pkgs.writeShellScript "dev-shell" ''
            if [ ! -d .venv ]; then
              echo "Setting up PlatformIO virtual environment..."
              python3 -m venv .venv
              .venv/bin/pip install platformio
            fi
            export PATH="$PWD/.venv/bin:$PATH"
            exec bash
          '';
        };

        uploadFHS = pkgs.buildFHSEnv {
          name = "zigbee-upload";
          targetPkgs = fhsPkgs;
          runScript = pkgs.writeShellScript "upload" ''
            if [ ! -d .venv ]; then
              python3 -m venv .venv
              .venv/bin/pip install platformio
            fi
            .venv/bin/pio run -e esp32-c6 -t upload && \
            .venv/bin/pio device monitor -e esp32-c6
          '';
        };
      in
      {
        devShell = devFHS;

        apps.upload = {
          type = "app";
          program = "${uploadFHS}/bin/zigbee-upload";
        };
      }
    );
}
