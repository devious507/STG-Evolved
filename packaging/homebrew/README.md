# macOS Homebrew release

The approved macOS distribution is a source-built Homebrew formula for Apple Silicon. The adjacent `.rb.in` file is an **unpublished, unvalidated template**, not an installable formula. There is no configured project remote or verified release archive in this checkout, so its metadata must not be guessed.

Before publishing:

1. Make the approved project source available as an immutable versioned archive and independently calculate its SHA-256 checksum. Create a Homebrew tap when separately authorized; no remote or tap has been created by this work.
2. Copy the template to the tap as `Formula/stg-evolved.rb` and replace all four placeholders with the project homepage, archive URL, archive SHA-256 and release version. Ensure the archive contains the source and license files needed to build and distribute the app.
3. Check that Homebrew supplies compatible Qt 6.12, Net-SNMP and OpenSSL versions. The current CMake configuration accepts Qt 6.12 only; an unversioned Homebrew Qt upgrade can break builds until the project reviews and updates its supported Qt line or chooses a compatible dependency source.
4. On a clean, Homebrew-fully-supported Apple Silicon Mac, test installation from that exact archive and checksum, then run `brew test` and launch `stg_evolved` to verify the window and Qt Cocoa platform plugin. Verify upgrade/uninstall behavior, declared dependency coverage, and required license notices and source information. Record the macOS and dependency versions actually tested.

The formula builds and installs a command-line-launched GUI executable; it does not install a standalone Finder app. Homebrew and Apple's command-line developer tools are prerequisites. A formula `--help` test alone cannot establish that the GUI or its platform plugin works.
