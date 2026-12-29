{
  description = "KDropShelf — Dropover-style floating drag-and-drop shelf for KDE Plasma 6 Wayland";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs = { self, nixpkgs }:
    let
      supportedSystems = [ "x86_64-linux" "aarch64-linux" ];
      forAllSystems = nixpkgs.lib.genAttrs supportedSystems;
      pkgsFor = system: import nixpkgs { inherit system; };
    in
    {
      packages = forAllSystems (system:
        let
          pkgs = pkgsFor system;
          kde = pkgs.kdePackages;
        in
        {
          kdropshelf = pkgs.stdenv.mkDerivation {
            pname = "kdropshelf";
            version = "0.4.0";
            src = self;

            nativeBuildInputs = with pkgs; [
              cmake
              ninja
              pkg-config
              kde.extra-cmake-modules
              kde.wrapQtAppsHook
            ];

            buildInputs = with kde; [
              qtbase
              qtdeclarative
              layer-shell-qt
              kglobalaccel
              ki18n
              kcoreaddons
              kguiaddons
              kconfig
              kwindowsystem
              kstatusnotifieritem
              kirigami
              qqc2-desktop-style
            ];

            cmakeFlags = [
              "-DCMAKE_BUILD_TYPE=Release"
              "-DBUILD_TESTING=OFF"
            ];

            meta = with pkgs.lib; {
              description = "Dropover-style floating drag-and-drop staging shelf for KDE Plasma 6 Wayland";
              homepage = "https://github.com/jacostag/KDropShelf";
              license = licenses.gpl3Plus;
              platforms = platforms.linux;
              mainProgram = "kdropshelf";
            };
          };

          default = self.packages.${system}.kdropshelf;
        });

      apps = forAllSystems (system: {
        default = {
          type = "app";
          program = "${self.packages.${system}.kdropshelf}/bin/kdropshelf";
        };
      });

      devShells = forAllSystems (system:
        let
          pkgs = pkgsFor system;
          kde = pkgs.kdePackages;
        in
        {
          default = pkgs.mkShell {
            nativeBuildInputs = with pkgs; [
              cmake
              ninja
              pkg-config
              kde.extra-cmake-modules
              gnutar
              zstd
              zip
            ];

            buildInputs = with kde; [
              qtbase
              qtdeclarative
              layer-shell-qt
              kglobalaccel
              ki18n
              kcoreaddons
              kguiaddons
              kconfig
              kwindowsystem
              kstatusnotifieritem
              kirigami
              qqc2-desktop-style
            ];
          };
        });
    };
}
