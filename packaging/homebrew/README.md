# macOS Homebrew release

The macOS preview is distributed through the [published Homebrew tap](https://github.com/devious507/homebrew-tap) as a source-built formula for Apple Silicon. Installation and GUI launch have been confirmed on the maintainer's Mac, not yet on a clean machine. `stg-evolved.rb` is the earlier development formula pinned to source commit `414536edc74e091a6cf2a6ba2a5e48c33522fb99` and its verified archive checksum. Its version `0.0.0.1` identifies a local test snapshot. The `.rb.in` file remains a release template, and `preview-tap/` is an archival copy of the published preview, not the live tap.

To test the development formula, create a local-only test tap and copy the formula into it. From this project directory, run each command separately and stop if one fails:

```sh
brew tap-new --no-git devious507/stg-test
cp -n ./packaging/homebrew/stg-evolved.rb "$(brew --repository)/Library/Taps/devious507/homebrew-stg-test/Formula/stg-evolved.rb"
brew install --build-from-source devious507/stg-test/stg-evolved
brew test devious507/stg-test/stg-evolved
stg_evolved
```

The test tap is local; this does not create a GitHub repository. If the tap already exists, inspect it instead of overwriting its files; `cp -n` preserves an existing formula. Homebrew may ask you to trust the formula or tap. Confirm that the graphical window opens. These commands modify the local Homebrew installation; inspect any dependency changes Homebrew proposes. A successful help test does not verify the GUI. To remove the development package after testing, use `brew uninstall stg-evolved`.

For a future release:

1. After release approval, make the approved project source available as an immutable versioned archive and independently calculate its SHA-256 checksum.
2. Copy the template to the tap as `Formula/stg-evolved.rb` and replace all four placeholders with the project homepage, archive URL, archive SHA-256 and release version. Ensure the archive contains the source and license files needed to build and distribute the app.
3. Check that Homebrew supplies compatible Qt 6.12, Net-SNMP and OpenSSL versions. The current CMake configuration accepts Qt 6.12 only; an unversioned Homebrew Qt upgrade can break builds until the project reviews and updates its supported Qt line or chooses a compatible dependency source.
4. On a clean, Homebrew-fully-supported Apple Silicon Mac, test installation from that exact archive and checksum, then run `brew test` and launch `stg_evolved` to verify the window and Qt Cocoa platform plugin. Verify upgrade/uninstall behavior, declared dependency coverage, and required license notices and source information. Record the macOS and dependency versions actually tested.

The formula builds and installs a command-line-launched GUI executable; it does not install a standalone Finder app. Homebrew and Apple's command-line developer tools are prerequisites. A formula `--help` test alone cannot establish that the GUI or its platform plugin works.
