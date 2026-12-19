{
  description = "webserv — an HTTP/1.1 server in strict C++98 (42 curriculum)";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" ];
      forAllSystems = f:
        nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
    in
    {
      devShells = forAllSystems (pkgs: {
        default = pkgs.mkShell {
          name = "webserv-dev";

          packages = with pkgs; [
            # C++98 toolchain
            gcc
            gnumake
            # test harness (integration / stress / dashboard)
            python3
            # CGI interpreters: mandatory proof + bonus "multiple CGI"
            php
            perl
            # clients and network tools used during evaluation
            curl
            netcat
            inetutils
            # reference server for behaviour comparison
            nginx
            # load testing (evaluation sheet uses siege)
            siege
            # memory / static analysis
            valgrind
            cppcheck
            # coverage and JSON tooling
            lcov
            jq
            git
          ];

          shellHook = ''
            export WEBSERV_DEV_SHELL=1
            export CXX=c++
            echo "webserv dev shell"
            printf '  %-10s %s\n' "c++"      "$(c++ --version | head -n1)"
            printf '  %-10s %s\n' "make"     "$(make --version | head -n1)"
            printf '  %-10s %s\n' "python3"  "$(python3 --version 2>&1)"
            printf '  %-10s %s\n' "php"      "$(php --version 2>&1 | head -n1)"
            printf '  %-10s %s\n' "php-cgi"  "$(command -v php-cgi || echo missing)"
            printf '  %-10s %s\n' "perl"     "$(perl --version 2>&1 | sed -n '2p' | tr -s ' ')"
            printf '  %-10s %s\n' "siege"    "$(siege --version 2>&1 | head -n1)"
            printf '  %-10s %s\n' "nginx"    "$(nginx -v 2>&1)"
            echo
            echo "  build:      make"
            echo "  unit tests: make test-fast"
            echo "  full gate:  make check"
            echo "  dashboard:  make dashboard"
          '';
        };
      });
    };
}
