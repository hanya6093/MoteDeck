# 011 · 窗口外壳任务与验收记录

[需求](spec.md) · [设计](plan.md) · [002 T04b](../002-client-architecture/tasks.md)。设计版 2，首轮六项 CHANGES_REQUIRED，已按七组意见修订，等待独立复审。没有实施、构建、测试或实机结论。AC 均指 011。A–F 分别验收，不能以整项一次审查代替各项结论。

## 版本与交接

- 设计工作树 `feature/client-architecture`，基准 `00570d50a8fcac3d2e4b5eef072a47ad39030772`。v0.4.9 对照 `5f85d98`。改动范围为本目录 `spec.md`（范围及 AC）、`plan.md`（契约、恢复和接线）、`tasks.md`（分工、步骤和证据）。交接附三份 SHA-256，不能只对已跟踪文件做差异检查。008 输入取 `.build/work-008a`，007 参考 `.build/work-007/specs/007-config-compatibility/`，两者工作树基准 `e2f511f`。004、005、009、010 按主工作区约定。实际合入前检查相对链接所指版本。
- 下表锁定本轮 [008 资源](../008-ui-resources/tasks.md) 的设计来源。记录的是输入版本，不代表上游各项代码和独立验证均已通过。实施前登记 A04、B04、C04 实际交付、独立验证版本和清单。只追加审查记录不改变技术基准，接口或行为变化则先修订并独立复审受影响项。

| 008 文件 | SHA-256 |
| --- | --- |
| `spec.md` | `08E3985841AFF12279E53C041854ADF0C84529D0ADA7B397666096CD899DAE0C` |
| `plan.md` | `896FF04EA5866BC066CD7F31DEFE4EC95F92E299623B4FF478CEF7D268D83087` |
| `tasks.md` · A03 复审前 | `4E211F9A95B2C531375E6646BB7E2F3585A8A0FC4AB468C34C5193CBBBD2FDE1` |
| `tasks.md` · 追加 A04 结果后 | `36CF8C001AD4E3F955D0B3266625B862C6443B1FD16A59D600B144BD2F0324E1` |

按 [002 独立审查顺序](../002-client-architecture/plan.md) 配置每项五个不同岗位。主代理仅调度和管理。原始设计、独立方案审查分别由两位不同的 `gpt-6.3-astra xhigh` 承担。实施、全新独立代码审查、第三位独立验证分别由不同的 `gpt-6.2-sol xhigh` 承担。均默认速度，不启用 1.5 倍。不得自批或兼任。下方各项的 01 可提前按约定接口审查，02 须本版 01 `PASS`、直接前置独立验证通过且契约已复核才开始。03 审查本版代码和测试，只有 03 `PASS` 后 04 才运行独立验证。

每项文档与实现分开提交，实现含本项测试及必要接线，不能捎带下一项或其他工作区改动。未获提交授权时分别交文档清单与各项实现清单，不执行提交。每轮列角色、代理、日期、范围、提交号，未提交版列基准、所有相对路径、前后摘要和改动内容，含共享文件、本项新增文件。验证前后逐一复核。结论只能为 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`。发现缺陷先在相应原规格补复现、验收、方案和修复任务，独立复审后再改代码和回归。新增独立功能、模块或构建变动另走完整流程。阻塞须列出具体条件及影响，不继承已变更版本的结论。

## 第一阶段任务

下列相对代码路径以 `apps/windows/motedeck-cpp/` 为根。A–E 的 02 各含 `src/CMakeLists.txt`、`tests/CMakeLists.txt` 中本项最小接线和 `tests/ui/` 的对应 GoogleTest、夹具及独立期待值。首次引入词条时以 008 工具显式维护 `translations/motedeck_zh_CN.ts`。每项 02 结束交付可独立构建的实际文件清单和 AC 到测试名的映射。01、03 只审查指定范围并交版本化意见，04 仅在隔离构建树和本页留验收证据。不得改动原版和用户数据。

版本 2 复审任务沿用各项 01 编号，范围增加[首轮处置表](#首轮处置表)对应问题及所有受影响的调用方、测试和文档。每项只按本轮受审版本和结论放行。B 至 E 的 02 同时更新 A 的共享装配入口以接入本阶段已有能力，不能把首次显示挪到测试程序。各项 03 核对同一生产对象和启动顺序，各项 04 复跑 V1。

### A · 首屏外观

- [ ] A01 · AC-01、AC-02、AC-13、AC-14 · 依赖本版三份文档和指定的 008 输入。核对方案 0、A、共同约束及 V0、V1，逐项追踪旧 AppConfigLocation、首个窗口、Qt 5 读取和回收路径。交审查记录，设计 `PASS` 才进入前置复核。
- [ ] A01-I · AC-01 至 AC-15 · 依赖 A01 和 008 A04/B04/C04 同版独立通过。复核主仓已经同步并完成集成回归的 008 实际头文件、三表、CMake 目标、资源测试和 Widget 入口，逐条填写下方接口复核表，检查 009 是否已合入。交实物差异和受影响范围，无未决差异、需要时已复审才允许 A02。
- [ ] A02 · AC-01、AC-02、AC-13、AC-14 · 依赖 A01-I。修改 `src/ui/shell/appearance_source.*`、`shell_startup.*`、`src/platform/windows/ui/appearance_file.cpp` 和 `src/app/widget_main.cpp` 的 008 组装位置。交同句柄只读及原生错误映射、可替换的启动器、UI 库中的统一首帧组装、Idle 与显示流程、提前停止及 V1 夹具。按 V1 追踪每个完成分支和所有权，确认没有业务读写、重复样式或生产路径开关后交审。
- [ ] A03 · AC-01、AC-02、AC-13、AC-14 · 依赖 A02。审查本项清单及 V1 期待，核对启动失败与读失败可分辨、建窗/首次显示路径唯一、工作线程、只读、无目录回退、异步对象存活和两种入口，所有问题关闭并 `PASS` 后交验证。
- [ ] A04 · AC-01、AC-02、AC-13、AC-14 · 依赖 A03。执行 V0、V1，在隔离目录记录两种语言、首屏顺序、异常及停止结果。专项与全量均通过、TS 未变、清理可核实才交 B。

### B · 外壳和标题区

- [ ] B01 · AC-03、AC-04、AC-13、AC-14 · 依赖三份文档及 A 接口。审查方案 B、V0、V2，对照 QML 边距、原件、像素比、图标输入、译文及 QSS 冲突。逐项交结论，`PASS` 后才可实施。
- [ ] B02 · AC-03、AC-04、AC-13、AC-14 · 依赖 B01、A04。修改 `src/ui/main_window.*`、`src/ui/shell/` 的 ShellThemeSync、标题、标志、`shell_art.*`、`shell_text.h` 和 `resources/` 的外壳 qrc、三份共享样式。交固定布局、四种标志呈现、两个原窗口图标、品牌请求和 V2 测试。按几何表和素材清单逐项核对，保留默认构造和隐藏入口后交审。
- [ ] B03 · AC-03、AC-04、AC-13、AC-14 · 依赖 B02。审查本项源码、TS、QSS、qrc 和 V2 的独立基准，核对静态库资源、原生图标解码边界、错误回退及无额外插件。问题关闭且 `PASS` 后交验证。
- [ ] B04 · AC-03、AC-04、AC-13、AC-14 · 依赖 B03。执行 V0、V2，记录各语言、主题和品牌的实际矩形、图形、外观及依赖差额。未接 C 前验证按钮视觉，不声明实际动作或锁定。离屏和构建均通过才交 C，图标失败后操作归 C04，忙锁与往返归 D04，桌面归 F04。

### C · 窗口移动、最小化、恢复和关闭

- [ ] C01 · AC-04 至 AC-06、AC-13、AC-14 · 依赖三份文档及 B 契约。对照方案 C、V0、V3 和旧窗口测试，复核公开 Qt 5.13 签名、命中边界、系统装饰回退、默认与托管关闭。交独立结论，`PASS` 后才可实施。
- [ ] C02 · AC-04 至 AC-06、AC-13、AC-14 · 依赖 C01、B04。修改 `src/ui/main_window.*`、`src/ui/shell/` 的窗口意图及 chrome 接口、`src/platform/windows/ui/window_chrome.cpp` 和 Widget 及测试的应用前设置。交真实消息判断、仅替换 Win32 调用的记录器、托管关闭许可和失主留窗协议。按原生消息表和生命周期表核对，确认无后台操作、无全局捕获后交审。
- [ ] C03 · AC-04 至 AC-06、AC-13、AC-14 · 依赖 C02。检查 C02 全清单和 V3 断言，逐项追踪消息过滤、重复请求、提前销毁、默认 close、失主和资源归还。原测试不削弱，`PASS` 后才交验证。
- [ ] C04 · AC-04 至 AC-06、AC-13、AC-14 · 依赖 C03。执行 V0、V3。用真实决策及合成调用核对原生消息、图标失败后按钮、明暗同步、失主隔离及默认关闭，均符合方案才交 D。明确离屏无法证明桌面移动、DWM 或系统激活。

### D · 导航和两页容器

- [ ] D01 · AC-03、AC-04、AC-06 至 AC-10、AC-13、AC-14 · 依赖三份文档及 B、C 契约。审查方案 D、V0、V4，按旧按下路径、页面懒加载、初始恢复、焦点闭环及禁用例外列意见。`PASS` 后才可实施。
- [ ] D02 · AC-03、AC-04、AC-06 至 AC-10、AC-13、AC-14 · 依赖 D01、C04。修改 `src/ui/main_window.*`、`src/ui/shell/navigation_rail.*`、`page_host.*`、对应页接口和 B 的图形、三份共享 QSS。交两槽挂载、物理按下去重、鼠标焦点策略、动画、焦点、状态锁、受限恢复和 V4 测试。核对全部入口同源、无语音内容、无页面业务和重复通用样式后交审。
- [ ] D03 · AC-03、AC-04、AC-06 至 AC-10、AC-13、AC-14 · 依赖 D02。检查 D02 全清单和 V4 测试，核对布局及渲染、正常按下次数、当前页一致、失败重试、旧索引、焦点代理和禁用负例。`PASS` 后才交验证。
- [ ] D04 · AC-03、AC-04、AC-06 至 AC-10、AC-13、AC-14 · 依赖 D03。执行 V0、V4。补验 B 的几何及品牌锁、C 的恢复，记录两槽实例计数、焦点序列和语音零命中，有效与无效操作均可复现才交 E。AC-10 先验锁定部分，草稿结论待 E。

### E · 切页保护和错误层

- [ ] E01 · AC-06、AC-08 至 AC-14 · 依赖三份文档及 C、D 契约。审查方案 E、V0、V4、V5。分别推演同步、异步、拒绝、超时与撤销，审核旧正文、模态交互、草稿边界和 T04f 交接。交状态和证据缺口，`PASS` 后才可实施。
- [ ] E02 · AC-06、AC-08 至 AC-14 · 依赖 E01、D04。修改 `src/ui/shell/page_transition.*`、`page_switch_error.*`、`shell_text.h`、D 的页接口及窗口提交入口、共享 QSS。交受控占用接口、真实输入框选区保护、空闲直通、等待拦截、单次确认、失效撤销、失败层和 V5 替身。按步骤逐一核对票据、清理、错误和重入，确认无实际录入、写盘或隐式保存后交审。
- [ ] E03 · AC-06、AC-08 至 AC-14 · 依赖 E02。核对本项清单和 V4/V5 断言，检查每次请求的状态转移、迟到和失主、失败重试、焦点及中英文泄漏，确认正常路径仍等价，`PASS` 后才交验证。
- [ ] E04 · AC-06、AC-08 至 AC-14 · 依赖 E03。执行 V0、V4、V5，记录按顺序观察到的调用、次数、原稿相等判定、失效与恢复。无重复切换、误清、误保存、用户数据输出或残留回调才交 F。

### F · 测试构建与桌面对照

- [ ] F01 · AC-14、AC-15，复核 AC-01 至 AC-13 的桌面适用部分 · 依赖三份文档及 A–E 契约。审查方案 F、V0、V6 的隔离、构建边界、参数及真实 Windows 对照条件。交独立意见，`PASS` 后才可实施。
- [ ] F02 · AC-14、AC-15 · 依赖 F01、E04。仅改 `tests/CMakeLists.txt` 和 `tests/ui/shell_desktop/`，交显式测试目标、原始参数检查、受控进程退出码、真实鼠标选择检查与临时目录清理。核对同一静态库、部署、失败拒绝、无真实配置及测试宿主不会被常规 CTest 启动后交审。
- [ ] F03 · AC-14、AC-15 · 依赖 F02。独立核对 F02 清单与 V6 命令，检查A 的公共首次显示调用、有效和错误退出可区分、生产目标隔离、场景可复现性和截图比较范围。确认无业务接线、无回退真实根，`PASS` 后才交验证。
- [ ] F04 · AC-01 至 AC-15 · 依赖 F03。执行 V0、V6，复核 A04 至 E04 同版证据，追加真实桌面记录、完整构建及关闭测试的清单。全部第一阶段必需项通过才报告 011 第一阶段完成。无旧版隔离基准或桌面不可用时，记录阻塞与待实测，独立保留已验项。

## 验证方法

### V0 · 各项单独执行的构建与回归

以下命令供独立验证使用。实施维护词条时另在其专用构建树显式执行 `cmake --build $build --config Debug --target motedeck_update_translations`，并在交审前补齐译文。独立验证不更新译稿。每项按[004 清单 A](../004-build-skeleton/tasks.md) 在仓库根目录的新 PowerShell 会话检查 Git 分支、受审版本、本地 Qt 5.13.2 MSVC x64 前缀、VS 2022 v143、SDK、CMake / CTest 版本和固定 GoogleTest 归档。已有提交用提交号，其他文件逐项核 SHA-256。构建树独立，记录命令和退出码。`$item` 每轮只取本次交付字母。

~~~powershell
git status --short --branch
git branch -vv
$item = 'A'
$suites = @{ A='ShellAppearance'; B='ShellLayout'; C='ShellWindow'
             D='ShellNavigation'; E='ShellTransition'; F='Shell' }
if (-not $suites.ContainsKey($item)) { throw '未知交付' }
if (-not $env:QT5_ROOT) { throw '缺少 QT5_ROOT' }
foreach ($file in 'lib/cmake/Qt5Widgets/Qt5WidgetsConfig.cmake','bin/moc.exe','bin/rcc.exe',
                  'bin/lupdate.exe','bin/lrelease.exe','bin/lconvert.exe',
                  'plugins/platforms/qoffscreen.dll','plugins/platforms/qoffscreend.dll') {
    if (-not (Test-Path -LiteralPath (Join-Path $env:QT5_ROOT $file))) { throw "缺少 $file" }
}
$env:Path = (Join-Path $env:QT5_ROOT 'bin') + ';' + $env:Path
$env:QT_QPA_PLATFORM_PLUGIN_PATH = Join-Path $env:QT5_ROOT 'plugins/platforms'
$options = @('-S', '.', '-G', 'Visual Studio 17 2022', '-A', 'x64', '-T', 'v143',
             "-DCMAKE_PREFIX_PATH=$env:QT5_ROOT", '-DBUILD_TESTING=ON')
if ($env:MOTEDECK_GTEST_ARCHIVE) {
    $options += "-DMOTEDECK_GTEST_ARCHIVE=$env:MOTEDECK_GTEST_ARCHIVE"
}
$ts = 'apps/windows/motedeck-cpp/translations/motedeck_zh_CN.ts'
$hash = (Get-FileHash -LiteralPath $ts -Algorithm SHA256).Hash
$time = (Get-Item -LiteralPath $ts).LastWriteTimeUtc
$run = Join-Path '.build' ('t04b-' + $item + '-' + [guid]::NewGuid().ToString('N'))
foreach ($lang in 'zh_CN','en') {
    $build = Join-Path $run $lang
    $opts = @($options)
    if ($lang -eq 'en') { $opts += '-DMOTEDECK_DEFAULT_LANGUAGE=en' }
    cmake -B $build @opts
    if ($LASTEXITCODE -ne 0) { throw "$lang 配置失败" }
    foreach ($mode in 'Debug','Release') {
        cmake --build $build --config $mode --parallel --verbose
        if ($LASTEXITCODE -ne 0) { throw "$lang $mode 构建失败" }
        cmake --build $build --config $mode --target motedeck_check_translations --verbose
        if ($LASTEXITCODE -ne 0) { throw "$lang $mode 译文检查失败" }
        ctest --test-dir $build -C $mode -N
        if ($LASTEXITCODE -ne 0) { throw '测试发现失败' }
        $filter = '^ui[.]' + $suites[$item]
        foreach ($pattern in $filter,'^ui[.]','^resources[.]','^core[.]','^buttons[.]') {
            ctest --test-dir $build -C $mode -R $pattern --no-tests=error --output-on-failure
            if ($LASTEXITCODE -ne 0) { throw "$lang $mode $pattern 失败" }
        }
        ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
        if ($LASTEXITCODE -ne 0) { throw "$lang $mode 全量失败" }
        if ((Get-FileHash -LiteralPath $ts -Algorithm SHA256).Hash -ne $hash -or
            (Get-Item -LiteralPath $ts).LastWriteTimeUtc -ne $time) { throw '译稿被改写' }
    }
}
git diff --check
if ($LASTEXITCODE -ne 0) { throw '变更格式检查失败' }
git status --short --branch
~~~

- 每轮检查 `ctest -N` 列表、专项与全量数目和实际断言。后项必须保留已交付专项，F 复跑全部 `ui.Shell`。诊断及进程等已有组同时按其独立要求回归。禁止把过滤器零命中、跳过、超时、其他目标失败或意外桌面弹窗写成通过。保存编译链接要点及构建日志相对位置。包含未跟踪文件的格式、清单和版本另核。
- 入口未接 009 时，复核空闲不读用户偏好后执行 [004 清单 C](../004-build-skeleton/tasks.md) 的四入口检查。已有 009 时运行[相应同入口隔离验证](../009-process-integration/tasks.md)，禁止改用正式入口访问现用管道、日志或配置。保留 `ui.MainWindow.OffscreenLifecycle` 原断言。检查 `dumpbin /dependents`、实际链接行和输出清单。四个 Release 程序按同语言、同工具、同前置逐项对比文件大小，QM 只计一份，列出静态图形和嵌入原件影响。工具、测试程序和 PDB 单列。确认无 Qt Quick、QML、Python、音频、额外插件或 GUI 后台依赖。
- 测试使用合成值、读写分离的独立目录、同版本部署和可控完成事件。禁止以 sleep 推断结果。实际异步只设失败上限，动画用受控进度，超时用注入时钟。每例先完成布局、事件分发，再采样、断言和清理。固定 100% 等效逻辑 DPI 作为首轮基准，记录有效 DPR、字体和渲染平台。观察告警只计数和固定分类，不打印原文或替换活动进程保护。测试后恢复语言和主题夹具管理的状态。
- A–E 各项新增可见内容各做中文、英文与 008 受控译本缺失回退。正文、可访问名称、焦点、控件边界、失败结果按本轮已交付内容检查。两个系统区域通过 008 夹具分别模拟。相同模式下明暗均取有效结果，控件初建、切换和新建各核一次。审阅源码使用英文、具名槽、无内嵌 QSS 或背景线程改控件。分别记录普通状态和拒绝状态，不在留存材料中暴露真实路径、用户数据或编辑内容。

### V1 · A 首屏和读取

GoogleTest 前缀 `ui.ShellAppearance.`，下表各名为应发现的独立检查。

| 名称 | 输入、观察与通过条件 |
| --- | --- |
| `ProductLocation` | 建两个临时根。用旧键在第一根 `MoteDeck/ui.ini` 依次写 0、1、2，再以 Qt INI 写三种值交叉检查。Widget 目录、工作目录和第二根各放相反值。读后逐项比对结果、原字节、时间和目录列表。空或相对根不回落。 |
| `ReadFallback` | 空或相对根 → NoRoot，打开零次。真实临时根下先缺产品目录 → MissingDirectory，建目录缺文件 → MissingFile，已写文件由测试独占打开再读 → Access。向同一错误映射函数另传 ERROR_ACCESS_DENIED、ERROR_SHARING_VIOLATION、ERROR_LOCK_VIOLATION → Access，其余非缺失错误 → Io。区分合成错误与实际独占。其他节或缺键 → MissingKey。BOM、LF/CRLF、超长非目标行不影响合法项。重复、空值、非整数、负数、越界、损坏节、NUL → Invalid。注入短读、读错误 → Io。所有回退按跟随处理且原件、目录列表未变。 |
| `BeforeFirstWindow` | V1 直接调用正式 `ShellStartup::start`。真实 008 译者、控制器和标准启动器，Present 注入临时根，观察语言完成、读取、样式、单次构造、装配、首次 show 和 paint 顺序及背景。捕获真实窗口事件，不在测试里建窗或主动 show。HiddenIdle 分支核根查询、读、show 均为 0，隐藏建窗一次。跟随及固定色取真实 paletteChanged 路径，初装样式失败保持默认且只显示一窗。 |
| `StopAndRetry` | 受控源挂起时 GUI 可调度，工作线程不同。开始前 stop、翻译未就绪、读取中 stop、装配中 stop、释放读任务、迟到结果分别验证。无迟到 completed、主题应用或显示，不留活动任务。独立启动器拒绝 → StartFailed 且源调用为零，标准启动器和抛错源 → Io，二者均按无值应用一次。再次 start 被拒，新会话可成功。 |
| `AssemblyFailure` | 在装配前让 Setup 拒绝结果、在装配中使必要依赖失效，分别核 Failed 阶段，零首次显示、无就绪成功、未交付对象已回收。D 起加设备页创建失败。检查正式 Widget、V1、F 实际链接同一 `shell_startup.cpp` 库对象（F 未交付时只查前两者），没有入口私有的第二段初始建窗逻辑。 |

### V2 · B 外框和图形

GoogleTest 前缀 `ui.ShellLayout.`。对照旧 `test_window_uses_a_frameless_native_client_shell`、`test_three_page_shell_fits_the_fixed_window_without_horizontal_overflow`、`test_sidebar_separator_uses_a_visible_structural_divider`、`test_remote_battery_gauge_is_passive_and_anchored_to_sidebar_bottom`。旧测试中其他机型或三页正文不作本项预期。

| 名称 | 输入、观察与通过条件 |
| --- | --- |
| `Geometry` | 成品窗口显示前后核元对象、flags、标题、实际和最小最大尺寸及 B 表中每个控件的整窗矩形。请求不同大小并加入超大最小尺寸的合成内容，确认主窗与边距不动、无额外状态栏。D 交付后另用真正页面槽复验。 |
| `BrandAndMarks` | 取无值、0、1、异常模式，各以明暗及往返观察标志、字标实际像素与两 ICO 的 9 档尺寸。比对原件预先核定的独立轮廓、色块、透明区和大、小窗口图标，验证经典反色、Milo 深色去底。悬停进入退出和单击次数正确，越界松开无请求。 |
| `ChromeControls` | 各语言核最小化、关闭、品牌和字标可访问名。比对 40 × 32 外框、16 图标、2 间隔、右 20 和 80 ms 过渡。按下和悬停各截图。D 之后增加锁定和嵌入状态。电量位、浮层无内容时不可见且不抢焦点。 |
| `FallbackAndStyle` | 对只收字节的内部 ICO 读取函数输入截短目录、越界偏移、错误尺寸和损坏 PNG，核对上个完整结果或默认回退。用 008 夹具验证 QSS 首次失败、切换失败和恢复。确认无外部资源查找。按 008 纯色取样方法比较两主题，透明色按实际底色合成，8 位通道允许舍入 1，文字比较字体度量和包围盒。 |
| `EffectiveTheme` | 从共享启动路径显示，008 真实控制器初装失败核 Qt 默认。恢复后用 `QMetaObject::invokeMethod` 触发真实应用的 `paletteChanged(QPalette)` 并核成功，模拟黑白往返、固定覆盖、恢复跟随。切换失败检查原标志不变，恢复受控样式源、重提同值后 UI 自动更新。检查真实可见标志的图形和颜色，调用者不手动刷新。C 后 V3 同步核 DWM。 |

### V3 · C 窗口操作

GoogleTest 前缀 `ui.ShellWindow.`。对照 [test_window_chrome_windows.py](../../apps/windows/motedeck/tests/test_window_chrome_windows.py)、旧 `test_default_window_close_hides_to_the_notification_area`、`test_explicit_quit_window_close_runs_the_full_exit_path` 和 `test_duplicate_launch_restore_runs_through_the_qt_window`。旧测试的 34/35/36 边框与标题色不直接验证 20/33、移动或命中规则。以下走实际决策，只替换 WindowSystemCalls。

| 名称 | 输入、观察与通过条件 |
| --- | --- |
| `HitAndDrag` | x=72、字标、777 和外部 71、778、818、819、820、860，以实际控件投递左右键、越界、松开及 Press → Release → DoubleClick → Release。合法双击只投递一次 WM_SYSCOMMAND、SC_MOVE 与 HTCAPTION 按位或、lParam=0。分别记录无捕获、本窗、他窗、释放失败、菜单不可用、投递失败和下次成功。只有本窗捕获释放一次，他窗不释放不移动。按钮按外松不触发。 |
| `NativeScope` | 直接向正式 WindowChrome 投递合成 HWND、MSG、带哨兵的结果值和 MINMAXINFO。当前窗口命中为 true、HTCLIENT，非零参数 NCCALCSIZE 为 true、0，DPR 1/1.5 时两项跟踪值分别为 880×660/1320×990，其他字段不变。核带低位标记的大小与最大化命令被拒，移动/关闭/最小化放行。其他句柄、无关类型、失效关联和空参数返回 false，结果与有效结构未被修改。换句柄后旧消息无效。 |
| `DecorationAndFallback` | 重跑 V2 EffectiveTheme，同一已显示窗口接真实主题，核首次 33=2、20=实际明暗，首败、切换失败、恢复、系统色和显式固定时的实际值与去重次数，换柄后重装，拒绝调用不循环。用 B 的损坏图标字节输入真实图标设置流程，复核最小化、恢复和关闭均可操作。 |
| `MinimizeRestore` | 有效点击后核最小化状态与检测停用通知。重叠的 hide 和状态事件不重复，恢复后同一窗口可用并请求刷新。真实隐藏、重显和已显示激活分别计数。D 后重测原页、原焦点和同一页实例。 |
| `CloseOwnership` | 原 004 测试不动。托管窗分别投递 Qt close 和标题点击，重复请求只交一个票据。延后确认、取消、拒绝、失败、错误票据、旧票据、失主和销毁后投递分别核对，只有本次肯定确认才真正关闭一次。未擅自调用退出或后台业务。 |
| `RetainedOwner` | 关闭未决时销毁所有者，核本地待关锁和许可清除，冻结原窗，不接受旧确认、不回落默认关闭。无交接或错代交接不销毁。给出本代明确处置后仅新窗接新意图，旧票据不能误关新窗。拒绝或取消但所有者仍活时，同窗新意图可成功。 |

### V4 · D 导航、焦点和页面

GoogleTest 前缀 `ui.ShellNavigation.`。旧版证据为 [test_qt_settings_app.py](../../apps/windows/motedeck/tests/test_qt_settings_app.py) 中 `test_navigation_switches_on_press_without_internal_check_state`、`test_navigation_has_only_device_buttons_and_voice`、`test_device_and_voice_guidance_use_the_shared_page_navigation`、`test_navigation_and_unsaved_exit_wait_for_cleanup_and_lock_during_save`。三项导航和两页内容分别计数。

| 名称 | 输入、观察与通过条件 |
| --- | --- |
| `PresentedStates` | 中文、英文和受控回退分别在跟随、浅、深下显示。逐项比对 D 的整窗矩形、同宽背景、20 图标、11/14 文字、间距、字重、色值和可访问名。观察正常、悬停、按下、选中、焦点、禁用，检查没有新增按键、默认按钮或可见页签。原 008 nav 文本样例仍通过。 |
| `PressAndReverse` | 分开投递左键按下、抬起、越界松开、右键及焦点空格按下、自动重复和抬起。按下后立即记录页、竖条目标和通知次数，松开不补发。重复当前页无通知。倒放方向时保持单一指示条。固定检查动画 0、半程、终点及中断重启，位置与透明度允许 1 像素或一个颜色通道舍入差，确认终点 76、136，图标路径完整、无连跨线，主题切换不反向提交页面。 |
| `SingleActivation` | 令按键工厂第一次失败。按住左键移出再移入数次、再松开，核仅一次申请、仍在设备页，无自动重试。第二次独立左按才成功。取消捕获、失焦、禁用、隐藏后重放移动和松开不触发。核 Space 自动重复、`QAccessibleActionInterface::pressAction()` 经 doAction、延时 released 和程序 click 各自的请求次数。检查两普通导航为 TabFocus，品牌/标题及祖先不含 ClickFocus。 |
| `MountAndRecover` | 计数工厂区分创建、附着、销毁和页内引导。首次两容器只有设备内容，设备页打开按键成功，往返使用原对象。按键首次返回空再成功，初页失败不显示，错误身份不挂载。超大内容不改变 B 几何。销毁后回调无效。未装工厂的骨架只保留两个空槽。 |
| `RetainedFactory` | 先令活工厂返回空，再次按下可成功。另在页面已挂载时销毁工厂，确认不重绑、已排队页内引导无效、旧页和选中不会投递新窗。模拟明确交接后新窗使用新页对象。复测 V2 尺寸、V3 最小化恢复原页与焦点。 |
| `FocusLoop` | 使用两个真实可聚焦子控件及隐藏、禁用、焦点代理控件。先后从两导航、页首及页尾投递 Tab、Shift+Tab、Backtab，检查正反序、焦点原因和细线。切换时禁用、销毁首尾，再用空页和只读页重放。核对非当前页、语音、浮层空位均无焦点。 |
| `VoiceAndRestore` | 枚举初页无值、0、1、2、负值及大值，搭配有效普通键、`mic` 和未知选中。核实际页、选择交付和建页次数。再尝试二次恢复。已在按键页时向语音发送鼠标、Tab、空格、快捷键、程序激活和请求 2，同时投递非法索引。核对页、选中、动画及焦点链不变，未创建第三页、弹窗或语音组件。E 后在 dirty、占用和等待中重测，草稿查询与停止无增量。 |
| `LocksAndTheme` | 分别置三种忙锁、组合锁、只读，再部分撤销和全部恢复。三种忙锁各核鼠标、键盘、页内请求和品牌请求均为零，标题操作仍有效。只读能在两页间切换，按键内容禁用，已有子控件禁用不被清除。主题往返和重复通知不改变值、焦点、页、禁用或草稿。 |

### V5 · E 切页检查和失败恢复

GoogleTest 前缀 `ui.ShellTransition.`。用普通按键编辑替身，不移植旧语音录入。对照原 `test_window_hide_waits_for_active_input_capture_to_stop`、`test_window_hide_failure_keeps_input_capture_for_retry`、`test_stop_key_detection_retains_each_owner_that_failed_to_stop` 和方案 E 的切页源码，区分原测试覆盖的隐藏场景与本项新增切页检查。

| 名称 | 输入、观察与通过条件 |
| --- | --- |
| `PreserveEditor` | 打开按键编辑替身，写入合成内容、选择和 dirty。空闲离页时依次观察 editorState、settle、hide、提交和一次 pageChanged，返回仅 restore 一次。对象、目标、选区、面板几何和原稿等值。原本关闭时不误打开。自动保存、保存、丢弃、移交、写盘与退出提示各零次。 |
| `EditSelection` | 用真实 QLineEdit 写合法合成字段，设正向和反向非空选区，使之获焦。分别核按下前、请求到达、等待、隐藏、错误提示及关闭、取消、鼠标返回、键盘返回再进入字段时的光标、选择锚点、焦点和页面身份。监测实际 editingFinished，等待和初次失败挂载前无提前失焦，成功或提示的正常移焦允许该信号，业务提交总为 0。字段已改或控件销毁不得重放旧选区。离屏事件之外还须 F 用实际 Windows 鼠标验焦点时序。 |
| `StopBeforeChange` | 先单验 Idle 即时提交、无票据、无计时、停止零次。再分别输入非模态的录入准备中、后台检测、已在停止、同步及异步成功。等待期原页、编辑和草稿均不变，只有一个意图且底层不重复停用。肯定完成且 Idle 后 settle、hide 和提交各一次。重复完成、同步重入和物理松开不重复。 |
| `ModalAndWaiting` | 对照旧录入层先放 modal，确认所有切页入口都不查询草稿、不请求停止、不关层。换成无模态占用，Waiting 期间尝试 Tab、快捷键、鼠标、品牌、语音、页内引导、无障碍和新弹层请求，焦点和意图不变，无额外弹层，必要释放可达。外部强制模态或 popup 插入、只读任一方向变化和窗口失活分别触发撤销，关闭模态后送旧成功/失败均不补切或重显。 |
| `FailureAndRetry` | 活端口分别拒绝、同步完成后返回拒绝、明确失败、停止后仍占用、暂态 Unknown、确认在截止前 1 ms 及恰到截止。受控时钟下期限前合格确认成功，其他有效失败保留原页，restoreWindow 及刷新请求一次、提示一次。迟到结果不再触发。关闭提示、端口恢复后新意图可成功，核旧票据不能确认新请求。 |
| `ErrorOverlay` | 比较中英文卡宽、标题、正文、确定、关闭、主题恢复和换行。Tab 不出层、遮罩点击不关闭，分别测试确定、回车、空格、Escape、关闭。每次恢复原可用焦点，原焦点已失效则回导航。系统关闭仍走原托管流程。合成异常和草稿内容不得进入文案、观察结果或输出。 |
| `InvalidatePending` | 等待中分别设置保存锁、退出锁、关闭再取消、最小化及隐藏。投递旧结果和计时器，核未补切、未因旧回调恢复或显示错误、未清稿。依赖仍存活时可在重新可操作后显式重试。 |
| `RetainedSession` | 等待期间销毁占用端口、换实体、原窗销毁各自单测。对仍在的失效窗口核冻结、清票据及定时器、无重显、保留原稿。给错误代次或未确定交接均留窗。仅正确处置后新建窗口，再投旧完成、旧锁和关闭回包，不改新窗。不要求失效端口重试。直接销毁时仅核回调断开无悬空访问。 |
| `NoSideEffects` | 复跑 V4 禁用和锁定用例。有效及拒绝路径记录受控状态和次数，验证切页不清空草稿，不触发真实系统输入、后台请求或语音动作。观察者缺席时结果相同。 |

### V6 · F 桌面宿主、依赖和操作

使用 F 的 V0 构建树。确认测试构建的常规目标、`ctest -N`、`bin/` 无桌面宿主，再按两种语言和两种配置单建。确认 `qwindows.dll`、`qwindowsd.dll` 来自相同前缀。若当前会话强制离屏，另开有交互桌面的 PowerShell 会话，保留本次 `$run` 与 Qt 前缀，避免修改用户环境。

~~~powershell
foreach ($lang in 'zh_CN','en') {
    foreach ($mode in 'Debug','Release') {
        $build = Join-Path $run $lang
        cmake --build $build --config $mode --target motedeck_shell_desktop --verbose
        if ($LASTEXITCODE -ne 0) { throw "$lang $mode 宿主构建失败" }
        $desktopExe = Join-Path $build "tests/$mode/motedeck_shell_desktop.exe"
        if (-not (Test-Path -LiteralPath $desktopExe)) { throw '未找到独立宿主' }
    }
}
$withoutTests = Join-Path $run 'without-tests'
$offOptions = @($options | Where-Object { $_ -ne '-DBUILD_TESTING=ON' })
cmake -B $withoutTests @offOptions -DBUILD_TESTING=OFF
if ($LASTEXITCODE -ne 0) { throw '关闭测试配置失败' }
cmake --build $withoutTests --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw '关闭测试构建失败' }
if (Get-ChildItem -LiteralPath $withoutTests -Recurse -Filter 'motedeck_shell_desktop*') {
    throw '关闭测试后仍有宿主目标或文件'
}
~~~

核对 OFF 的 VS 工程、实际链接和输出无测试目标或入口。核对宿主和 Widget 共用 A 的生产入口类及 008 资源，无正式业务工厂。每次只运行一个场景。用当前验证会话的进程启动信息单独设置临时根及平台，不修改用户或当前会话的环境。正常操作必须有可交互的桌面，需人工操作的可见窗口只来自此测试宿主。以下首个正常例用于中文 Release，按 1–4 完成操作后退出。其他组合按表替换映像、品牌、模式和场景。

~~~powershell
$desktopExe = (Resolve-Path -LiteralPath (Join-Path $run 'zh_CN/tests/Release/motedeck_shell_desktop.exe')).Path
$caseRoot = Join-Path (Resolve-Path -LiteralPath $run).Path ('desktop-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $caseRoot -ErrorAction Stop | Out-Null
function Invoke-ShellDesktopCase([string]$Image, [string]$Arguments, [string]$TempRoot,
                                 [string]$Platform, [int]$Expected) {
    $launch = New-Object System.Diagnostics.ProcessStartInfo
    $launch.FileName = $Image
    $launch.Arguments = $Arguments
    $launch.WorkingDirectory = $caseRoot
    $launch.UseShellExecute = $false
    $launch.EnvironmentVariables['TEMP'] = $TempRoot
    $launch.EnvironmentVariables['TMP'] = $TempRoot
    $launch.EnvironmentVariables['QT_QPA_PLATFORM'] = $Platform
    $child = [System.Diagnostics.Process]::Start($launch)
    try {
        $budget = if ($Expected -eq 0) { 300000 } else { 30000 }
        if (-not $child.WaitForExit($budget)) {
            if (-not $child.HasExited) { $child.Kill() }
            throw '隔离宿主未按时结束，本轮无效'
        }
        if ($child.ExitCode -ne $Expected) { throw "宿主退出码 $($child.ExitCode)，预期 $Expected" }
        if (Get-ChildItem -LiteralPath $caseRoot -Force -Directory -Filter 'shell-case-*') {
            throw '测试子目录未收回'
        }
    } finally {
        $child.Dispose()
    }
}
$normal = '--appearance=light --brand=milo --scenario=plain'
Invoke-ShellDesktopCase $desktopExe $normal $caseRoot windows 0


~~~

1. **基准。** 在独立的 Windows 测试账户或隔离虚拟机中准备 5f85d98 的旧版、单独产品目录和已核实的合成 `chromecast-remote` 设置。以[旧选择测试](../../apps/windows/motedeck/tests/test_remote_selection.py)中的合成实体 B 和 `CHROMECAST_PROFILE` 作为单实体登记和活动选择，只取未连接状态，不与现用遥控器配对。用户目录、设备、系统输入、驱动和实际服务必须隔离。可复用注明版本、状态、DPI、主题和操作记录的可信旧基准。重新取图时按[旧源码入口](../../apps/windows/motedeck/DEVELOPMENT.md)在该隔离环境使用原依赖，禁用自动连接、真实硬件和对外访问，核实实际档案与窗口状态。不得在现用账户启动默认旧配置，不能用其他机型仓库截图或原三页探针替代。旧版只需中文，英文按源词和相同几何核对。若前提不足保留待实测，不降为离屏通过。
2. **视觉。** 记录 Windows 版本、应用版本、显示器逻辑 DPI 与 DPR、所用字体、活动窗口色、主题模式及有效结果、品牌、页面和素材版本。Release 中英文各跑 system、light、dark，明暗各验 Milo 和经典。Debug 两语言至少各一次普通桌面流程。先比首帧，再比静止与悬停、选中、过渡终点、禁用。旧版与新窗都截取客户区，比较侧栏、标题区、分隔、内页边界、字标、按钮和窗口图标，另记系统装饰。只保留本窗的脱敏区域。排除旧语音可操作状态及尚未交付的页内内容，差异逐条记实际值、原因和责任项。固定矩形按逻辑坐标核对，DPR 取整允许 1 个物理像素。抗锯齿差异不能掩盖错位或缺笔画。
3. **窗口。** 每次成功例都实际最小化一次、从任务栏恢复一次，以宿主自检核任务栏恢复刷新与最终关闭前的停用通知，检查原页及焦点。先拖空标题区、字标、按钮及边界，双击、拖角、Win+Up，验证只有合法区域移动，窗口大小不变。每次只用一种方式关闭，至少单独跑一次标题关闭与一次 Alt+F4。记录退出码，0 还要求方案 F 的单次托管意图、确认、迟到结果检查和临时子目录回收全部通过。系统限制单列。
4. **切页。** plain 观察左按、移出再移入和松开，反复往返测试两导航、Tab、反向 Tab、空格及语音不可用。两语言分别跑 draft 和 deny-once。进入按键页，在真实字段输入合成 ASCII 内容，先用鼠标正向或反向选择其中一段，不点击其他控件，直接用真实鼠标按“设备”。draft 正常离开。deny-once 首次拒绝，Esc 关层，确认焦点、选区与光标未丢失，再次点击设备后等待成功。鼠标返回按键，核字段自动恢复且原非空选区与方向相同。两种方向分次验。按 3 关闭，核宿主自检通过。外观取独立进程合成值，不修改用户全局设置。
5. **隔离反例。** 在同一会话只使用上述测试程序和新建的隔离副本。`$badRoot` 是普通文件，不能在其下创建临时根。`$noCatalog` 只含副本程序，不复制中文 QM，不改 V0 构建树或 Qt 安装。Qt 平台用本次前缀。每个反例需匹配方案 F 的确切退出码，不得以崩溃、缺插件、超时、错误配置、或副本程序缺 DLL 代替。每个反例后恢复正常参数、目录、平台和已部署映像，重跑一次正常操作核 0。核对无窗口副作用、无真实根访问和无临时资源遗留。正常例核对正式四程序及 TS 未变化。

~~~powershell
$badRoot = Join-Path $caseRoot 'not-a-directory'
New-Item -ItemType File -Path $badRoot -ErrorAction Stop | Out-Null
$noCatalog = Join-Path $caseRoot 'no-catalog'
New-Item -ItemType Directory -Path $noCatalog -ErrorAction Stop | Out-Null
$copy = Join-Path $noCatalog 'motedeck_shell_desktop.exe'
Copy-Item -LiteralPath $desktopExe -Destination $copy -ErrorAction Stop
$invalid = @('--appearance=invalid --brand=milo --scenario=plain',
             '--appearance=light --scenario=plain',
             "$normal --brand=classic", "$normal -stylesheet unused.qss",
             "$normal -platform offscreen")
foreach ($badArgs in $invalid) {
    Invoke-ShellDesktopCase $desktopExe $badArgs $caseRoot windows 10
    Invoke-ShellDesktopCase $desktopExe $normal $caseRoot windows 0
}
Invoke-ShellDesktopCase $desktopExe $normal $badRoot windows 11
Invoke-ShellDesktopCase $desktopExe $normal $caseRoot windows 0
Invoke-ShellDesktopCase $desktopExe $normal $caseRoot offscreen 12
Invoke-ShellDesktopCase $desktopExe $normal $caseRoot windows 0
Invoke-ShellDesktopCase $copy $normal $caseRoot windows 13
Invoke-ShellDesktopCase $desktopExe $normal $caseRoot windows 0
~~~

14、15、16 分别标识资源/装配、交互自检、清理失败。出现任一均记录失败和阶段。若超时只结束本轮所持进程对象，记录未收回项，不以强制清理当作正常退出。目录检查仅限本轮独占根。

## 接口复核、后续与验收记录

### A01-I 实物复核表

| 提供方与需核对项 | 约定证据 | 实际版本、差异与处置 |
| --- | --- | --- |
| 008 A · `text.h`、TS、检查/更新目标、QM 单一部署 | A04 结论、工具与目标、实际路径、测试前缀 | 上游 A04 已在隔离副本通过，主仓同步和本项实物复核待执行 |
| 008 B · Widget 启动、译者、异步回收、观察者 | B04 结论、头文件、生产及测试入口、同一翻译会话的启动和停止责任 | 待实际交付 |
| 008 C · 参数、有效主题、动态属性、焦点、QSS、qrc、测试 | C04 结论、选择器和属性实际类型、应用与重复 polish 接口、资源别名、current() 有效值、Qt 默认回退及应用完成后的刷新时机 | 待实际交付 |
| 004、005、009 · 隐藏构造、日志保护与退出责任 | 记录当前入口和同版隔离方式。009 未合并时核对 004 经 008 调整后的入口 | 待实施前复核 |
| 007、010 · 业务状态与写入边界 | 核对本地投影无真实 JSON、Settings 或事务依赖，实际接线移交对应任务 | 待实施前复核 |

### 后续项

- [ ] I01 · AC-01 至 AC-06、AC-13、AC-14 · 依赖 A04、B04、C04 和 002 T04c 的启动、托盘、诊断方案。范围为 T04c 和相关提供方的独立规格。交首次显示、重开和资源结果的正式接线证据。以真实桌面验证后台可用与恢复两况、关闭两种策略和一次激活，复核 005 事件白名单及 Service 无 GUI 才关闭该交接。
- [ ] I02 · AC-03、AC-04、AC-07 至 AC-13 · 依赖 D04、E04 及 T04d/e/f。范围为设备与按键页、真实编辑、窗口生命周期和草稿交接。按 002 T11 核对选择设备、品牌弹窗、电量、只读提示、焦点、两页原位禁用 mic、14 个普通键、录入、隐藏重开和退出。模拟与桌面分别留证。遥控器连接与真实按键另在 T05c/T11 实测，未做标待实测。
- [ ] R01 · AC-01 至 AC-15 · 依赖对应第一阶段交付。范围为 001 T10、002 T13/T14 的同版隔离副本。集中加入跨屏及 125%、150%、200% 缩放、资源故障、系统装饰不可用、提前退出、迟到通知和重复建销。记录可复现命令、资源计数和差异，发现缺陷独立修复复审，复测故障用例及 V0–V6 相应正常流程后才关闭。
- [ ] I03 · AC-09、AC-13、AC-14 · 依赖 002 T12 的第三阶段新规格及 T04d/e/f 的真实页面。范围为语音导航、第三页、两处热点及混合草稿。启用后按 002 AC-25 复核，不在本阶段预接语音。各项完成以第三阶段单独证据为准。

### 首轮处置表

`review_011` 于 2026-12-27 对 00570d50a8fc 工作树的设计版 1 独立审查。`spec.md`、`plan.md`、`tasks.md` 的 SHA-256 前 12 位依次为 `6759BEFB21A5`、`A7F0782B2C39`、`5471C17CCCCC`。A01 至 F01 均为 `CHANGES_REQUIRED`。本轮 `t04b_design` 仅修订三份文档，交接附设计版 2 摘要。下列处置均待独立复审，尚未实施或验证。

| 意见及对应验收 | 复现条件与版本 2 的处置 | 复审及后续验证 |
| --- | --- | --- |
| R1 · AC-01、AC-02、AC-14、AC-15 | 建窗留入口会令宿主自组装，源抛异常也不能模拟启动失败。统一生产 ShellStartup 负责首次建窗，区分 launcher 和 source，并按 Windows 打开错误码区分根、目录、文件和权限。 | A01、F01 复审，V1 入口、失败与回收，V6 链接 |
| R2 · AC-03 至 AC-05、AC-13 | 仅看模式请求或同步观察资源事件会在系统换色、失败后重试时误用色。B 的共享 QSS 属性通知与完成后复核只读最终主题，C 装饰同源，D 补锁。 | B01、C01、D01 复审，V2 EffectiveTheme、V3 DecorationAndFallback、V4 LocksAndTheme |
| R3 · AC-05、AC-06 | 若替换整个 WindowChrome 就未测真实消息决策。保留决策，只替换系统调用，显式消费双击。 | C01 复审，V3 HitAndDrag、NativeScope |
| R4 · AC-07、AC-08、AC-10 至 AC-12 | 首次挂载失败后按住移出再入会重复 pressed。ClickFocus 可能抢先触发失焦。按物理轮次消费许可，祖先不抢焦点，编辑端在失焦前保护原选区。 | B01、D01、E01、F01 复审，V4 SingleActivation、V5 EditSelection、V6 实际鼠标 |
| R5 · AC-06、AC-08、AC-10 至 AC-12 | 一次性绑定被销毁后无法靠原端口重试。明确同窗暂时失败和永久失效、原稿冻结、清票据与新窗交接。 | C01、D01、E01 复审，V3 RetainedOwner、V4 RetainedFactory、V5 RetainedSession |
| R6 · AC-09 至 AC-12 | 原即时路径没有停止票据，等待时外部模态及失活可能导致补切。分开核准，提交前共同复核，保留有效失败的刷新和提示。 | E01 复审，V5 StopBeforeChange、ModalAndWaiting、FailureAndRetry、InvalidatePending |
| R7 · AC-14、AC-15 | Qt 会提前消费额外参数，原宿主无法验证坏根、退出次数及清理。先验原始参数，使用子进程环境、受控退出码及宿主内自检。 | F01 复审，V6 正常桌面和各单一反例 |

### 逐轮记录

| 范围 | 设计者、日期、版本 | 独立方案审查 | 实施清单 | 独立代码审查 | 独立验证 |
| --- | --- | --- | --- | --- | --- |
| A 只读外观 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| B 外壳 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| C 原生操作 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| D 导航和页面 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| E 切页保护 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| F 桌面验证目标 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| A 只读外观 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 待 A01-I | 未开始 | 未开始 |
| B 外壳 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 未开始 | 未开始 | 未开始 |
| C 原生操作 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 未开始 | 未开始 | 未开始 |
| D 导航和页面 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 未开始 | 未开始 | 未开始 |
| E 切页保护 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 未开始 | 未开始 | 未开始 |
| F 桌面验证目标 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 未开始 | 未开始 | 未开始 |

### 逐条验收

执行时在下表写入本轮命令、测试名或操作序号、通过数、实际观察、证据相对路径和未通过原因。版本变化另起行，保留原轮次。V0 每项执行，V6 真实桌面单列。后续业务联调和第二、三阶段不替代本项验收。

| AC | 对应任务及检查 | 离屏、构建及模拟实际结果 | 真实桌面或后续实测 |
| --- | --- | --- | --- |
| AC-01 | A04 V1 ProductLocation、BeforeFirstWindow | 待验证 | F04 V6 待实测 |
| AC-02 | A04 V1 ReadFallback、StopAndRetry、AssemblyFailure | 待验证 | T04c 真实组装待接入 |
| AC-03 | B04 V2 Geometry，D04 V4 MountAndRecover | 待验证 | F04 V6 待实测 |
| AC-04 | B04 V2 BrandAndMarks、ChromeControls、FallbackAndStyle、EffectiveTheme，C04 V3 DecorationAndFallback，D04 V4 LocksAndTheme，D04 V4 LocksAndTheme | 待验证 | F04 V6 待实测 |
| AC-05 | C04 V3 HitAndDrag、NativeScope、DecorationAndFallback | 待验证 | F04 V6 待实测 |
| AC-06 | C04 V3 MinimizeRestore、CloseOwnership、RetainedOwner、原 004 用例 | 待验证 | F04 待实测，T04c/f 决策另验 |
| AC-07 | D04 V4 PresentedStates、PressAndReverse、SingleActivation | 待验证 | F04 V6 待实测 |
| AC-08 | D04 V4 MountAndRecover、FocusLoop、RetainedFactory | 待验证 | F04 V6 待实测 |
| AC-09 | D04 V4 VoiceAndRestore，E04 V5 NoSideEffects | 待验证 | F04 待实测，热点归 T04d/e |
| AC-10 | D04 V4 LocksAndTheme，E04 V5 PreserveEditor、EditSelection | 待验证 | F04 V6 待实测 |
| AC-11 | E04 V5 StopBeforeChange、ModalAndWaiting、PreserveEditor | 待验证 | F04 合成场景待实测 |
| AC-12 | E04 V5 FailureAndRetry、ErrorOverlay、InvalidatePending、RetainedSession | 待验证 | F04 合成场景待实测 |
| AC-13 | A04–E04 V0 及 V1–V5 各语言、样式、隐私断言 | 待验证 | F04 V6 待实测 |
| AC-14 | A04–F04 V0 和 F04 V6 的开关及清单 | 待验证 | 发布包另验 |
| AC-15 | F04 V6 的构建、隔离反例和操作 1–5 | 待验证 | 真实 Windows 桌面待实测，遥控器不在本项 |
