# Notices

## Project License

小黑不黑 OEM 检索工具 is licensed under GPL-3.0-or-later. See `LICENSE`.

## Qt

This application is built with the open source edition of Qt 6 and dynamically links to Qt libraries.

The current application code uses these Qt modules:

- Qt Core
- Qt Gui
- Qt Widgets
- Qt Sql

The Windows package is created with `windeployqt`, so the final package may contain additional Qt runtime DLLs and plugins needed by those modules. The generated package includes `QT_DEPENDENCIES.txt` listing the Qt files that were actually shipped.

Qt and third-party code bundled with Qt are licensed under their own terms. The package copies available Qt license texts into the `licenses/` directory.

## User Rights

Because this project is distributed under the GPL, recipients may run, study, share, and modify the program under the GPL terms.

The packaged application uses Qt dynamic libraries. Users may replace the Qt DLLs and plugins in the package with compatible versions, subject to Qt and system ABI compatibility.

## MSVC Runtime

The default package does not bundle Microsoft Visual C++ runtime files. Users who need them should install the official Microsoft Visual C++ Redistributable.
