# 小黑不黑 OEM 检索工具

Qt/CMake 单机版 OEM 目录搜索工具，用于在本机目录中扫描 `.xlsx` 和 `.csv` 文件并快速检索 OEM 编号。

## 功能

- 选择一个或多个本机目录。
- 递归扫描 `.xlsx` 和 `.csv` 文件。
- 不依赖 Excel 表头，读取所有 Sheet、所有行、所有单元格。
- 搜索时忽略空格、横杠、点、斜杠、下划线等常见分隔符。
- 显示文件名、Sheet、行号、列号、匹配内容和整行预览。
- 双击结果可打开源文件。
- 支持增量索引：再次扫描时跳过未变化文件，只处理新增、修改、删除的文件。

示例：

- `A11350111` 可以匹配 `A11-350111`
- `VWF0601` 可以匹配 `VWF 0601`

## 开源许可

本项目以 GPL-3.0-or-later 开源发布。详见 [LICENSE](LICENSE)。

项目使用 Qt 6 开源版构建。当前代码只使用 Qt 的常见桌面模块，包括 Core、Gui、Widgets 和 Sql；发布包通过动态链接方式分发 Qt DLL 和插件。Qt 本身及其第三方组件遵循各自许可证，发布包会附带 `NOTICE.md`、`LEGAL_NOTICE.txt`、Qt 许可证文件和 `QT_DEPENDENCIES.txt`。

这不是法律意见；发布前仍建议按你的实际发行范围做一次许可证复核。

## 构建

当前工程使用 Qt 6、CMake，可使用 MinGW 或 MSVC 构建。

MinGW 示例：

```powershell
$env:Path='D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.11.1\mingw_64\bin;' + $env:Path
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' -S . -B build -G 'MinGW Makefiles' -DCMAKE_PREFIX_PATH='D:\Qt\6.11.1\mingw_64' -DCMAKE_CXX_COMPILER='D:\Qt\Tools\mingw1310_64\bin\g++.exe' -DCMAKE_MAKE_PROGRAM='D:\Qt\Tools\mingw1310_64\bin\mingw32-make.exe'
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build
```

运行测试：

```powershell
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe' --test-dir build --output-on-failure
```

## 打包

使用 MSVC Release 构建并收集 Qt 运行库：

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package-msvc.ps1
```

生成结果：

```text
dist/小黑不黑_OEM检索工具/
dist/小黑不黑_OEM检索工具.zip
```

默认打包策略：

- 使用 `windeployqt` 收集 Qt 动态库和插件。
- 不做 Qt 静态链接。
- 只保留 SQLite SQL 驱动 `sqldrivers/qsqlite.dll`。
- 随包写入 `LEGAL_NOTICE.txt`、`NOTICE.md`、`LICENSE`、Qt 许可证文件和 `QT_DEPENDENCIES.txt`。
- 默认不捆绑 MSVC 运行库。目标电脑如缺少运行库，请安装 Microsoft Visual C++ Redistributable。

如果你确认需要把 MSVC 运行库也放入发布包，可以显式传入：

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package-msvc.ps1 -IncludeCompilerRuntime
```

## 说明

`.xlsx` 本质是 zip 包。为了避免引入额外第三方库，程序会调用 Windows PowerShell 的 `Expand-Archive` 解压临时副本，然后用 Qt XML 解析 workbook 内容。

索引数据库会记录文件路径、大小和修改时间。再次扫描同一目录时，如果文件没有变化，会直接跳过解析和写库。
