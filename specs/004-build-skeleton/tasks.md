# 004 · 工程骨架任务与验收记录

依据[需求](spec.md)和[方案](plan.md)执行。下列编号只在 004 内使用，所属总任务为 [002 T01](../002-client-architecture/tasks.md) 与 [001 T01](../001-client-conventions/tasks.md)。方案复审、代码复审和工程骨架的独立验收均已通过。

## 执行清单

分工遵循 [002 的独立审查流程](../002-client-architecture/plan.md)。主代理只负责调度和管理，五个岗位由不同代理承担，均为默认速度。原始设计与独立方案审查分别用两位 `gpt-6.3-astra xhigh`。实施、全新独立代码审查和独立验证分别用三位 `gpt-6.2-sol xhigh`。

T02–T05 是同一组工程变更的交付步骤。以下阶段条件用于实施者逐项核对交付内容，满足后可开展下一步，不要求尚未交付的目标或测试存在。T05 交付完整工程并经 T06 独立代码审查 `PASS` 后，才由 T07 执行 A–D。阶段性交付、实现者自查均不能作为 AC 通过的依据。

- [x] T01 · AC-01 至 AC-06 · 前置为 001、002 和本规格三份文档齐备。独立审查本次范围、接口、分期、异常处理、依赖及每条 AC 的验证方法。记录版本及意见，结论为 `PASS` 后才进入实现。
- [x] T02 · AC-01、AC-02、AC-06 · 依赖 T01。新增根、客户端及 `src` CMake 组织，确定工具链、Qt 精确查找和双配置链接探针、测试开关、输出目录和符号选项。更新根第三方说明中的 C++ 条目。逐条对照方案核对配置项、失败条件和依赖说明，未引入后续目标或测试目录的悬空引用即可交付。
- [x] T03 · AC-01、AC-02、AC-04 · 依赖 T02。在 `src/core`、`ipc`、`buttons`、`services` 和 `platform/windows` 定义五个非 UI 库及分目录 CMake。交付角色名、端点表、按键表、档案判断和进程号。逐一对照接口表与原版键名，五库均有实现、非法值处理及正确依赖方向即可交付。
- [x] T04 · AC-01 至 AC-03、AC-06 · 依赖 T03。在 `src/ui`、`app`、`receiver`、`watchdog` 和对应 CMake 交付 UI 静态库、MOC 及四个普通权限入口。逐项对照四入口表核对源文件、链接关系、窗口类和具名退出回调。六库四程序均已定义，无业务副作用或未接入文件即可交付。
- [x] T05 · AC-02 至 AC-06 · 依赖 T03、T04。在 `tests/` 交付 GoogleTest 固定版本与校验规则、三组发现及下表用例，同时在客户端 CMake 的 `BUILD_TESTING` 条件内接入该目录。逐项核对用例、断言、独立入口、离屏初始化和失败处理，提交包含全部源码、依赖说明和测试的待审文件清单及版本。
- [x] T06 · AC-01 至 AC-06 · 依赖 T02–T05 交付。独立代码审查全部 CMake、代码、测试、依赖说明和变更边界。记录具体版本和问题，修订后复审，只有当前版本 `PASS` 才交独立验证。
- [x] T07 · AC-01 至 AC-06 · 依赖 T06。另一位独立 Sol 使用当前版本和独立构建目录执行 A–D，逐 AC 记录实际命令、配置、结果及证据。失败项回到受影响环节。全部通过后再回填 001、002 的 T01 及本阶段对应 AC，保留 T13 和发布验证的未完成状态。

## 验证方法

使用同一临时 PowerShell 会话，从仓库根目录执行以下命令。每轮选新的构建目录，不覆盖其他人的构建树。任何命令异常都要记录失败点，不以剩余步骤成功替代。

### A · 环境与配置

使用本机的 Qt 5.13.2 MSVC x64 安装前缀。在线配置使用固定归档地址。离线时把会话变量 `MOTEDECK_GTEST_ARCHIVE` 设为已取得的 v1.14.0 原始 tar.gz 路径。两者均核对[方案](plan.md)指定的校验值。核对配置输出中的前缀、模块版本、MSVC x64 平台以及 Debug、Release 三个模块的导入库与链接探针结果。记录选用方式和工具版本，证据中省略个人路径。

```powershell
git status --short --branch
git branch -vv
if (-not $env:QT5_ROOT) { throw '请设置 QT5_ROOT' }
foreach ($file in 'lib/cmake/Qt5Widgets/Qt5WidgetsConfig.cmake', 'bin/moc.exe',
                  'plugins/platforms/qoffscreen.dll', 'plugins/platforms/qoffscreend.dll') {
    if (-not (Test-Path -LiteralPath (Join-Path $env:QT5_ROOT $file))) { throw "缺少 $file" }
}
$env:Path = (Join-Path $env:QT5_ROOT 'bin') + ';' + $env:Path
$env:QT_QPA_PLATFORM_PLUGIN_PATH = Join-Path $env:QT5_ROOT 'plugins/platforms'
$build = Join-Path '.build' ('t01-' + [guid]::NewGuid().ToString('N'))
$options = @('-S', '.', '-G', 'Visual Studio 17 2022', '-A', 'x64', '-T', 'v143',
             "-DCMAKE_PREFIX_PATH=$env:QT5_ROOT", '-DBUILD_TESTING=ON')
if ($env:MOTEDECK_GTEST_ARCHIVE) {
    $options += "-DMOTEDECK_GTEST_ARCHIVE=$env:MOTEDECK_GTEST_ARCHIVE"
}
cmake --version
ctest --version
cmake -B $build @options
if ($LASTEXITCODE -ne 0) { throw '配置失败' }
```

### B · 双配置构建与测试

核对以下最小用例。测试组名前缀与下方正则匹配，允许增加同组用例。发现列表与实际运行均须有断言，不能用恒真断言或空测试代替。

| 组 | GoogleTest 用例 | 断言 |
| --- | --- | --- |
| core | `ProcessRole.Names`、`Channel.Endpoints`、`Profile.ExplicitTarget` | 一一核对四个名称、五对端点和唯一档案。覆盖非法枚举、空值、其他档案及设备显示名。 |
| buttons | `OrdinaryButtons.ChromecastLayout` | 独立写出原版表中排除麦克风后的 14 项，与实际顺序、唯一性和内容比对。 |
| ui | `MainWindow.OffscreenLifecycle` | 平台为 `offscreen`，派生类的元对象不同于 `QMainWindow`，窗口初始隐藏。显示后处理事件，验证可见、无边框、最小与最大尺寸和实际尺寸均为 880 × 660，关闭后不可见。 |

```powershell
$programs = 'MoteDeckWidget', 'MoteDeckService', 'MoteDeckReceiver', 'MoteDeckWatchdog'
$libraries = 'core', 'ipc', 'buttons', 'services', 'windows', 'ui'
foreach ($mode in 'Debug', 'Release') {
    cmake --build $build --config $mode --parallel --verbose
    if ($LASTEXITCODE -ne 0) { throw "$mode 构建失败" }
    $expected = @()
    foreach ($name in $programs) {
        $expected += "bin/$mode/$name.exe"
        if ($mode -eq 'Release') { $expected += "symbols/$mode/$name.pdb" }
    }
    foreach ($library in $libraries) { $expected += "lib/$mode/motedeck_$library.lib" }
    foreach ($group in 'core', 'buttons', 'ui') { $expected += "tests/$mode/motedeck_${group}_tests.exe" }
    foreach ($file in $expected) {
        $item = Get-Item -LiteralPath (Join-Path $build $file) -ErrorAction Stop
        if ($item.Length -le 0) { throw "空文件 $file" }
        $item | Select-Object Name, Length
    }
    ctest --test-dir $build -C $mode -N
    if ($LASTEXITCODE -ne 0) { throw "$mode 发现失败" }
    foreach ($group in 'core', 'buttons', 'ui') {
        ctest --test-dir $build -C $mode -R "^$group[.]" --output-on-failure --no-tests=error
        if ($LASTEXITCODE -ne 0) { throw "$mode $group 测试失败" }
    }
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode 全量测试失败" }
    & (Join-Path $build "tests/$mode/motedeck_buttons_tests.exe")
    if ($LASTEXITCODE -ne 0) { throw "$mode 独立按键测试失败" }
}
```

### C · 程序入口与依赖

在 A 的 Qt 环境中逐个运行当前构建的程序。10 秒为验证工具的等待上限。超时只终止本轮启动的对应实例并记录失败，禁止按进程名清理。核对程序在源代码中不显示临时窗口，只有离屏测试调用显示方法。

```powershell
foreach ($mode in 'Debug', 'Release') {
    foreach ($name in $programs) {
        $exe = (Resolve-Path -LiteralPath (Join-Path $build "bin/$mode/$name.exe")).Path
        $process = [System.Diagnostics.Process]::new()
        $process.StartInfo.FileName = $exe
        $process.StartInfo.UseShellExecute = $false
        $process.StartInfo.WindowStyle = [System.Diagnostics.ProcessWindowStyle]::Hidden
        try {
            if (-not $process.Start()) { throw "$mode $name 启动失败" }
            if (-not $process.WaitForExit(10000)) {
                $process.Kill()
                throw "$mode $name 未按时退出"
            }
            if ($process.ExitCode -ne 0) { throw "$mode $name 退出码 $($process.ExitCode)" }
            "$mode $name OK"
        } finally {
            $process.Dispose()
        }
    }
}
```

核对根与子目录 CMake 的目标依赖、VS 生成项目和 B 的编译链接命令。确认 Release 优化、编译调试信息、四个链接 PDB、动态运行库、仅 UI 有 Widgets、后台只有 Qt Core、测试库隔离、无 Python 或语音依赖。检查源码没有真实输入、配置、硬件访问、托盘、提权或启动其他角色的调用。核对 C++ 依赖说明、英文源码及回调生命周期。核对旧目录没有本次修改，生成物只在构建树。

### D · 配置失败与恢复

每次使用不同构建目录。逐项记录退出码和第一条相关诊断。只有因预期条件失败才满足该项，其他编译器故障或网络失败不能代替。错误版本只改新建的临时配置副本。不要修改 Qt 安装、清空其他缓存或改动用户环境。

| 场景 | 预期诊断与证据 |
| --- | --- |
| 禁用 Qt 查找 | 必需的 Qt5 被禁用，配置失败。 |
| 指定空前缀，另给有效的 `Qt5_DIR` | 缺少指定前缀的 Qt 配置或目录冲突，不能回落到另一目录。 |
| 包版本副本改成 5.13.3 | 要求精确 5.13.2，候选 5.13.3 被拒绝。若失败仅因为缺少下游组件，需修正版本检查。 |
| 同一有效 Qt 前缀，目标改为 Win32 | 配置报告目标与 MSVC x64 要求不符。A 中的双配置探针另行验证实际导入库与 x64 的链接兼容性。 |
| 显式归档不存在 | 指出归档不存在，不跳过测试或尝试下载。 |
| 恢复 | 去掉错误参数，使用 A 的前缀和 x64 在全新目录配置成功。重新核对精确版本、两组导入库及链接探针结果。 |

```powershell
cmake -B "$build-no-qt" @options -DCMAKE_DISABLE_FIND_PACKAGE_Qt5=ON
if ($LASTEXITCODE -eq 0) { throw '找不到 Qt 时仍配置成功' }
$otherOptions = @($options | Where-Object { $_ -notlike '-DCMAKE_PREFIX_PATH=*' })
$emptyPrefix = (New-Item -ItemType Directory -Path "$build-empty" -ErrorAction Stop).FullName
cmake -B "$build-wrong-prefix" @otherOptions "-DCMAKE_PREFIX_PATH=$emptyPrefix" "-DQt5_DIR=$env:QT5_ROOT/lib/cmake/Qt5"
if ($LASTEXITCODE -eq 0) { throw '错误前缀被其他 Qt 目录替代' }
$newer = (New-Item -ItemType Directory -Path "$build-newer" -ErrorAction Stop).FullName
$package = New-Item -ItemType Directory -Path (Join-Path $newer 'lib/cmake/Qt5') -ErrorAction Stop
$origin = Join-Path $env:QT5_ROOT 'lib/cmake/Qt5'
Copy-Item -LiteralPath (Join-Path $origin 'Qt5Config.cmake') -Destination $package.FullName -ErrorAction Stop
$version = Get-Content -LiteralPath (Join-Path $origin 'Qt5ConfigVersion.cmake') -Raw -ErrorAction Stop
if (-not $version.Contains('5.13.2')) { throw '源包的版本不符合基线' }
$version.Replace('5.13.2', '5.13.3') | Set-Content -LiteralPath (Join-Path $package.FullName 'Qt5ConfigVersion.cmake') -Encoding ASCII -ErrorAction Stop
cmake -B "$build-wrong-version" @otherOptions "-DCMAKE_PREFIX_PATH=$newer"
if ($LASTEXITCODE -eq 0) { throw '错误 Qt 版本被接受' }
$wrongPlatform = @($options | ForEach-Object { if ($_ -eq 'x64') { 'Win32' } else { $_ } })
cmake -B "$build-win32" @wrongPlatform
if ($LASTEXITCODE -eq 0) { throw '错误目标架构被接受' }
$missing = Join-Path (Get-Location).Path "$build-missing.tar.gz"
$noArchive = @($options | Where-Object { $_ -notlike '-DMOTEDECK_GTEST_ARCHIVE=*' })
cmake -B "$build-no-archive" @noArchive "-DMOTEDECK_GTEST_ARCHIVE=$missing"
if ($LASTEXITCODE -eq 0) { throw '缺少本地归档时仍配置成功' }
cmake -B "$build-retry" @options
if ($LASTEXITCODE -ne 0) { throw '修正参数后配置失败' }
git diff --check
if ($LASTEXITCODE -ne 0) { throw '变更格式检查失败' }
git status --short --branch
```

## 审查与验收记录

每轮记录角色、代理标识、日期、范围和版本。未提交版本用基准提交及本项文件清单、SHA-256 摘要识别，新增文件一并纳入。记录更新本身不改变已审代码版本。审查结论只用 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`。前一环节未通过不启动下一环节。修改涉及需求或契约时先更新三份文档并重新提交独立审查。

首轮设计以 `cd2a5d9` 为基准。修订前的文件摘要前 12 位如下，路径均相对 `specs/`。001 为 `001-client-conventions/tasks.md`（`9EF8F13AEB07`）。002 为 `002-client-architecture/` 下的 spec、plan、tasks（`368C9A6DE065`、`5EFF2BD45955`、`6FF91F91FF2C`）。004 为 `004-build-skeleton/` 下的 spec、plan、tasks（`54367A914064`、`742627FDFC34`、`18732DA23307`）。

第二轮复审基准为 `cd2a5d9`。001 的 `tasks.md` 为 `9EF8F13AEB07`。002 的 spec、plan、tasks 分别为 `368C9A6DE065`、`E6959DC69CDA`、`7054AC630591`。004 的 spec、plan、tasks 分别为 `966EEEE89240`、`8B75180A145E`、`004A10FE543B`。摘要为复审时 SHA-256 的前 12 位。

| 环节 | 人员、日期及版本 | 结论或进度 | 问题、处理与复核证据 |
| --- | --- | --- | --- |
| 原始设计 | `phase1_t01_design`，2026-12-27，首轮 | 已交审 | 004 全文和 001、002 关联项 |
| 独立方案审查 | `review_004`，2026-12-27，首轮 | `CHANGES_REQUIRED` | 补齐 Qt 精确来源与架构、岗位隔离与版本证据，解除 T02–T05 的验证循环。 |
| 设计修订 | `phase1_t01_design`，2026-12-27，第二轮 | 已交复审 | 002 分工与记录，004 AC-06、Qt 配置检查、T02–T07 依赖和 A、D 步骤已修订。 |
| 独立方案复审 | `review_004`，2026-12-27，第二轮 | `PASS` | 复核第二轮文件摘要。首轮关于 Qt 来源与架构、岗位隔离、版本证据和任务依赖的意见均已关闭。 |
| 实施 | `implement_004`，2026-12-27，基准 `cd2a5d9` | T02–T05 已交付 | 交付文件、首轮摘要和交付前核对见下文。 |
| 全新 Sol 独立代码审查 | `code_review_004`，2026-12-27，首轮，基准 `cd2a5d9` | `CHANGES_REQUIRED` | 30 个文件摘要均匹配。AC-05、AC-06 的 GoogleTest 归档校验可被 `FETCHCONTENT_SOURCE_DIR_GOOGLETEST` 绕过。AC-06 的 Qt 实际链接可被 `CMAKE_MAP_IMPORTED_CONFIG_DEBUG=Release` 改写。 |
| 实施修订 | `implement_004`，2026-12-27，基准 `cd2a5d9` | 已交复审 | 保证测试依赖使用固定归档填充，并将四个 Qt 导入库的 Debug、Release 映射分别固定到受检配置。两处修订摘要和静态核对见下文。 |
| 独立代码复审 | `code_review_004`，2026-12-27，基准 `cd2a5d975232b7557f161158bbec45413c4b359f` | `PASS` | 30 个文件摘要均匹配。`tests/CMakeLists.txt`（`FE3D4BCF963F`）固定归档填充并拒绝源码覆盖。`cmake/VerifyQt.cmake`（`915D9E248AFA`）将 Debug、Release 分别映射到受检导入库。首轮两项均关闭。 |
| 第三位 Sol 独立验证 | `verify_004`，2026-12-27，基准 `cd2a5d975232b7557f161158bbec45413c4b359f` | `PASS` | 验证前后核对 30 个摘要均与 T06 一致。A–D 的双配置构建、测试、入口、依赖、失败与恢复证据见下表。 |

### T02–T05 待审版本

下列路径相对仓库根目录，摘要为 SHA-256 的前 12 位。交付前静态核对确认六个静态库、四个 Windows 入口、三组测试及五个用例均有定义。五对端点与方案一致，14 个普通键与旧版 `CHROMECAST_HOTSPOTS` 排除 `mic` 后的顺序一致。本地 GoogleTest 原始归档的 SHA-256 与固定值一致。源文件空白检查和 `git diff --check -- THIRD_PARTY_NOTICES.md` 通过。A–D 由 T07 执行。

首轮代码审查采用下表同一组文件，其中 `VerifyQt.cmake` 的摘要为 `B80E23FA3228`，`tests/CMakeLists.txt` 的摘要为 `D716C702559B`。本次只修订这两份构建脚本，其余 28 个受审文件的摘要仍与首轮一致。交付前静态核对了归档填充的前置检查、Qt 映射与受检配置的一致性、修订文件的空白和归档摘要。双配置链接、构建、测试和失败恢复结果待 T07 验证。

| 待审文件 | 摘要 |
| --- | --- |
| `CMakeLists.txt` | `04EF54BB2B64` |
| `THIRD_PARTY_NOTICES.md` | `8549D45CB78F` |
| `apps/windows/motedeck-cpp/CMakeLists.txt` | `CB827323965D` |
| `apps/windows/motedeck-cpp/cmake/VerifyQt.cmake` | `915D9E248AFA` |
| `apps/windows/motedeck-cpp/cmake/qt_link_probe.cpp` | `1B1947F65074` |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `72CC3BF7E422` |
| `apps/windows/motedeck-cpp/src/app/service_main.cpp` | `896CC4BB4CCD` |
| `apps/windows/motedeck-cpp/src/app/widget_main.cpp` | `53484400A281` |
| `apps/windows/motedeck-cpp/src/buttons/CMakeLists.txt` | `4706FE2A55CC` |
| `apps/windows/motedeck-cpp/src/buttons/ordinary_buttons.cpp` | `418D7045FCA5` |
| `apps/windows/motedeck-cpp/src/buttons/ordinary_buttons.h` | `4B1762FE6063` |
| `apps/windows/motedeck-cpp/src/core/process_role.cpp` | `6ACF02AAF89B` |
| `apps/windows/motedeck-cpp/src/core/process_role.h` | `68F7117ACD6D` |
| `apps/windows/motedeck-cpp/src/core/remote_profile.h` | `5C5264B6F89D` |
| `apps/windows/motedeck-cpp/src/ipc/CMakeLists.txt` | `8212A5348794` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/channel.cpp` | `3F1A65705DC1` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/channel.h` | `E0D42D2739BB` |
| `apps/windows/motedeck-cpp/src/platform/windows/process_identity.cpp` | `8597F68D82D3` |
| `apps/windows/motedeck-cpp/src/platform/windows/process_identity.h` | `4D479B9CC7FF` |
| `apps/windows/motedeck-cpp/src/receiver/main.cpp` | `55B48B8D3312` |
| `apps/windows/motedeck-cpp/src/services/profile_support.cpp` | `1E6798658B34` |
| `apps/windows/motedeck-cpp/src/services/profile_support.h` | `6BB776E94AB8` |
| `apps/windows/motedeck-cpp/src/ui/main_window.cpp` | `E800B199A67E` |
| `apps/windows/motedeck-cpp/src/ui/main_window.h` | `BA1257CE6D11` |
| `apps/windows/motedeck-cpp/src/watchdog/CMakeLists.txt` | `036821AC9CD6` |
| `apps/windows/motedeck-cpp/src/watchdog/main.cpp` | `58BFC742A4D9` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `FE3D4BCF963F` |
| `apps/windows/motedeck-cpp/tests/buttons_tests.cpp` | `957DB69BF73B` |
| `apps/windows/motedeck-cpp/tests/core_tests.cpp` | `9223387F0D70` |
| `apps/windows/motedeck-cpp/tests/ui_tests.cpp` | `AC299AF68D83` |

### 验收结果

Windows x64 开发机采用 CMake / CTest 3.24.2、Visual Studio 2022 v143、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、C++17 及 Qt 5.13.2 MSVC x64。`QT5_ROOT` 由会话提供，`MOTEDECK_GTEST_ARCHIVE` 使用本地 `packages/googletest-v1.14.0.tar.gz`。实测 SHA-256 为 `8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7`，与方案一致。A–D 的日志在隔离构建树 `.build/t01-8ee17b3f31864c47bd47f2f2ecf8a6c8/acceptance/`，产物路径相对该构建树的根。

| AC | 计划证据 | 实际命令、配置及结果 | 未通过原因或证据位置 |
| --- | --- | --- | --- |
| AC-01 | A、B、C 的两套产物和 Release 链接命令 | `PASS`。按 A 从根配置一次，`cmake --build $build --config $mode --parallel --verbose` 两次退出码均为 0。每个配置有四个具名程序、六个静态库和三个测试程序，文件均非空。Release 项目编译用 `/O2 /Zi`，四个入口链接用 `/DEBUG:FULL /OPT:REF /OPT:ICF /INCREMENTAL:NO`。 | `Debug-build.log`、`Release-build.log`。`symbols/Release/` 下 Widget、Service、Receiver、Watchdog 的同名 PDB 分别为 1,404,928、1,044,480、1,019,904、1,019,904 字节。Release 的四个 `LNK4099` 警告指向 Qt 静态启动库的 `qtmain.pdb`，四份项目 PDB 均已生成。 |
| AC-02 | B、C 的依赖图、项目和链接输入 | `PASS`。对比 CMake、两配置的 `.vcxproj`、实际链接行和 `dumpbin /dependents`。Widgets 只用于 Widget、UI 库和 UI 测试，Gui 随 Widgets 引入。三个后台程序的 Qt 运行依赖均为 Core。core、buttons 及相应测试均无 Qt 依赖，业务库无 UI 或 Windows 适配层反向依赖。GoogleTest 只进入测试目标。 | `*-deps.log` 和两配置构建日志。本工程未引入 Python、PySide、Qt Quick、QML、其他机型或语音依赖。另用 `-DCMAKE_DISABLE_FIND_PACKAGE_Python3=ON` 在新目录配置、构建两种配置，CTest 各通过 5/5，确认 GoogleTest 的 Python 查找为可选。见 `no-python-*.log`。 |
| AC-03 | B 的离屏用例及 C 的八次启动和退出 | `PASS`。按 C 依次启动四个入口，两配置共八次，退出码均为 0，耗时 146–276 毫秒。核对四个 Windows 入口的普通权限清单、栈生命周期和具名退出回调。仅离屏测试调用 `show()`。`ui.MainWindow.OffscreenLifecycle` 两次均通过，验证派生类元对象、初始隐藏、无边框、固定 880 × 660 和关闭后不可见。 | `Debug-ctest-ui.log`、`Release-ctest-ui.log`、两配置构建日志及四个入口源码。测试入口设置 `offscreen`，生产入口没有该设置或访问业务配置、设备、输入、托盘及其他角色进程的调用。 |
| AC-04 | B 的三个 core 用例和普通键表 | `PASS`。`core.ProcessRole.Names`、`core.Channel.Endpoints`、`core.Profile.ExplicitTarget`、`buttons.OrdinaryButtons.ChromecastLayout` 在两配置均通过。四个角色名、002 的五对端点、非法枚举和档案拒绝条件均有断言。14 项逐条匹配旧版 `CHROMECAST_HOTSPOTS` 除 `mic` 外的原顺序，含两侧音量键和静音。 | 两配置 `*-ctest-core.log`、`*-ctest-buttons.log` 及测试期望表。 |
| AC-05 | A、B 的依赖校验、分组发现、测试计数和独立执行 | `PASS`。本地归档 SHA-256 匹配。GoogleTest 与自有目标实测使用 Debug `/MDd`、Release `/MD`。`ctest --test-dir $build -C $mode -N` 两次各发现 5 项，core / buttons / ui 分别为 3 / 1 / 1。按 B 的三个正则分组和全量命令执行，组内均通过，全量各 5/5。移除子会话 PATH 中本次 Qt `bin` 及平台插件变量，再单独运行 `motedeck_buttons_tests.exe`，两次各通过 1/1。 | 两配置 `*-discovery.log`、`*-ctest-*.log`、`*-standalone-buttons.log` 及 `*-build.log`。 |
| AC-06 | A、C、D 的构建边界、说明、错误来源与修正后配置 | `PASS`。指定前缀解析为 Qt 5.13.2 MSVC x64，Core、Gui、Widgets 及 WinMain 的 Debug 带 `d` 后缀，Release 对应同源正式库。Debug、Release 的三个模块 x64 链接探针均通过。D 的五个错误参数各退出 1，恢复参数后新目录配置退出 0，输出同一版本、两组导入库及两次探针通过。 | `configure.log`、`retry.log` 和下表。附带 `-DCMAKE_MAP_IMPORTED_CONFIG_DEBUG=Release` 的复测仍用已检查的 Debug 导入库。已核对 C++ 英文源码、具名回调及第三方说明中的固定来源、版本、阶段和分发影响。旧版目录、素材和档案无改动，构建产物位于隔离构建树。`git diff --check` 通过。 |

#### D 的配置诊断

| 场景 | 退出码与首条相关诊断 | 日志 |
| --- | --- | --- |
| `-DCMAKE_DISABLE_FIND_PACKAGE_Qt5=ON` | 1，必需包 Qt5 被禁止查找。 | `no-qt.log` |
| `-DCMAKE_PREFIX_PATH` 为空目录且 `Qt5_DIR` 有效 | 1，首个前缀必须包含 `lib/cmake/Qt5/Qt5Config.cmake`。首次自动匹配误将跨行诊断当作不匹配，以新目录复跑并核实实际诊断。 | `wrong-prefix.log`、`wrong-prefix-recheck.log` |
| 临时副本的 Qt 包版本改为 5.13.3 | 1，要求精确匹配 5.13.2，候选 5.13.3 被拒绝。 | `wrong-version.log` |
| `-A Win32` | 1，工程需要 Windows MSVC x64 目标。 | `win32.log` |
| `-DMOTEDECK_GTEST_ARCHIVE` 指向不存在的文件 | 1，显式归档路径不存在或不是文件，未进入依赖获取。 | `no-archive.log` |
| 恢复 A 的有效参数 | 0，Qt 5.13.2、两组同源导入库及 Debug、Release MSVC x64 链接探针均通过。 | `retry.log` |

以上均为开发机、纯逻辑和离屏检查。002 T13 的增量、关闭测试构建和符号断点另记。实际页面、托盘、遥控器、语音及发布包均不在本表中判定。
