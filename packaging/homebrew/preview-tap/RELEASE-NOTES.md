# STG Evolved 0.1.0-preview.1

This is a macOS-only preview for Apple Silicon, distributed as a source-built Homebrew formula. Windows has not been tested for this preview.

The app graphs two SNMP counter rates, discovers active interfaces, supports command-line startup and interface selection, and presents a live graph with configurable traffic units and rolling statistics.

The development formula was built and launched on macOS 27.3 on the maintainer's Apple Silicon Mac. The automated source test suite passed there against a local SNMP simulator. A clean-machine installation and other macOS versions have not yet been verified. The build requires Qt 6.12; a later incompatible Homebrew Qt update may need further work.

Source: commit `414536edc74e091a6cf2a6ba2a5e48c33522fb99`. The app is licensed GPL-3.0-or-later; Homebrew dependencies carry their own licenses and notices.
