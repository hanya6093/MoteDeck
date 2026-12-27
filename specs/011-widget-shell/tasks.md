# 011 · 窗口外壳任务与验收记录

[需求](spec.md) · [设计](plan.md) · [002 T04b](../002-client-architecture/tasks.md)。设计版 3 已通过 A01 独立复审及 A01-I 前置交付复核。A02 实施自查已通过，A03 独立代码审查、A04 独立验证和 F04 桌面对照待执行。AC 均指 011，A–F 分别验收。

## 版本与交接

- 设计工作树 `feature/client-architecture`，v0.4.9 对照 `5f85d98`。设计版 1、2 原基准 `00570d50a8fcac3d2e4b5eef072a47ad39030772`，008 输入取 `.build/work-008a`，007 参考 `.build/work-007/specs/007-config-compatibility/`，两者工作树基准 `e2f511f`。下表保留原 [008 资源](../008-ui-resources/tasks.md) 设计来源。
- 版 3 以主仓 `cdeb765d68f3d0b263cb619fc6122c5227ced6ff` 及 [008 C 主仓接线自查](../008-ui-resources/tasks.md) 的 23 项候选为设计输入。按 `spec / plan / tasks` 顺序记录读取时 SHA-256 前 12 位，008 为 `E3FB7AE97A88 / F04CBFBB5A75 / 6435CC9F4939`，009 为 `7AD309369574 / 609395105010 / F28FDB60157D`。保留 [009 X](../009-process-integration/tasks.md#009-x-主工作区正式集成回归) 和原查询入口。上游独立结论仍由各自清单给出，A01-I 另核同版交付和回归。仅追加记录不改变技术基准，接口或行为变化须先修订并独立复审受影响项。
- 本轮仅改 `specs/011-widget-shell/spec.md`（A、AC-01/02）、`plan.md`（准入、装配、收尾、F 调用及构建归属）、`tasks.md`（任务、验证与独审记录），交接附三份 SHA-256。基准输入及其它工作区改动不列为本项交付。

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

复审沿用各项 01 编号，包含[首轮处置表](#首轮处置表)和[版 2 的 A01 独审](#版-2-的-a01-独审)所涉调用方、测试和文档。每项只按本轮受审版本和结论放行。B 至 E 的 02 同时更新 A 的共享装配入口以接入本阶段已有能力，不能把首次显示挪到测试程序。各项 03 核对同一生产对象和启动顺序，各项 04 复跑 V1 和 009 VX。

### A · 首屏外观

- [x] A01 · AC-01、AC-02、AC-13、AC-14 · 依赖本版三稿及上述 008、009 输入。独审方案 0、A、F 调用和共同约束，按 V0、V1 与 009 VX 推演两条复现、旧 AppConfigLocation、同步返回值、翻译准入、窗口及异步任务归属。交逐项版本化意见，两个问题均关闭且 A01 `PASS` 才进入 A01-I。[版 3 复审结果](#版-3-的-a01-独审)
- [x] A01-I · AC-01 至 AC-15 · 依赖 A01 `PASS`、008 A04/B04/C04 和 009 X04 同版独立通过及主仓集成回归。对照下表核实头文件、三表、CMake 目标、资源测试、共用 Widget、查询工厂与清理接点，交实物版本、差异及受影响范围。涉及公共接口即暂停上报，无未决差异且必要复审已通过才允许 A02。[实物复核结果](#a01-i-实物复核表)
- [x] A02 · AC-01、AC-02、AC-13、AC-14 · 依赖 A01-I 完成。修改 `src/ui/shell/` 的 `appearance_source.*`、`appearance_read_task.*`、`shell_startup.*`，`src/platform/windows/ui/` 的文件读取与线程终止检查，`src/app/widget_main.cpp` 的初始化和消费者释放，以及本项 CMake 接线。交只读与错误映射、同步隐藏、异步显示、`tests/ui/standalone_widget_session.*` 和 V1 用例。按 V1 与 009 VX 自查单次准入、同一装配、延迟执行拒绝、提前停止收回及重启。无业务读写、生产开关、008/009 公共改动或重复启停才交审。[实施与自查记录](#a02-实施与自查)
- [ ] A03 · AC-01、AC-02、AC-13、AC-14 · 依赖 A02 清单。独审上述代码、目标和测试，追踪 009 从开始准备到释放的唯一会话及 `makeWidgetQuery`、隐藏同步返回和失败分支。逐项复核 V1 与 VX 的证据边界、只读路径、两类 future 的最终持有者、早停与重启。交逐项意见，所有问题关闭且同版 `PASS` 后交验证。
- [ ] A04 · AC-01、AC-02、AC-13、AC-14 · 依赖 A03 `PASS`。隔离执行 V0、V1 和 009 VX。分列正式共用对象核对、隔离进程、离屏宿主的四组合命令、计数、时序及未验证项。准入前零主题与建窗、同步隐藏、回收顺序和可重启均有证据，专项与全量通过且 TS 未变才交 B。真实桌面仍待 F04。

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
- [ ] F02 · AC-14、AC-15，复用 AC-01、AC-02 · 依赖 F01、E04。仅改 `tests/CMakeLists.txt` 和 `tests/ui/shell_desktop/`，复用 A 的独立宿主和首次显示。交显式测试目标、原始参数检查、受控退出码、真实鼠标选择检查及两类任务收回后临时目录清理。按 V6 核同一静态库、部署、失败拒绝、无真实配置及常规 CTest 不启动宿主后交审。
- [ ] F03 · AC-14、AC-15，复核 AC-01、AC-02 · 依赖 F02。独立核对 F02 清单与 V6 命令，检查 A 的唯一会话、首次显示、停用与回收顺序、有效和错误退出、目标隔离、场景可复现性和截图范围。确认无业务接线、无回退真实根，`PASS` 后才交验证。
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
        $groups = @($filter,'^ui[.]ShellAppearance[.]','^process[.]EntryResources[.]',
                    '^process[.]','^ui[.]','^resources[.]','^core[.]','^buttons[.]')
        foreach ($pattern in ($groups | Select-Object -Unique)) {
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
- 保留 `ui.MainWindow.OffscreenLifecycle` 原断言。四入口只用 [009 同入口隔离验证](../009-process-integration/tasks.md) 的映像及数据，复跑已交付查询路径，禁止改用正式入口访问现用管道、日志或配置。检查 `dumpbin /dependents`、实际链接行和输出清单。四个 Release 程序按同语言、同工具、同前置逐项对比文件大小，QM 只计一份，列出静态图形和嵌入原件影响。工具、测试程序和 PDB 单列。确认无 Qt Quick、QML、Python、音频、额外插件或 GUI 后台依赖。
- 测试使用合成值、读写分离的独立目录、同版本部署和可控完成事件。禁止以 sleep 推断结果。实际异步只设失败上限，动画用受控进度，超时用注入时钟。每例先完成布局、事件分发，再采样、断言和清理。固定 100% 等效逻辑 DPI 作为首轮基准，记录有效 DPR、字体和渲染平台。观察告警只计数和固定分类，不打印原文或替换活动进程保护。测试后恢复语言和主题夹具管理的状态。
- A–E 各项新增可见内容各做中文、英文与 008 受控译本缺失回退。正文、可访问名称、焦点、控件边界、失败结果按本轮已交付内容检查。两个系统区域通过 008 夹具分别模拟。相同模式下明暗均取有效结果，控件初建、切换和新建各核一次。审阅源码使用英文、具名槽、无内嵌 QSS 或背景线程改控件。分别记录普通状态和拒绝状态，不在留存材料中暴露真实路径、用户数据或编辑内容。

### V1 · A 首屏和读取

GoogleTest 前缀 `ui.ShellAppearance.`，下表各名为应发现的独立检查。

| 名称 | 输入、观察与通过条件 |
| --- | --- |
| `ProductLocation` | 建两个临时根。用旧键在第一根 `MoteDeck/ui.ini` 依次写 0、1、2，再以 Qt INI 写三种值交叉检查。Widget 目录、工作目录和第二根各放相反值。读后逐项比对结果、原字节、时间和目录列表。空或相对根不回落。 |
| `ReadFallback` | 空或相对根 → NoRoot，打开零次。真实临时根下先缺产品目录 → MissingDirectory，建目录缺文件 → MissingFile，已写文件由测试独占打开再读 → Access。向同一错误映射函数另传 ERROR_ACCESS_DENIED、ERROR_SHARING_VIOLATION、ERROR_LOCK_VIOLATION → Access，其余非缺失错误 → Io。区分合成错误与实际独占。其他节或缺键 → MissingKey。BOM、LF/CRLF、超长非目标行不影响合法项。重复、空值、非整数、负数、越界、损坏节、NUL → Invalid。注入短读、读错误 → Io。所有回退按跟随处理且原件、目录列表未变。 |
| `AdmissionAndStop` | 用独立宿主、真实 008 会话和具名计数槽。各验启动前停、翻译未就绪时停、资源就绪后尚未收回时停。中文另在真实取值后使 promise 交付失败，释放 promise、扣住回收确认直到观察到真实 `ready` 和一次独立 GUI 回执，再放行失败。每种均核启动器进入、样式源读取、008 样式 Begin、构窗、显示与完成均为 0。停止不重复，已受理任务各收回一次，销毁后无迟到动作。正常交付的读异常仍能按英文回退。英文构建核零译本任务及停用。 |
| `HiddenSynchronous` | 经独立宿主准入后，调用 `start(HiddenIdle)` 返回的同一栈内、再分发事件前检查 HiddenReady、实窗、实际隐藏、880 × 660 和无边框、默认主题结果、NotRequested。初始主题应用与装配各一次，根查询、外观任务、show 和异步 completed 均零次。再次开始拒绝，继续调度无补建。两次停止只销毁一次，先窗和主题后卸载。 |
| `BeforeFirstWindow` | 独立宿主传 Present 和临时根。实际 008 译者、控制器和标准启动器，依次观察准入、读取、回收、样式、单次构造、装配和首次 show。核可见后报告完成，另核三种模式及首次 paint 的背景。捕获实际窗口事件，不另建窗或主动 show。跟随及固定色取真实 paletteChanged 路径，初装样式失败保持默认且只显示一窗。 |
| `LaunchFallback` | 分别模拟接收线程未创建、launcher 抛出、空 future、`std::launch::deferred`，均为 StartFailed，核源和延迟函数零调用、零 get、无在途任务。标准 launcher 配抛错源、异步任务取值异常均归 Io，接收线程 get 各一次。上述每例应用跟随模式一次、仅一窗。 |
| `StopAndRetry` | 在真实异步源挂起时停止两次，同对象再 start 被拒。销毁启动器，宿主保留任务。GUI 回执先于工作放行。记录接收、读取、取值和销毁线程及次数。工作挂起中不得开启新轮次。放行后只在后台取值、释放最后一份真实 future 和源，各一次。收回前后分别送旧通知，均无迟到主题、窗口、completed。另验装配中重入停止，已完成步骤不重复，后继步骤零次。 |
| `DrainBeforeRestart` | 分别在翻译、外观读取在途时触发正常停止和外部提前返回，主循环或后续顶层收尾调度均能先送 GUI 回执，再放行被扣工作。英文跳过仅中文有的读译本分支。核代理可终结、任务实际收回、注销及旧会话析构各一次、临时根无句柄，才完成本轮。在同一 QApplication 用新会话重新启动成功，旧代通知不生效。 |
| `AssemblyFailure` | 两意图分别让 Setup 拒绝结果、让必要依赖在装配中失效。隐藏当场 Failed、无借用窗口，显示分支恰一次失败通知。均零首次显示、无就绪成功、未交付对象已回收。D 起加设备页创建失败。核正式 Widget、V1、F 实际链接同一 `shell_startup.cpp` 库对象（F 未交付时只查前两者）。 |

**同轮 009 VX 交叉验证。** 按 [009 VX](../009-process-integration/tasks.md#vx--x04-的共用入口验证) 复核以下三个 `process.EntryResources.` 用例。V1 观察独立宿主的实际主题、构造和回收，VX 观察正式共用对象的角色准入和窗口。VX 没有样式计数，不能单凭零窗口推断零主题。A03 和 A04 还要核源文件、目标及链接，确认角色路径仅从 `WidgetResources::initialize` 进入首次主题和建窗、无 `ready` 旁路，正式与隔离映像的 `motedeck_entry_widget` 一致。任一证据缺失不得判通过。

| 用例 | 正式共用对象的隔离映像必须保留的观察 |
| --- | --- |
| `SharedStartup` | 桥后仅一会话。中文分别扣住就绪转送或回收，单条件时零准入。英文零读零槽。齐备后 RoleInitializing、隐藏实窗、RoleInitialized 和 ContextAccepted 依次各一次。先毁窗，再卸载译者、释放角色和拆桥。空闲正常退出，查询回归另核工厂保留。 |
| `EarlyStop` | 核受理未启动、读取中、安装重入、转送后仍待回收及主循环提前返回。RoleInitializing、窗口、就绪和上下文均为零。已受理工作收回一次，译者有效停用和析构各一次。启动 NotApplicable、清理 Succeeded、退出 0。 |
| `LoaderOutcomes` | 中文真实 get 抛出但成功交付时只初始化一次。FailedReadyFirst 先转送，再见宿主等待检查，放行后收取失败，严禁初始化。失败回收先到及先停后失败同验零准入、零窗和无迟到动作。分别核启动 Failed 或先停时 NotApplicable、清理 Failed、实际退出 1。英文零任务单记。 |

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

核对 OFF 的 VS 工程、实际链接和输出无测试目标或入口。核对宿主和 Widget 共用 A 的 UI 库和 008 资源，宿主与 V1 共用 A 的独立会话代码，无正式业务工厂。每次只运行一个场景。用当前验证会话的进程启动信息单独设置临时根及平台，不修改用户或当前会话的环境。正常操作必须有可交互的桌面，需人工操作的可见窗口只来自此测试宿主。以下首个正常例用于中文 Release，按 1–4 完成操作后退出。其他组合按表替换映像、品牌、模式和场景。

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

宿主自检按 A 的顺序核启动、停用及会话销毁各一次，成功例中中文译本任务和外观任务分别收回一次，英文仅有外观任务。缺必需译本应在准入前退出 13，外观任务、主题和窗口均为零。14、15、16 分别标识资源/装配、交互自检、清理失败。出现任一均记录失败和阶段。若超时只结束本轮所持进程对象，记录未收回项，不以强制清理当作正常退出。目录检查仅限本轮独占根。

## 接口复核、后续与验收记录

### A01-I 实物复核表

2026-12-27，`a01_i` 对 `feature/client-architecture` 的 `cdeb765d68f3d0b263cb619fc6122c5227ced6ff` 加 008 C 主仓交付执行复核，结论 `PASS`。002 T04a 已完成，008 A04、B04、C04 和 009 X04 已独立通过并有主仓回归。C03 交审清单 `0A9EA2C5A1B7`，C04 验前与验后清单均为 `0D417B2C64C6`。实际改动路径与 23 项清单一致。当前 20 份生产、构建及测试文件和 008 `spec.md`、`plan.md` 全部匹配验收摘要。009 三稿实测为 `7AD309369574 / 609395105010 / F28FDB60157D`，与 A01 输入一致。[C03 交审清单](../../.build/c02-main-selfcheck/identity-final.tsv) · [C04 验前](../../.build/c04-main-independent/before.sha256) · [C04 验后](../../.build/c04-main-independent/after.sha256)

008 `tasks.md` 从 `6435CC9F4939` 变为 `08FCFDAD393F`。在内存撤回 C02 自查结语的待验状态更新和新增 C03、C04 结果两节后，精确重现 C04 验前摘要，确认差异只涉及验收记录。002 `tasks.md` 的 T04a 同步登记通过。当前合版复用 C04 的中英文 Debug、Release 四组各 147/147，含 17 条译文校验、32 格离屏主题实测、009 A 8/8、VX 3/3、现有查询 7/7 和 005 B3 5/5。本轮核对摘要、源码、目标及已验产物记录。[002 T04a](../002-client-architecture/tasks.md#t04--界面生命周期与草稿) · [C04 主仓独立验收](../008-ui-resources/tasks.md#c04-主工作区独立验收) · [四组合回归](../../.build/c04-main-independent/regressions.tsv)

| 提供方与需核对项 | 约定证据 | 实际版本、差异与处置 |
| --- | --- | --- |
| 008 A · `text.h`、TS、检查/更新目标、QM 单一部署 | A04 结论、工具与目标、实际路径、测试前缀 | `src/app/resources/text.h` 为 `95CE75D047B8`，按需取英文固定上下文。唯一生产译稿 `translations/motedeck_zh_CN.ts` 为 `BF7E66B80000`，UTC 修改时间 `2026-12-26T22:41:07.7357243Z`，与 C04 TS 保护记录匹配。`cmake/Translations.cmake` 为 `A750193D98E5`，同 Qt 5.13.2 前缀使用 lupdate、lrelease、lconvert。显式 `motedeck_update_translations` 维护译稿，`motedeck_check_translations` 只读校验，单一 `motedeck_qm` 生成应用 QM。`motedeck_stage_translations` 在中文 `bin/$<CONFIG>/translations` 及 `tests/$<CONFIG>/translations` 共享部署 `motedeck_zh_CN.qm` 和 `qt_zh_CN.qm`，隔离 `process` 和 `process-guard` 从同配置测试目录复制，英文无两份运行译本。测试前缀 `resources.Catalog.` 和 `ui.`。A04 主仓四组 95/95，当前 C04 每组显式校验 17 条。A02 沿用目标、路径和测试前缀。[A04 主仓回归](../008-ui-resources/tasks.md#a04--主工作区正式集成回归) · [C04 部署](../../.build/c04-main-independent/deployment.tsv) |
| 008 B · Widget 启动、译者、异步回收、观察者 | B04 结论、头文件、生产及测试入口、同一翻译会话的启动和停止责任 | `src/app/resources/` 的 `translation_session.h` 为 `E211FFB362BD`、`catalog_loader.h` 为 `7B3C7B76CFF0`、`resource_notice.h` 为 `DFC0DFAE180E`。`motedeck_translations` 提供独占 source、loader、registry 的 `TranslationSession`，`start()` 接收一次，无参 `ready()`，按值 `outcome()`，幂等 `stop()`。会话生命周期覆盖使用译文的窗口。`ResourceObserver::report(ResourceNotice) noexcept` 接收固定类别、结果和可选错误，观察者由宿主持有。生产目前使用空观察者，V1 可使用受控记录器，真实资源日志归 I01。`motedeck_resources_tests` 和离屏 `motedeck_ui_tests` 现有 `resources.TranslationSession.` 与 `ui.TranslationSession.`。V1 宿主可经现有 loader 接口持有并回收后台任务，译者只收代理 future。正式启停由 009 管理。B04 隔离各 16/16、主仓 B-only 各 126/126，当前 C04 V2 各 9/9、K/P 各 5/5。接口与 A/F 调用匹配。[B04 隔离](../008-ui-resources/tasks.md#b04-独立验证记录) · [B 主仓回归](../008-ui-resources/tasks.md#008-b-主工作区独立回归) |
| 008 C · 参数、有效主题、动态属性、焦点、QSS、qrc、测试 | C04 结论、选择器和属性实际类型、应用与重复 polish 接口、资源别名、current() 有效值、Qt 默认回退及应用完成后的刷新时机 | `widget_arguments.h` 为 `677E7C9872A0`，在 `QApplication` 构造前滤除单、双横线及等号形式的 `stylesheet` 参数，独立存储保留到应用析构后。`theme_controller.h` 为 `FBF05FB354C4`，`applyMode(std::optional<int>)`、`current() const` 返回值类型 `ThemeResult`，`requestedMode` 为规范化整数，`effective` 为 `Theme::QtDefault / Light / Dark`。首次失败为 `KeptDefault`，已有主题失败为 `KeptPrevious`。`mdRole` 为字符串用途（QSS 匹配 `QPushButton[mdRole="nav"]`、`chip` 等），`mdCurrent` 和 `mdKeyboardFocus` 为布尔值（QSS 匹配 `"true"`）。控制器监听这三个动态属性，活跃主题内对受影响控件执行内部 `unpolish → polish → update`。按钮和下拉的键盘焦点由控制器标记，普通按钮用外环，导航、选项和下拉用自身选择器。`SelectionComboBox` 的 `chevronColor` 为 `QColor`。实际 `current().effective` 在 `setStyleSheet()` 内部 polish 前已更新，故 B 的同步须在完整应用返回后读值，原生应用调色板通知或 `StyleChange` 走合并排队，显式应用返回后可直接读。现有 API 足以支持 A、B、D，`mdShellTone` 等外壳属性随 B 交付。`common/light/dark.qss` 摘要依次 `995822CD68BF / 6CF6A61EAC29 / 60B2351EA079`，三个 `:/styles/<同名文件>` 由 `motedeck_styles.qrc`（`7B2D7797E4FC`）及 `Q_INIT_RESOURCE(motedeck_styles)` 提供，`motedeck_ui` 静态库开启 AUTOMOC/AUTORCC，使用固定前缀 rcc。`ui.Theme.*` 同版各 11/11。[008 主题接口](../008-ui-resources/plan.md#c1-资源和应用接口) · [C04 样式接线](../../.build/c04-main-independent/style-audit.txt) |
| 004、005、009 · 隐藏构造、日志保护与退出责任 | X04 与主仓回归、同版隔离方式、同步初始化及查询工厂、译本单槽和消费者释放次序 | `main_window.h/.cpp` 为 `BA1257CE6D11 / E800B199A67E`，默认构造 `Q_OBJECT` 无边框 880 × 660 窗，原 `ui.MainWindow.OffscreenLifecycle` 仍发现。`widget_main.cpp` 为 `DA68E391B3F2`，正式、常规隔离及保护观察映像链接同一 `motedeck_entry_widget`，隔离映像换用显式测试工厂。`runEntry` 的 `QtMessageGuard` 包住应用对象，桥确认后 `TranslationRoleResources::beginPreparation` 启动唯一译者。`EntryHost`（`FDB4973C7D70`）在就绪及已受理槽成功回收两个条件满足后才同步调用 `initialize()`。现有实现先 `applyMode(std::nullopt)` 再同步建隐藏窗，返回 `RoleInitialization{true, window, state, makeWidgetQuery}`，`widget_query.cpp` 为 `5D68FB37D631`。A02 的 `HiddenIdle` 复用这一入口和工厂。`Idle` 的空闲退出、`Attach` 的运行时查询及交付失败退出码由宿主处理。`TranslationRoleResources::release` 先 `releaseConsumers`（窗、主题），再取消、销毁译者及观察者，随后入口拆桥关日志。`StartupSlot` 仅用于正式译本接收，隔离 V1 的外观任务独立。X04 隔离各 115/115、X 主仓各 129/129，归档清单分别为 `5B5934C1EC12`、`9536637C4F12`。当前 C04 复核四组合的共用对象和 VX，另验既有查询。VX 只证明角色准入和实窗，A02–A04 仍须通过 V1 取样主题读取与外观任务。[X04](../009-process-integration/tasks.md#x04-独立隔离验收) · [X 主仓回归](../009-process-integration/tasks.md#009-x-主工作区正式集成回归) · [C04 进程逐项结果](../../.build/c04-main-independent/process-coverage.md) |
| 007、010 · 业务状态与写入边界 | 核对本地投影无真实 JSON、Settings 或事务依赖，实际接线移交对应任务 | 当前 `motedeck_ui` 的目标和源码只接 Qt Widgets、内嵌样式及受控观察者值类型。原 Settings 短状态查询在 Widget 入口的 `makeWidgetQuery`，与 UI 装配分开。A 的正式路径继续同步隐藏和缺省主题，独立宿主验证临时根的旧 `MoteDeck/ui.ini` 只读输入。011 使用本地视图投影，真实品牌、退出偏好、配置 JSON、Settings 写入和事务装配按 007、010 及 T04c–T04f 界面任务交接。边界已按现有目标及方案核对，真实接线待所属任务验收。[007 配置边界](../007-config-compatibility/spec.md#范围和交接) · [010 事务规格](../010-config-transactions/spec.md) |

实物与获批版 3 的 A01 接点一致，交接时无未决公共接口或行为差异。上述运行证据来自上游验收。011 的 V1 和改动后的 VX 按 A02–A04 逐轮记录，桌面对照与实机按所属任务验收。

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

### 版 2 的 A01 独审

2026-12-27，`ui_gate_audit` 对 `23046ec34e0c7c62db74c84a740c149a33413ddb` 的 A01 给出 `CHANGES_REQUIRED`。受审 `spec / plan / tasks` SHA-256 前 12 位为 `CE52EF7A08B3 / F63E6F14BAAF / D6C9F2F998ED`。原 008 输入与 `bad7b89` 的 `08E3985841AF / 896FF04EA586 / 36CF8C001AD4` 匹配。以下是 `a01_shell_design` 的版 3 文档修订，均待独立复审。B01–F01 不据此放行。

| 意见与范围 | 版 2 复现条件 | 版 3 处置及验收去向 |
| --- | --- | --- |
| A-R1 · AC-01、AC-02、AC-13、AC-14 | 版 2 方案第 36–47 行要求启动器连接并启动未启动译者。009 已独占会话，第二次启动被拒。只跟随 ready 会越过交付失败，排队建隐藏窗则同步 initialize 返回时还没有实窗。 | 唯一准入点保留在 009。隐藏在同一调用栈内完成，返回实际状态及查询工厂，按原顺序释放。A01 复审，A02–A04 以 V1 AdmissionAndStop、HiddenSynchronous、AssemblyFailure 和 009 VX 三项核验。 |
| A-R2 · AC-01、AC-02、AC-14，F 调用涉及 AC-15 | 版 2 方案第 39、45、47 行和清单第 143 行未定义外观接收者。译本槽无法二次受理。源挂起时直接销毁最后的 async future 会阻塞 GUI，延迟任务轮询不会就绪。 | 外观独立接收并在后台收回，延迟任务作为未启动。V1/F 共用独立宿主，收尾完成后再开新轮。A01 复审，A02–A04 以 V1 LaunchFallback、StopAndRetry、DrainBeforeRestart 覆盖，F01–F04 按 V6 另验。 |

### 版 3 的 A01 独审

2026-12-27，`a01_audit3` 独立复审 `PASS`。受审 `spec / plan / tasks` SHA-256 前 12 位为 `BD0043D5EB2F / DC6A5360ED17 / BBE3E8724678`，`a01_i` 在登记前逐份实测匹配。审查范围为方案 0、A、F 的 A 调用及共同约束，含旧 `AppConfigLocation` 的映射和 V0、V1、009 VX 的验证路径。

| 复审项 | 经独立复审关闭的设计问题 |
| --- | --- |
| R1 | 正式和独立宿主复用同一生产装配，区分 launcher 启动失败与 source 读取失败。旧外观文件按产品根和 Windows 打开错误分类，V1 有隔离复现。 |
| A-R1 | 009 是正式 Widget 唯一译者所有者。资源就绪和成功回收同时满足才准入。隐藏窗在 `initialize()` 的同一调用栈中装配并交回实窗和原查询工厂。停止保留原消费者与译者清理次序。 |
| A-R2 | 外观任务由独立接收者在后台获取和释放，`deferred` 拒绝执行。V1 和 F 共用独立会话宿主，宿主持整轮准入与收尾，确认后台完成、旧会话在应用线程销毁后才串行开新轮。V1 和 009 VX 分别验证外观、主题、任务以及正式共用对象的准入与实窗。 |

此结论覆盖 A01 及其调用约定。B01–F01 依各自任务复审。

### A02 实施与自查

2026-12-27，`a01_i` 在 `feature/client-architecture` 的 `cdeb765d68f3d0b263cb619fc6122c5227ced6ff` 加 008 C 主仓交付上实施 A02。开工前将已有 27 项未提交文件逐份保存并回读校验，快照 SHA-256 为 `BCD86F5B39A6CE3BD3FD299A3EF9EC94210E6FE0B3DD10D6C7F6CF9A0E9E6450`。A02 包含 3 项原文件的独立增量和 13 项新文件，清单 SHA-256 为 `2915177B47D6CF1731F1DBDFB4DF2136F0DD7BC8B04001E87517C91ABE11E695`。[前置快照](../../.build/t04b-a02-selfcheck/baseline.zip) · [逐文件前后摘要](../../.build/t04b-a02-selfcheck/a02-source.tsv)

| 交付文件，相对 C++ 客户端根 | 实现与接线 |
| --- | --- |
| `src/ui/shell/appearance_source.*`、`src/platform/windows/ui/appearance_file.*` | 以 Windows 本地配置根拼接 `MoteDeck/ui.ini`。只读打开并在同一普通文件句柄上读完，区分打开错误、EOF 和读取故障。流式解析固定节、键及 0/1/2，全程保留无值回退原因。 |
| `src/ui/shell/appearance_read_task.*`、`src/platform/windows/ui/appearance_thread.*` | 由独立接收线程启动、获取和释放真实 future。应用线程按 Win32 零时检查回收确认。未受理和 deferred 使用 StartFailed，真实异步异常使用 Io。 |
| `src/ui/shell/shell_startup.*`、`src/app/widget_main.cpp`、`src/CMakeLists.txt` | 主题和建窗经 `motedeck_ui` 的同一装配对象。正式及隔离 Widget 由原 009 准入同步交付隐藏窗及查询工厂。正式隐藏路径跳过外观读取，消费者先于译者释放。独立宿主通过 Present 观察实际首次显示。 |
| `tests/ui/standalone_widget_session.*`、`tests/ui/shell_appearance_tests.cpp`、`tests/CMakeLists.txt` | 离屏宿主使用实际 008 译者和单轮准入，后台收回原译本任务，应用线程仅收代理。V1 通过具名槽观察窗口、主题和工作回收，原离屏入口、译本部署及 CTest 前缀继续使用。 |

| AC | 实施自查的对应断言 |
| --- | --- |
| AC-01 | `ProductLocation` 对合成旧版与 Qt INI 交叉读回，核对 `Widget`、当前目录和另一根的诱饵，读前后比较文件、目录和修改时间。`HiddenSynchronous` 在返回同一栈检查无边框 880 × 660 隐藏实窗、缺省主题和零外观任务。`BeforeFirstWindow` 核双语各模式的首个 Paint 调色板色和实际渲染，样本为 100 逻辑 DPI、DPR 1。`SharedStartup` 核对正式共用对象的准入和同步隐藏。 |
| AC-02 | `ReadFallback` 检查拒绝打开、缺失、非法文本、短读和 IO。`AdmissionAndStop` 在真实 ready 先于失败回收时确认零装配。`LaunchFallback` 检查线程创建、抛出、空和 deferred future，以及已受理读任务的异常。`StopAndRetry` 从 GUI 回执、后台线程与重复通知观察停止及回收。`DrainBeforeRestart` 分别按正常和外部提前退出用同一 QApplication 开新会话。`AssemblyFailure` 检查拒绝和装配中依赖消失。`EarlyStop`、`LoaderOutcomes` 保留 009 的真实回收和失败退出断言。 |
| AC-13 | `BeforeFirstWindow` 验证实际浅深、跟随、固定和首次 Qt 默认回退。`AdmissionAndStop` 验证译本正常交付读取异常时以英文回退。新读取链只交付外观模式与稳定状态，资源观察使用现有受控种类。 |
| AC-14 | V0 运行 V1、VX、查询 7 项、005 B3 5 项、资源、进程、界面与各其他分组及全量发现检查，并核正式程序和隔离程序实际链接。Widget、两类隔离映像复用 `motedeck_entry_widget`，V1 与三者共用含 `shell_startup.obj` 的 `motedeck_ui`。 |

已核对中英文双配置 48 个正式及隔离映像的直接导入均与 C04 一致。四个正式 Release PDB 均非空。以下按同工具链的 C04 产物比较正式程序。[链接核对](../../.build/t04b-a02-selfcheck/linkage.tsv) · [二进制与依赖](../../.build/t04b-a02-selfcheck/binaries.tsv) · [译本部署](../../.build/t04b-a02-selfcheck/deployment.tsv)

| 语言 | Widget C04 → A02 字节 | 增量 | Service / Receiver / Watchdog A02 字节 |
| --- | ---: | ---: | ---: |
| `zh_CN` | 509,440 → 518,656 | +9,216 | 462,848 / 265,728 / 374,784 |
| `en` | 502,272 → 510,976 | +8,704 | 455,680 / 265,728 / 374,784 |

三后台程序各为零字节增量。中文两份 QM 共 118,418 字节，与 C04 的原件摘要匹配。英文产物无运行译本。测试程序和符号单列。

首轮 VX 自查缺少 C04 的离屏字体目录等进程环境，C04 原隔离映像亦出现额外 QtWarning。恢复同一离屏和临时目录环境后，原映像两个定向项通过。英文 Release 初次分组另有 `diagnostics.ProcessLogs.DetailAndClose` 的 1,000 ms `flush()` 返回 Timeout，诊断目标的链接行无 A02 对象。原失败日志和 XML 已保存。在串行窗口以同一隔离环境单独对照复跑该用例，C04 原映像和 A02 映像分别 5/5。此次重验未复现超时，原因未确定。[首轮 VX](../../.build/t04b-a02-selfcheck/zh-debug-vx-missing-fontdir.log) · [C04 环境对照](../../.build/t04b-a02-selfcheck/base-vx-restored-c04-env.log) · [诊断超时日志](../../.build/t04b-a02-selfcheck/en-release-diagnostics-first.log) · [诊断超时 XML](../../.build/t04b-a02-selfcheck/en-release-diagnostics-first.xml) · [C04 定向重验](../../.build/t04b-a02-selfcheck/en-release-detail-c04-repeat.log) · [A02 定向重验](../../.build/t04b-a02-selfcheck/en-release-detail-a02-repeat.log)

最终按同一清单串行复验，A02 实施自查结论为 `PASS`。用 CMake/CTest 3.24.2、VS 2022 x64 v143、MSVC 19.44.35214.0、SDK 10.0.26100.0、Qt 5.13.2 MSVC x64 和固定 GoogleTest 1.14.0 归档。中文用缺省选项，英文显式 `-DMOTEDECK_DEFAULT_LANGUAGE=en`，分建 `.build/t04b-a02-selfcheck/zh` 与 `en`。以 `verify.ps1 -Language en -ProbeInitialTimeout`、`verify.ps1 -Language zh` 顺序执行 V0 的全量构建、显式翻译校验及 CTest 发现、专项、分组和全量测试，CTest 使用 `--no-tests=error --output-on-failure` 并保留 JUnit XML。四种组合各发现并通过 156/156，原 C04 的 147 个测试名全部保留，新增九项 `ui.ShellAppearance.`。每组合 V1 9/9、VX 3/3、现有查询 7/7、005 B3 5/5、诊断组 22/22。无失败、超时或跳过。各组显式核验 17 条译文，TS 的 SHA-256 和 UTC 修改时间验证一致。[命令脚本](../../.build/t04b-a02-selfcheck/verify.ps1) · [四组合汇总](../../.build/t04b-a02-selfcheck/regressions.tsv) · [中文 Release V1](../../.build/t04b-a02-selfcheck/proof-zh/Release/V1.xml) · [英文 Release 全量](../../.build/t04b-a02-selfcheck/proof-en/Release/all.xml)

本轮只运行离屏和隔离测试，外观数据使用临时目录和合成输入。A03 独立代码审查、A04 独立验证、F04 桌面对照以及所属任务的实机验收均待执行。

### 逐轮记录

| 范围 | 设计者、日期、版本 | 独立方案审查 | 实施清单 | 独立代码审查 | 独立验证 |
| --- | --- | --- | --- | --- | --- |
| A 只读外观 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| B 外壳 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| C 原生操作 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| D 导航和页面 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| E 切页保护 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| F 桌面验证目标 | `t04b_design`，2026-12-27，设计版 1 | `review_011`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| A 只读外观 | `t04b_design`，2026-12-27，设计版 2 | `ui_gate_audit`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 |
| B 外壳 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 未开始 | 未开始 | 未开始 |
| C 原生操作 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 未开始 | 未开始 | 未开始 |
| D 导航和页面 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 未开始 | 未开始 | 未开始 |
| E 切页保护 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 未开始 | 未开始 | 未开始 |
| F 桌面验证目标 | `t04b_design`，2026-12-27，设计版 2 | 待复审 | 未开始 | 未开始 | 未开始 |
| A 只读外观及调用约定 | `a01_shell_design`，2026-12-27，设计版 3 | `a01_audit3`，2026-12-27，`PASS` | `a01_i`，2026-12-27，A01-I `PASS`，A02 实施自查 `PASS`，清单 `2915177B47D6` | 待 A03 | 待 A04 |

### 逐条验收

执行时在下表写入本轮命令、测试名或操作序号、通过数、实际观察、证据相对路径和未通过原因。版本变化另起行，保留原轮次。V0 每项执行，V6 真实桌面单列。后续业务联调和第二、三阶段不替代本项验收。

| AC | 对应任务及检查 | 离屏、构建及模拟实际结果 | 真实桌面或后续实测 |
| --- | --- | --- | --- |
| AC-01 | A04 V1 ProductLocation、HiddenSynchronous、BeforeFirstWindow，009 VX SharedStartup | 待验证 | F04 V6 待实测 |
| AC-02 | A04 V1 ReadFallback、AdmissionAndStop、LaunchFallback、StopAndRetry、DrainBeforeRestart、AssemblyFailure，009 VX EarlyStop、LoaderOutcomes | 待验证 | F04 V6 待实测，T04c 真实组装待接入 |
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
