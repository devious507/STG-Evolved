# WinGet manifest preparation

These three `.yaml.in` files are **draft templates, not a submitted package**.
They propose the public identifier `Devious507.STGEvolved`; it is separate
from the local test identifier `Devious507.STGEvolvedTest`. The templates
describe the tested x64 ZIP layout with `stg_evolved.exe` at its root. The
full archive must retain the adjacent Qt and Net-SNMP DLLs, Qt plugins,
runtime files and notices. This is a binary package; it does not install Qt
or Net-SNMP as separate WinGet dependencies.

The [0.1.0-preview.2 manifest](manifests/d/Devious507/STGEvolved/Preview/0.1.0-preview.2/) is prepared separately for the published Windows preview. Its package ID is `Devious507.STGEvolved.Preview`, keeping preview installs separate from a future stable package. It points to the [published release](https://github.com/devious507/STG-Evolved/releases/tag/v0.1.0-preview.2) and its verified ZIP checksum. The maintainer reported that this public-URL manifest passed `winget validate`, installed successfully, and opened on the Windows build PC. Live monitoring from this particular WinGet installation was not reported.

## Local test result

The maintainer reported that the `0.1.0-rc.1` unsigned candidate ZIP was
installed from a local manifest using WinGet on the Windows 11 build PC and
on the Windows 10 Home 22H2 VM. On the build PC, the maintainer confirmed
the DLLs, plugin and notices were present and the installed application
opened. On the Windows 10 VM, the installed executable was located under the
WinGet package directory and the maintainer confirmed interface discovery
and live CMTS monitoring worked. The WinGet version on the build PC was
`1.30.320`; the VM's WinGet version was not reported. The local test used a
loopback HTTP server; after an initial download failure, a retry from an empty
working directory succeeded. The cause of the initial failure is unknown.

The candidate ZIP's reported SHA-256 was
`8d8cadedba3397055e73dde3be29a4cd58c1cf2578fcce4362050d592e6098b2`.
This is the hash of the **test candidate**, not necessarily the eventual
release ZIP. The earlier candidate's live CMTS test is distinct from the
subsequent public-URL preview manifest test described above.

## Before submitting

1. Choose the Windows release version and make the final
   ZIP and its complete notices and source references available at a stable,
   version-specific HTTPS URL controlled by the project. Do not use the local
   test server or publish a test candidate as the final release by
   accident.
2. Copy the templates to a separate working directory and remove `.in` from
   their names. Replace `@VERSION@` consistently in all three files, and
   replace `@RELEASE_ZIP_HTTPS_URL@` and `@RELEASE_ZIP_SHA256@` with the actual
   asset URL and hash calculated from the exact downloadable ZIP. Confirm the
   proposed package identifier and check for an existing package or request.
3. Check Microsoft's [current submission checklist](https://github.com/microsoft/winget-pkgs/blob/master/doc/FirstContribution.md)
   and update the manifest version and schema headers if needed. Confirm how
   the chosen release version and any prerelease are to be represented.
4. Run `winget validate --manifest <manifest-directory>` and test a local
   install using the final HTTPS asset. Verify launch, installed DLLs,
   plugins and notices, and live monitoring. Test an upgrade and uninstall as
   appropriate. If local manifests are enabled for testing, restore the
   setting afterward. An earlier RC test does not validate a changed ZIP.
5. Obtain the required project review and maintainer approval, then submit
   only the three manifest files for one package version in a pull request to
   [microsoft/winget-pkgs](https://github.com/microsoft/winget-pkgs). The
   public package is subject to Microsoft's validation and review.
