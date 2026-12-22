Qt and third-party notices for the Windows test package

The tested package contains Qt 6.12.1 Core, Gui, Widgets, Network and Svg,
their Windows plugins, and translations. Copyright (C) The Qt Company Ltd.
and other contributors. Qt's metadata lists GPL-3.0-only, LGPL-3.0-only and
other alternatives for the libraries and plugins; the application is GPLv3
or later. The translation catalogs are offered under BSD-3-Clause or a Qt
commercial license. The open-source license texts are under qtbase/LICENSES
and qttranslations/LICENSES.

Original Qt Base and Qt SVG attribution files and their referenced license
texts are provided under qtbase/ and qtsvg/. These are a conservative set
from the source snapshots, including records for components not necessarily
present in this package. Each qt_attribution.json identifies its component,
copyright holders and applicable license text. Consult the adjacent paths and
the central LICENSES directory. In particular, XSVG's additional license is
qtbase/src/gui/util/LICENSE.XSVG.txt.

QT-DEPENDENCY-NOTICES.txt contains copyright and license records from the
Qt installation's SPDX package dependency metadata; QT-FILE-NOTICES.txt
contains the corresponding file and translation records. These lists are
conservative evidence, not proof that every listed component is shipped.

The package includes Qt's opengl32sw.dll software renderer. LLVMPIPE-NOTICE.txt
and LLVM-NOTICE.txt reproduce notices published by Qt for llvmpipe and LLVM,
including Mesa, Khronos and Boost terms. The tested renderer matches Qt's
published signed Mesa 11.2.2 binary. Its exact patches and complete build
inputs are unknown. The following source links are useful references and are
not represented as the verified complete source of that binary:

Qt 6.12.1 sources: https://download.qt.io/official_releases/qt/6.12/6.12.1/single/
Qt translations: https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/qttranslations-everywhere-src-6.12.1.tar.xz
Qt Base snapshot: https://github.com/qt/qtbase/tree/5af1a37e31a869cd6eb8a73d82e2c71a450e6634
Qt SVG snapshot: https://github.com/qt/qtsvg/tree/ce2d9787bf7c6e4d9ab79b33b99ebbcfec7aef00
Mesa 11.2.2: https://archive.mesa3d.org/older-versions/11.x/11.2.2/
LLVM 3.6.2: https://releases.llvm.org/3.6.2/
Qt renderer binary: https://download.qt.io/development_releases/prebuilt/llvmpipe/windows/opengl32sw-64-mesa_11_2_2-signed_sha256.7z
Qt renderer instructions: https://wiki.qt.io/index.php?title=MesaLlvmpipe&oldid=28758

The Qt installation's SBOM identifies the Base and SVG revisions above, but
its recorded DLL checksums differ from the installed and deployed DLLs. The
matching source and redistribution obligations for the release must be
reviewed separately; these references alone do not establish correspondence.
