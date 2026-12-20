# STG Evolved Homebrew tap

This tap provides a **macOS-only preview** of STG Evolved, a live SNMP traffic grapher. It targets Apple Silicon Macs on macOS versions fully supported by Homebrew. Intel Macs are not supported. Windows has not been validated for this preview.

Install with Homebrew and Apple's command-line developer tools:

```sh
brew install devious507/tap/stg-evolved
stg_evolved
```

Homebrew builds the application from source and manages its Qt, Net-SNMP and OpenSSL dependencies. If prompted, review and trust the formula. The application starts from the terminal and opens a graphical window. Run `stg_evolved --help` for command-line options.

The preview requires Qt 6.12; a future Homebrew Qt upgrade outside that series may require a formula or application update. Installation and launch were exercised on the maintainer's Apple Silicon Mac with macOS 27.3, but a clean-machine installation and other macOS versions have not yet been verified.

If you installed the development snapshot from `devious507/stg-test`, remove that package before installing this preview to avoid conflicting formulae:

```sh
brew uninstall devious507/stg-test/stg-evolved
```

STG Evolved is GPL-3.0-or-later; its [source and license](https://github.com/devious507/STG-Evolved/tree/414536edc74e091a6cf2a6ba2a5e48c33522fb99) are available on GitHub. Homebrew installs Qt, Net-SNMP and OpenSSL separately; their formulas and source distributions provide their respective license notices and source information.
