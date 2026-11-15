# Dependency and distribution notices

NetMeter source is MIT licensed. Its logo and UI assets were created independently.
No DU Meter code, assets, screenshots or executables are included or required.

Linux per-app accounting dynamically links libbpf (LGPL-2.1 / BSD-2-Clause as
specified by the relevant upstream files) and its libelf/zlib dependencies. The
small NetMeter BPF program is independently written and dual licensed
BSD-2-Clause / GPL-2.0-only; it uses the GPL-compatible BPF license identifier.
Its source is src/platform/linux/app_accounting.bpf.c and AppBpfTypes.h. Preserve
the exact dependency notices and corresponding-source obligations when packaging.
Upstream source/license inventory: https://github.com/libbpf/libbpf and
https://sourceware.org/elfutils/. These additions do not waive the publication
audit below. Windows ETW/IP Helper/TDH use the operating-system APIs, not a bundled
capture driver or third-party monitoring service.

Qt Core, Gui, Widgets, Network and SQL are dynamically linked. Qt Test is used only in
development. These modules are available under LGPLv3 / GPL alternatives or a
commercial license; check the exact build and bundled third-party components.

Saved history adds the QSQLITE plugin. It contains SQLite, whose authors disclaim
copyright; Qt's attribution identifies the embedded source under
qtbase/src/3rdparty/sqlite. The exact runtime version is logged by the history test.
See https://doc.qt.io/qt-6.8/qtsql-attribution-sqlite.html and
https://www.sqlite.org/copyright.html. The Qt SQL/plugin wrapper retains Qt's own
licensing obligations. Deployment checks require the SQLite driver; unused remote
database drivers are excluded from the reference Windows package. The complete
dependency/source audit described below remains a publication gate.
The application license does not replace Qt's license or permit removing notices.

Before distributing a binary, include the exact dependency copyright/license
texts, LGPLv3 and GPLv3 copies where required, corresponding source or a compliant
source offer and acquisition instructions, and preserve the user's ability to
replace/relink the Qt libraries and debug modifications as the applicable license
requires. Do not impose reverse-engineering restrictions that conflict with these
rights. Audit Qt Gui's bundled font/image/text libraries and plugins in the actual
deployment, not merely the four module names. A dynamically linked build alone is
not a complete licensing compliance process.

For the local reference build: Qt 6.8.3, MinGW GCC 13.1 (compiler/runtime source
licenses including GCC Runtime Library Exception). MinGW runtime files require
their own notices. MSVC builds instead need Microsoft's redistributable terms.
Linux AppImages also require an audit of every copied system library and plugin.
Do not assume a successful packaging job makes an artifact ready for publication.

- Qt licensing: https://doc.qt.io/qt-6/licensing.html
- LGPLv3: https://www.gnu.org/licenses/lgpl-3.0.html
- GPLv3: https://www.gnu.org/licenses/gpl-3.0.html
- Qt 6.8.3 source: https://download.qt.io/archive/qt/6.8/6.8.3/single/
- GCC runtime exception: https://www.gnu.org/licenses/gcc-exception-3.1.html

Release publication remains manual and requires the project owner's approval,
completion of the license inventory, and platform acceptance checks.
