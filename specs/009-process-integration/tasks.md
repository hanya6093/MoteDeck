# 009 · 四进程接入任务与验收记录

依据[规格](spec.md)、[方案](plan.md)和 [002 第一阶段 T02c](../002-client-architecture/tasks.md)。本页 T 和 AC 均为 009 局部编号，外部任务另标规格号。首审 R1–R6 已在二审独立复核通过。三审 A、B、C 均获独立 `PASS`。T02R 的 A 已通过，B、C 修订 R7 后均已独立复审通过。A 的 T04 第三轮及 T05 独立验收均为 `PASS`。X01 的双方修订版均已独立复审通过，共用入口仍由 X02–X04 交付。

## 交付规则与前置

遵循 [002 独立审查流程](../002-client-architecture/plan.md)。主代理只负责调度和管理。每个独立范围由五位不同代理负责，原始设计和独立方案审查分别由两位 `gpt-6.3-astra xhigh` 完成，实施、全新独立代码审查、独立验证分别由三位 `gpt-6.2-sol xhigh` 完成。均用默认速度，禁用 1.5 倍速。当前方案 `PASS` 后才可实施，当前代码 `PASS` 后才可交给另一位未参与本项设计、实施或审查的 Sol 独立验证。不得自批。

A、B、C 的设计可同时送审，分别记录结论。每项的 CMake 变更和测试随本项一起验收，保留可单独构建、验证和提交的版本。每次先核对直接依赖和已审接口，代码与三份方案文档分开提交。不得为一次验收预置下游未交付的接口、源文件或测试。任何独立新增功能、模块、构建变更和修复都先按 `spec.md` → `plan.md` → `tasks.md` 补齐范围、AC 和用例，再走同一独立流程。修复先留最小复现，变更从最早受影响环节重审。

- [x] T01 · AC-01 至 AC-10 · 前置为本目录三份文档及 [001](../001-client-conventions/plan.md)、[002](../002-client-architecture/plan.md)、[004](../004-build-skeleton/plan.md)、[005](../005-process-logging/plan.md)、[006](../006-local-ipc/plan.md) 契约可查。仅在本清单记录独立方案审查。对每个单元覆盖其所属 AC，按 A、B、C 分别核对目标、旧行为、接口、异常、权限、依赖、任务和验证步骤。各范围有版本、证据及独立结论才交接，未通过项回到设计。本次按下方联动版清单核对 005 T01b、T01c 及 006 T06a1 的接口，不以对方运行验收作为方案审查前置。
- [x] T02 · AC-01 至 AC-10 · 前置为 T01 对 A 的 `PASS` 和 [005 T08](../005-process-logging/tasks.md)、[006 T07](../006-local-ipc/tasks.md) **第一阶段独立验证均已通过**。本清单记录前置版本与实际头文件、目标、测试工厂对照。该勾选只表示已完成设计侧核对，修订后须经下项独立审查。核对 005 的 `QtMessageGuard` 安装、撤销与编译期固定计数能力，Debug 共享 CRT、空接收端、桥单次绑定与解绑、恢复前任及在途排空、同生产者提交顺序和调试输出捕获接口。核对 005 配对入口和 `RequestRef` 五字段、006 v2 的 `ValidatedRequest` 四字段及 16 字节精确回显、全零降级和错误回显处理。核对 006 已知实例、登记与撤销串行顺序、每个请求的唯一终态、原始预留与 `releaseUnregistered` 限制、控制就绪与 `OpeningCancelled` 的原子裁决、已就绪失效、通知排空及真实映像检查。特别逐端核对本地就绪先于业务、请求诊断先于对应回复，包含先收到回复再处理写完成。确认 004 共用文件上的在先改动已保留。每项附真实提供方版本、接口和顺序证据。缺少保证则先同步提供方与本目录的规格、方案和任务，复审并验证后方可实施，不以约定代替实际支持。无需等待 005 下游 T09、006 第二阶段、002 T03b 或 T11。

- [x] T02R · AC-01 至 AC-10 · 依赖 T02 与修订后的三文档。由独立 Astra 按本页 T02 实物记录，在清单分别记录 A、B、C 的接口、顺序、改动范围、失败和测试设计复审。A 核对 005 实际保护、测试 OBJECT、008 A 共存及构建。B 核对 005、006 事件和真实工厂，C 复核撤销等待、许可失效与资源归还。各自当前版本获 `PASS` 才能交付实施。A、B、C 的独立复审不等待 X01。

## 第一阶段 · 三个可独立验收的范围

各行依次写明 AC、直接前置、修改范围、交付、验证方法和完成条件。路径相对 `apps/windows/motedeck-cpp/`。实施者进行范围内自查，不能替代独立验证。M、A、B、C、D 的步骤见下文。

### A · 入口及日志

- [x] T03 · AC-01、AC-02、AC-10 · 依赖 T02R 对 A 的 `PASS`。主仓按 007、008 A、009 A 顺序接线，接手先核对前两项实际合入目标。修改方案第 1 节四个入口、`src/app/process/`、必要的 `src/platform/windows/process/`、两处源目标 CMake、`tests/CMakeLists.txt` 与 `tests/process/`。交付共享入口对象、正式工厂、进程期保护、Qt 桥单次绑定、退出及恢复次序、常规隔离程序、保护观察构建和逐角色捕获。按 M、A1–A3 和方案第 5、6 节自查，四角色无上下文可分别退出，正式目标不含夹具，不覆盖 007、008 A 的共享 CMake 内容，不提前移入 008 B。提交待审清单和测试范围。
- [x] T04 · AC-01、AC-02、AC-10 · 依赖 T03。全新 Sol 仅在本清单记录代码独立审查。对照 M、A、D1 核对构建、工厂隔离、窗口、线程、日志、超时和提前退出分支，检查进程期保护、CRT 约束、主线程与管理线程的销毁边界，复核观察符号隔离、原有资源和工程约定。第三轮 `PASS`，见[独立记录](#t04-第三轮独立代码审查)。
- [x] T05 · AC-01、AC-02、AC-10 · 依赖 T04 的 `PASS`。另一位 Sol 在独立新目录执行 M、A 与上游回归，双配置均通过，A 获 `PASS`。见[独立验收](#t05-a-独立验收)。

### B · 查询通道和诊断关联

- [ ] T06 · AC-03、AC-04、AC-05、AC-09、AC-10 · 依赖 T05 通过及 T02R 对 B 的 `PASS`。修改 `src/app/`、`src/watchdog/`、`src/platform/windows/process/` 和第 1 节相应目标、`tests/process/`。交付三个端点对、已知实例适配、请求回调、状态来源、查询失效、v2 四字段至五字段映射、无编号降级、顺序核对及 B 用例。按 M、B1–B6 自查，实例、就绪、消息方向、完成次数和纯查询详细模式下的零计数可核对，不依赖接收角色。列明增量和受审版本。
- [ ] T07 · AC-03、AC-04、AC-05、AC-09、AC-10 · 依赖 T06。全新 Sol 仅在本清单记录独立审查。按第 2、3、5、6 节及 B、D2 核对系统证据、拒绝、事件先后、编号取值边界、重连残段、隔离和资源所有权。核实无断开总帧数到详细计数的转换，B6 的详细开关有阳性证据。当前 B 代码 `PASS` 才移交。
- [ ] T08 · AC-03、AC-04、AC-05、AC-09、AC-10 · 依赖 T07 的 `PASS`。另一位 Sol 记录独立目录 M、A、B 的双配置结果、真实三通道与隐私证据，含 B6 各角色的明细核对。前项回归通过且所有本项断言满足才验收 B，五通道保留给 C。

### C · 登记、帧、停收和销毁

- [ ] T09 · AC-04 至 AC-10 · 依赖 T08 通过及 T02R 对 C 的 `PASS`。修改 `src/app/`、`src/receiver/`、`src/watchdog/`、第 1 节相应目标和 `tests/process/`。交付三份独立绑定、两条接收通道、进度与消费端口、首次预留释放、登记中停止和握手裁决、绑定到撤销期间的完整关联和降级、清理及撤销的独立结果与回收、五通道夹具与 C 用例。按 M、C1–C4 自查先后关系、五帧、原计数、停收和销毁，交付消费点的详细统计及开关切换用例，禁止引入硬件或测试命令到生产。列出全部受审增量。
- [ ] T10 · AC-04 至 AC-10 · 依赖 T09。全新 Sol 仅在本清单记录独立审查。按第 2–6 节和 C、D2–D4 核对真实身份链、登记和控制顺序、时效、清理未确认、异步关闭、新号复核与八组日志的原值。按 C4 和 D3 核对最终消费与增量一一对应、角色归属、开关边界及拒收不计。核对 A、B 未回退。当前 C 代码 `PASS` 才移交。
- [ ] T11 · AC-01 至 AC-10 · 依赖 T10 的 `PASS`。另一位 Sol 记录独立目录 M、A–C 的双配置结果及证据，分列真实入口对象、隔离映像、Windows 管道、模拟业务和未测范围。C3 默认关闭及 C4 两轮分别核对每个角色的帧数总和与心跳数总和。全部必需证据通过才验收 C 并回填 002 T02c 的第一阶段记录、005 T09 及 006 下游中本项实际覆盖的部分。不勾选后续功能或整个 002 AC。

## X · 两份实现共用 Widget 和 Service 入口

X01–X04 为 [008](../008-ui-resources/tasks.md) 和 009 同一组任务，双方记录同一候选、独立意见和运行证据。以下 AC 为 009 编号。原 008 B 可在独立副本验收，共用入口合入主仓必须通过本单元。双方的设计审查均不要求对方先完成 X01。009 T06–T11 不以 X 为前置。X 和 009 B、C 有交叉时排队修改相同文件，后到者按实际上游重审受影响部分、回归已交付项。

- [x] X01 · AC-01、AC-02、AC-10、AC-11 · 前置为 008、009 的共用入口规格、公开接口及方案可查。两边各由独立 Astra 核对方案第 7 节、008 B 与 X、源码和下方 VX，对照 X-R1 至 X-R3 核对启动条件、交付失败、接入点、两种收尾路径和测试依赖，分别在所属清单记版本与意见。两边对同一组接口均有 `PASS` 才交 X02。
- [x] X02 · AC-01、AC-02、AC-10、AC-11 · 依赖双方 X01 通过、008 B04 与 009 T05 验收。在独立候选中保留 008 B 的受审源与测试，按第 7 节合并 `src/app/widget_main.cpp`、`src/app/service_main.cpp`、`src/CMakeLists.txt` 和 `tests/CMakeLists.txt`，在 `src/app/process/` 与 `tests/process/` 交付一次准备、异步准入、读取移交与回收、取消、专用工厂、隔离部署及 VX。按 M、A、VX 与已交付项自查。逐个列出复用文件与适配增量，确保没有第二套入口、等待环或提前启用的样式和实际资源日志。
- [x] X03 · AC-01、AC-02、AC-10、AC-11 · 依赖 X02。全新 Sol 独立审查同一份候选的代码、目标及 VX，复核 X-R1 至 X-R3，覆盖两种异常、两类准入通知、停止与回收、标准译本、索引和对象销毁顺序。只在两清单记录独立意见和受审版本。当前代码 `PASS` 才交 X04。
- [x] X04 · AC-01、AC-02、AC-10、AC-11 · 依赖 X03 的 `PASS`。另一位 Sol 在独立新目录执行中英文各 Debug、Release 的 M、A、VX、008 已交付的 V0–V2 及 V2-R、已交付的 B/C 和全量回归。核对三组 VX 的逐项证据及未覆盖部分。分别在两清单登记同一版本的真实程序、替身和未测项。全部通过才允许本次共用入口独立合入，原方案、已验收库、适配代码及验收记录分开提交。

## 第二阶段 · 集中边界、修复和回归

共同前置为本清单 T11 通过和 [002 T11](../002-client-architecture/tasks.md) 第一阶段联调完成。每个扩展用例、独立修复和构建调整按上文流程另列实施、独立审查、验证和版本。本阶段各项向 002 提供证据，不依赖 002 同阶段对应任务先通过。

- [ ] T12 · AC-01 至 AC-10 · 依赖共同前置。扩展 `tests/process/` 的 D1、D2 和相应测试目标，向 002 T13、001 T11 提供失败启动、保护恢复、诊断降级、编号缺失与错误回显、身份和消息异常证据。逐例核对拒绝、零泄漏、排空、无误授权，复测 M、A、B，涉及登记和控制的 D2 另复测 C。
- [ ] T13 · AC-04 至 AC-09 · 依赖共同前置。扩展 `tests/process/` 的 D3、D4 和相应测试目标，向 002 T13、T15–T17 提供失效、停收、失联、超时和回收证据。逐例检查代次、一次清理及未确认状态，复测 M、C。真实按键与恢复由上层另验。
- [ ] T14 · AC-01 至 AC-10 · 依赖 T12、T13 通过。仅在清单汇总同一受审版本的 M、A–D 和修复回归证据。若已合入 X，另核对 X04 和受影响接口的 VX 回归。无遗漏才关闭原 T02c 范围，向 002 T18 提供结果。未实测的业务、桌面及硬件项目继续在所属任务跟踪。

## 验证方法

### M · 每个版本的构建、发现、隔离与依赖

1. 对照当前范围的代码审查清单逐文件核对 HEAD、相对路径和 SHA-256，包含新增文件和本轮使用的前置版本。共享文件上有其他改动时先划分范围，再按实际整合版本复核。验证前后各核对一次。按 [004 验证 A](../004-build-skeleton/tasks.md) 从仓库根目录执行环境与配置命令，把 `t01-` 目录前缀换为 `t02c-a-`、`t02c-b-`、`t02c-c-` 或第二阶段的 `t02c-d-`，每轮独立目录。沿用同一 `QT5_ROOT`、可选归档、VS 2022 x64 v143 和 `BUILD_TESTING=ON`，在同一 PowerShell 会话继续。记录编译器、SDK、CMake、Qt、GoogleTest 版本和前置基线。

```powershell
$programs = 'MoteDeckWidget', 'MoteDeckService', 'MoteDeckReceiver', 'MoteDeckWatchdog'
foreach ($mode in 'Debug', 'Release') {
    cmake --build $build --config $mode --parallel --verbose
    if ($LASTEXITCODE -ne 0) { throw "$mode 构建失败" }
    ctest --test-dir $build -C $mode -N -R '^process[.]'
    if ($LASTEXITCODE -ne 0) { throw "$mode 发现失败" }
    ctest --test-dir $build -C $mode -R '^process[.]' --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode 入口测试失败" }
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode 全量回归失败" }
    foreach ($name in $programs) {
        foreach ($artifact in "bin/$mode/$name.exe", "tests/$mode/process/$name.exe", "tests/$mode/process-guard/$name.exe") {
            $file = Get-Item -LiteralPath (Join-Path $build $artifact) -ErrorAction Stop
            if ($file.Length -le 0) { throw "$name 产物为空" }
            "$artifact $($file.Length)"
        }
        if ($mode -eq 'Release') {
            $pdb = Get-Item -LiteralPath (Join-Path $build "symbols/$mode/$name.pdb") -ErrorAction Stop
            if ($pdb.Length -le 0) { throw "$name 无链接符号" }
        }
    }
}
```

2. 按当前和已交付范围逐名核实下方用例，记录发现数、运行数、退出码、超时、跳过及失败。未发现必需项、无断言、跳过或超时均不通过。对照当前整合基线检查 004、005、006、007、008 已交付的用例逐项保留，不把不同基线的数量相加。按 008 A 当前部署规则核对正式和测试输出，X 再核对两处子目录。原资源或界面验收另记。
3. 用生成项目和详细编译、链接命令核对正式与隔离程序分别使用同一入口对象，不同工厂，测试源未进入正式库。另核对保护观察构建共用入口，仅有一份 005 保护与桥的同源实现。正式及常规隔离映像均无观察符号。核对 Release 优化、四份 PDB、运行库和依赖方向。在 VS 开发环境用 `dumpbin /dependents <exe>` 逐个核对四程序的实际导入。再用 `dumpbin /imports` 对照四个角色各映像与 `Qt5Cored.dll` 的共用动态调试 CRT，核对 Release 无调试 CRT。记录每个正式程序大小、前一已验同条件值、差值和原因。比较 005、006 的引用大小、固定队列与 009 暂存值的对齐和开销。A 以已合入 005、006、007 和 008 A 的同条件程序为基线。X 以接入前最近已验证的 009 版本为基线。基线不可比时单列原因、待补证据，不假设增量为零。测试和符号不计入包体，关闭测试和干净发布机由 002 T13、001 T08 实测。
4. 检查英文源码、具名回调、失败和清理分支。确认无新依赖、权限提升、其他机型、真实用户路径覆盖、正式入口测试参数、语音通道或服务等待。只执行第 6 节的隔离映像，不照搬 004 启动脚本去写用户日志。核对 `git status --short --branch`、`git branch -vv`、`git diff --check` 与新增文件清单。

### A · 入口与退出

| 计划用例 | 输入与验收结果 |
| --- | --- |
| A1 · `EntryLifecycle.IdleRoles` | 依次启动四个同入口隔离映像，各走一次无外部上下文的正常事件循环。各自确认一次 `QtMessageGuard::installed()` 后才建应用。核对主线程先持有保护，管理线程建立写者、绑定唯一桥，桥确认后才初始化。各自一个应用、一个角色、一次启动、一次就绪、一次停止、适用的清理及一次最后退出记录，退出码 0。无开管、业务写入、硬件、输入或语音调用。离屏核对 Widget 建窗时平台、隐藏、880 × 660 和无边框。其余三个无 Widgets。用正式同源 `motedeck_common` 验证常规映像，按 `StartResult` 与 `FlushResult` 核对开始和关闭。退出后桥已解绑、日志完整、文件可独占重开，应用结束后 `restore()` 成功。 |
| A2 · `EntryLifecycle.CallbackOrder`、`ProcessPrivacy.QtBoundary` | 启动后在工作线程投递末条受控通知，主线程收到回收通知后才结束。分别检查通知完成、窗口销毁、末条退出、桥解绑、写者退出、应用销毁和恢复入口原处理器的顺序。四角色先用正式 005 的常规隔离映像核对活动桥内的合成警告只留下固定脱敏事件。另用第 6 节保护观察构建，对四角色各在桥前、桥内、桥后单独发一次受控警告，包含合成身份、令牌、路径、文本和按键标记。从 `motedeck_diagnostics_guard_observer` 的 `silentQtMessageCount()` 取得三段差值 1、0、1，活动期有固定脱敏事件，最初前任保护期计数为 0，最终指针恢复正确。无递归、额外输出或原文转发。Debug 验证两种 CRT 注册成对收回，另附同版 005 B3 两种配置的致命路径证据。 |

A3 · `ProcessPrivacy.CaptureEvidence` 对四个角色分别验证方案第 6 节捕获。每个子进程 stdout、stderr 分开检查，系统句柄和 C 运行库路径各有一个成功探针，每流两条、四个角色合计 16 条。保护观察构建另跑四角色，独立核对同样的 16 条。逐流核实归属、精确字节、探针数、无额外输出和 EOF。独立的合规样本确认各角色内存调试接收器可观察。无实际降级时只记录降级未触发。B、C 复用此捕获，包括 Watchdog 启动的 Service 和 Service 启动的 Receiver。

### B · 三条通道与隐私

| 计划用例 | 输入与验收结果 |
| --- | --- |
| B1 · `ProcessChannels.BackgroundQueries` | 三角色按方案第 6 节启动。验证 Management、ServiceHealth、Settings 共 3 对 6 个端点均以实际进程身份完成本端握手。Widget 发一次 `QueryService` 和一次 `GetStatus`，依次收到 `true`、`false`。在受理到回复之间以同步信号要求 Widget 处理一个主线程事件，确认事件已处理后才释放应答，避免用耗时推断界面活性。两次请求各完成一次，6 个端点各最终关闭一次。无 Receiver、接收授权或重启。 |
| B2 · `ProcessPrivacy.RequestPairs` | 同 B1，逐行独立解析 005 记录和每段序号。两个候选组分别有请求、答复各两端四条，共 8 条带关联组的记录。每条都有 `channel, initiator, requestId, span, traceId`。同组四行的 `traceId` 与线上非全零扩展原序逐字节相符，恰为 32 个小写十六进制字符。两组独立取值，均由 005 判确认。分别核对各组两端相同本地段内的 `seq(request) < seq(reply)`，禁止事后重排或只数行。仅成功连接诊断分配一次本地编号，核对 `ChannelTag` 按名映射。核对两端请求都经原 005 `LogReader::faultReport` 分析。ServiceHealth 无业务请求时不得编造关联行。对已脱敏结果在隔离副本分别构造缺一条、重复、跨运行同号多段、同一编号指向不同键、缺号及零号。均不能确认，不改源日志。 |
| B3 · `ProcessPrivacy.RejectedFrame` | 单独一轮只验证 005 T09 要求的拒绝帧隐私。包装测试 Service 的真实 Settings 传输，在已核验握手后的第一条 `Status` 答复中先独立核对 v2 的 40 字节基础头、偏移 40–55 的原扩展和 `payloadSize`。仅在偏移 56 起的完整 JSON 中定位唯一的 9 字节 `receiving` 字段名并替换为等长合成标记。全部 56 字节头、长度、方向、序号和其余正文不变。若未识别预期原帧则本例失败。Widget 必须有无关联组的 `ipc.reject`、零状态更新。对应的 `GetStatus` 仅一次 `Unknown`，不得形成完整配对。断开与未确认按失败分支分别留证，不能以进程结束推断拒绝。全程不开放产品发包接口。系统性非法消息矩阵留 D2。 |

B4 的两个用例单独运行，不计入 B2、C3 的请求基数。

- `ProcessChannels.ConfirmedAbsent` 只启动隔离的 Watchdog 和 Widget。Watchdog 本地所有者确认无 Service 实例。只发一条 Management 查询，唯一完成为 `servicePresent=false` 且接收不适用。Settings 的打开和请求数、Service 启动数、重试均为 0。Management 双端各关闭一次。
- `ProcessChannels.BusinessState` 按 B1 建立三个连接。Service 本地合成所有者在同一组连接上依次发布已停、接收中、已停三个版本。每次发布完成后 Widget 重新查询，本轮均为存在，接收值依次为 `false / true / false`。不建立控制绑定、无帧，三轮业务查询各完成一次、六个请求各结算一次，不能从通道就绪猜测业务状态。

B5 · `ProcessPrivacy.CrossedConnections` 单独跑两轮 B1，隔离工厂按 [006 B8](../006-local-ipc/tasks.md) 让两次 Settings 查询的原三元组相同，诊断编号分别为非零且字节顺序可区分的两个独立测试值。连接、身份、握手和退出检查不变。各轮真实 005 日志都需先单独通过 B2，确认四条原值无大小端转换。使用稳定日志副本分别检查下列三组，不在结果区传原号。

- 只保留第一轮 Widget 文件和第二轮 Service 文件中的两份完整端侧证据。Settings 三元组、方向、先后与行数均满足，各段对应编号不同。两端均应保留且未确认。两角色的文件均须完整可读，不能靠制造截断或整组解析失败通过。
- 同时给出两轮的两端证据。即使按诊断编号能区分两次请求，原候选键有多段，全部未确认。
- 恢复任一轮的同轮两端，Settings 恢复唯一确认。同一输入交给 005 的分析入口和独立预期核对，两项都须满足。

B6 · `ProcessPrivacy.QueryDetailCounts` 在独立运行中重复 B1、B2。三个角色分别在首次开管前开启详细模式，保持至关闭。各角色均有查询或连接诊断，`detail.frames`、`detail.heartbeats`、`detail.mappings` 各为零条。不能用无输出或开关未生效通过。

**B6 与 C4 共用断言。** 按方案第 3、6 节使用隔离夹具。管理线程在首次设置前及每次设置后对同一 005 接收端提交独立的 `EventKind::QtInfo`、`Result::Ok`、`count=1` 作为开关探针。默认和关闭时须得 `Suppressed`，开启时须得 `Accepted` 且该角色最终有 `diagnostics.qt.info`。探针不携原文，夹具不能直接提交三类 `detail` 事件。用同步通知确认上一步消费及增量提交完成、开关设置与探针结果确定，再放行下一步。各角色关闭完整且无丢失、拒绝或写入失败，按本轮各自的当前日志和全部备份逐类累加 `count`，允许 005 分窗汇总，不根据行数或落盘时刻推断。零计数对应无该类记录。核对仅含 005 允许的字段、无关联组和原始内容，并执行共用隐私与回收检查。

### C · 四角色、五通道与停收

C1–C3 由一次 `ProcessChannels.FourRoleLifecycle` 贯通，各阶段单独断言并保留计数。`ProcessPrivacy.FourRoleLogs` 独立重跑同场景核对日志。按 B1 完成首轮查询后，已在运行的 Watchdog、Service、Widget 不重启。

| 步骤 | 输入与验收结果 |
| --- | --- |
| C1 · 实例、登记与进度 | Service 的测试所有者按方案启动一个 Receiver。以 64 个合成小写十六进制字符组成的实体键完成一次登记、控制握手、一次绑定、健康握手。五条通道 10 个端点通过真实身份核验，3 个后台角色各有独立绑定。登记只来自经校验的消息。确认 Watchdog、Receiver 从 `registered()` 复取视图，Receiver 先核实 `permitsInput()` 后开健康端点。没有私有协议调用，也不靠日志触发下一步。五个任务循环各完成一个合成探测。两份进度及全部握手均无扩展。进度体中五槽按角色分别为 `2,3,5,0,0` 和 `0,0,0,7,11`，无待办，不适用槽全零。Watchdog 各消费一次，带本轮代次。 |
| C2 · 快照 | 进度已核对后才由测试所有者触发合成源。按下表发 5 帧。Service 逐项独立核对集合、结果、按下版本、方向序号、同代和消费时效。父程序比较两个角色报告的五个原始 QPC 值一一相等，不输出原值。5 帧均从偏移 40 开始正文，未加请求扩展。源 5 次、最终消费 5 次、初末状态均空、无部分交付、动作 0 次。 |
| C3 · 停收及销毁 | 第五帧实际消费后才发一次停止。Service 控制方向绑定、停止分别为 3、4，Receiver 绑定答复 3、停止答复 9。每一已就绪控制端点恰好一次失效和清理，其他端点输入失效为 0。核对 `Stopped(true)`、本地清理、撤销确认、控制关闭、`pendingRevocation()` 归空以及启动方核实 Receiver 退出。保留后台三条连接，再运行 B1 的两个查询，仍为 `true`、`false`。最后按第 6 节退出，10 个端点各有最后一次关闭，零待完成、零容量占用、无所属工作线程、句柄或进程遗留。 |
| C3 · 关联与隐私 | 两轮查询共 4 组，登记与撤销 2 组，绑定与停止 2 组。8 个请求各完成一次，8 组各 4 条，共 32 条带完整关联组的记录。每组按 B2 核对四行五字段、原序有效 `traceId` 和 005 唯一确认，8 次独立取值，无降级。8 组分别核对双方本地序号 `seq(request) < seq(reply)`，共 16 对，组内双方方向均与 005 表一致。四角色均有启动和结束，Service 有 5 条基础接收成功事件，详细关闭无明细。10 次本端就绪，核对 `ReceiverControl` 及 `ReceiverHealth` 的不同枚举次序，后者无关联组。每端按 006 实际 `Disconnect` 结果核对一次退出诊断，主动正常排空为 `stopped`，对端先关闭所致异常为 `failed`，不通过原文暗示是哪一帧。 |

快照样本按 [006 快照表](../006-local-ipc/plan.md) 取消费页 `000C`。下表用途为十六进制。序号从 Receiver 已发 `Bound` 后计。各个值只在测试侧比对，不进入诊断或测试报告。

| 方向序号 | 当前策略版本 | 用途、结果与按下版本 |
| --- | --- | --- |
| 4 | 7 | `0041` 无冲突，7 |
| 5 | 7 | 全松开 |
| 6 | 7 | `0224` 已拦截，7 |
| 7 | 8 | `0041` 无冲突，8 和 `0224` 已拦截，7 |
| 8 | 8 | 全松开 |

C4 · 以下两轮各自独立重复 C1–C3，仅将 C3 的无明细断言替换为下面的计数断言，按 B6 的方法核对详细模式，保留默认关闭的 C3 原例。两轮均须有 5 次最终消费、两份有效进度、5 条基础接收成功和原有 32 条关联记录，明细按下表另验。未列的角色和 `detail` 种类均为零，四角色均无映射明细。

| 用例 | 受控输入与期望的明细总数 |
| --- | --- |
| `ProcessPrivacy.ReceiverDetailCounts` | 每个角色首次开管前开启，保持到关闭。Service 的 `detail.frames` 合计 5，含两份空帧和一份多键帧，各帧只计一次。Watchdog 的 `detail.heartbeats` 合计 2，分别来自 Service 和 Receiver 的一份进度。查询、登记、控制、发布与断开均不增加计数。 |
| `ProcessPrivacy.DetailSwitch` | Watchdog 开启后先消费 `ServiceProgress`，关闭后才放行 `ReceiverProgress`。Service 在关闭时消费第 1 帧，开启时消费第 2–4 帧，再关闭后才放行第 5 帧。两者保持关闭到断开，其余两角色全程开启。只允许 Service 的帧数合计 3、Watchdog 的心跳数合计 1。核对已接纳的增量不丢，关闭期间的值不在后续开启或断开时补交。 |

**共用隐私与回收检查。** 在 A–C 核对各角色当前日志和存在的备份、Qt 处理、标准输出与错误、测试结果及内存调试接收器。按方案第 6 节逐个角色、流及介质核对受控字段、正向事件、探针计数、标记真正进入输入和敏感值零命中。无捕获、缺探针、缺终止、超限、截断或归属不清均判失败。实际输出字节不进入结果区或报告。非全零 `traceId` 只允许出现在完整合法的日志请求引用中，不单独输出，不用作运行、连接或会话标识。无备份或未触发调试输出时注明该介质未产生，不推断已实测。屏蔽 GoogleTest 自动显示敏感实参，输出只留用例、阶段、通过与否、计数、封闭错误码。每个用例确认无生产管道和用户数据访问，各角色释放后的槽位、文件和测试管道名可重新取得。实际轮转与降级注入留 D1。

### VX · X04 的共用入口验证

以 008 V0 和本清单 M 的工具、选项及 V1 的译本核对方法，在独立的 `t02c-x-zh_CN-`、`t02c-x-en-` 新树配置。前者不传语言参数，后者向配置命令添加 `-DMOTEDECK_DEFAULT_LANGUAGE=en`。两树各在 Debug 和 Release 执行 M、已交付的全部分组和全量回归。每配置另执行 `cmake --build $build --config $mode --target motedeck_check_translations --verbose` 与 `ctest --test-dir $build -C $mode -R '^process[.]EntryResources[.]' --output-on-failure --no-tests=error`。核实退出码及下表逐项断言，区分仅中文可进入的真实读任务与英文零读。不得在本例改生产词表或运行已有用户程序。

**VX 共用断言。** 检查三项均已发现且实际执行。按第 7 节隔离，除指定失败外各阶段正常，受控 Qt 退出码为 0。每种输入在独立进程中核对顺序、线程、次数。分开记录会话真实 `ready`、宿主收到转送、`launch/get`、promise 释放与可终结、回收终态发布与消费、角色初始化调用、上下文受理、`process.ready/ok`、资源清理、拆桥与写者关闭。核对本地 `EntryResult`、关闭后 005 记录和系统退出码，均无残留工作或持有者。窗口销毁必须取真实证据。复用 A 的隐私及隔离检查。下列控制按事件放行，固定延时不算证据。

**`process.EntryResources.SharedStartup`。** Widget 和 Service 各用常规和保护观察映像、真实会话和部署路径。保护及桥生效后才开始，一进程一会话。中文 Widget 读两份，Service 仅读应用，均受理一次，真实 `launch/get` 各一次。单独控制先转送会话就绪和先消费成功回收通知两种次序，确认只到其一时尚未初始化。英文无槽、零读、零回收。条件齐备后只有一次建隐藏窗或 Service 检查，后续一次本地就绪才允许接入。启动及清理均 `Succeeded`，退出 0。使用 008 V2 的独立 UTF-8 表核对 `Device`、`Open %1` 的空注释及参数代入，正式 17 词没有正向消歧，缺失 `tray-action` 必须得到 `Open MoteDeck`。Widget 用真实标准按钮核对 `Cancel`，Service 不建控件。退出先销毁消费者再卸载。对照两处隔离目录和原部署摘要，英文无部署。Receiver 和 Watchdog 零会话。复跑 A2、A3。

**`process.EntryResources.EarlyStop`。** 每个场景均禁止角色初始化、上下文受理、本地就绪和业务。启动 `NotApplicable`、清理 `Succeeded`、退出 0。尚未提交资源终态时只取消一次，已提交终态不重报。应用及译者操作均在原应用线程，主线程仍可响应独立通知。

1. 中文两角色分别用可阻塞源和真实 `makeCatalogLoader()`，在已受理尚未 `launch` 和真实读取在途两处各跑两轮。一轮主循环继续运行，一轮由外部提前结束主循环进入第 5 节收尾路径。停机后先收到会话停止确认和当前循环处理独立投递的回执，确认无迟到安装、就绪、提前析构或拆桥，再放行工作。受理槽仍 `launch/get`、交付及回收各一次。另在两循环交接处放行，通知不可丢失或重收。
2. 分别在真实读取完成但尚未交付、已收到回收而就绪尚未转送、已收到就绪而回收尚未发布时先锁存停止，再放行另一事件。另由隔离注册器在真实安装内同步发起停止，核对 008 撤销、安装与回调栈退出后才析构。英文在已调度尚未就绪时停止，零读、零回收。
3. 各轮确认原任务和代理均结清或无待收槽，才析构会话、归还占用、确认资源清理、拆桥、关闭写者及结束管理线程，最后退出当前循环。在正常停机中不能靠强制退出主循环推进。

**`process.EntryResources.LoaderOutcomes`。** 中文两角色使用隔离工厂在同一槽和同一适配层逐项控制输入。下表正常交付且无早停时均为一次资源就绪、一次角色初始化、一次进程就绪，启动及清理均 `Succeeded`，退出 0。英文只核对主动选英文及零任务，不能替代中文故障覆盖。

| 输入 | 实际启动和回收 | 分项判据 |
| --- | --- | --- |
| 提交前拒绝 | 零受理、零启动、零回收 | 各请求项 `WorkerStart`，英文回退 |
| 原启动抛出、无效 future 或 `deferred` | 各一次启动尝试，零 `get`，延迟函数不执行，成功交付、回收各一次 | 各请求项 `WorkerStart`，英文回退 |
| 异步取值抛出 | `launch/get`、普通结果交付和成功回收各一次 | 各请求项 `ReadException`，英文回退 |
| 单文件读取失败 | 实际加载、取值、交付和成功回收各一次 | 仅缺标准时应用译本仍可用，应用失败则撤销已安装的标准译本。Service 的标准项始终未请求。 |

**代理交付失败。** 在真实 `get` 成功之后、`set_value` 之前由隔离交付器抛出。先独立锁存清理失败，再释放未满足的 promise，最后只发一次失败回收通知。以下各轮均须零建窗、零 Service 检查、零角色就绪、零业务受理。`cleanup=Failed`，`process.cleanup/failed` 的 `stage=cleanup`、`reason=unavailable`，`process.exit/failed`，MSVC 实际退出 1。

| 输入顺序 | 验收 |
| --- | --- |
| 应用先见代理异常 | 管理线程释放 promise 后有界暂缓发布回收通知。应用线程先实测各请求项 `ReadException`、资源 `ready` 和转送各一次。尚未初始化时放行回收，启动为 `Failed`。不补取消。 |
| 宿主先见回收失败 | 暂存发往宿主的就绪转送，先消费失败通知并停止、撤销转送，再放行，宿主收到就绪零次。若 008 已终结则为 `ReadException` 和一次真实资源 `ready`，否则只取消且无资源 `ready`。按实际先后核对。启动为 `Failed`。 |
| 应用先停 | 分别在真实读取尚未完成、管理线程已锁存交付失败但尚未发布通知时先停再放行。前者只取消，无迟到就绪。后者保留停止前已终结的资源项，其余只取消。两轮启动保持 `NotApplicable`，不吞掉清理失败。 |

**索引。** 仅在 `LoaderOutcomes` 的隔离 Service 工厂中，用 008 V2-R K 的 `full / no-action / no-default / no-first` 四种 QM、同一完整测试表及真实注册器。按第 7 节经实际槽交付受验字节、索引和分项状态，对照独立的 `keys/expectations.tsv` 验证应用查询。完整时默认键和 `tray-action` 各命中自身译文，分别缺一项时仅该项回到英文，兄弟项仍可用。`no-first` 的 `Pair / a-second` 仍命中，`z-first` 回英文，`Same` 的同文歧义退回英文且保留 `InstalledWithGaps / BadEntry`。禁止更改正式词表、部署文件或用正式键表替代合成完整表。

检查共用文件的实际链接清单、已验收 008 B04、009 T05 及中途已合入的变更。以独立 `BUILD_TESTING=OFF` 目录分别单建 Widget、Service，按 008 V1 和 M 复核部署和 Release 增量。仅观察内存资源结果，资源日志适配仍待 008 I01。

### D · 第二阶段隔离故障与回归

按 002 的第二阶段拆分测试。用隔离的场景、可控时钟、调度屏障和已批准的测试传输，在 M 的两种配置执行。每个注入点单独记录期望和实际计数，保留最小复现。不得对现用程序或真实设备注入。

| 计划用例与归属 | 注入和验收 |
| --- | --- |
| D1 · `EntryLifecycle.EarlyShutdown`、`ProcessPrivacy.DegradedClose`，002 T13 | 分别在初始化前、工作回调在途、收到提前退出及桥解绑时停止两次。另测本地检查失败、写者不可用、降级恢复、日志关闭首次超时与角色轮转。启动失败不就绪，早停不打开新端点，已进入回调先结算。业务可清理，日志损失可辨认，同轮再等不重复写退出。按 005 的 512 KiB 和单备份上限、降级尝试和隐私判据核对。 |
| D1 · `EntryLifecycle.GuardUnavailable`、`EntryLifecycle.GuardRestore` | 保护观察构建在第 6 节边界分别模拟保护未安装和最终恢复失败。前者 Qt 应用、工作线程、写者、桥、资源、业务及就绪均 0，后者只在已确认应用销毁后报告清理失败。两者均非零退出，无重复释放和原文输出。检查观察前任与实际已有注册的回退、标准流探针及阶段计数。适配层只收紧结果，外层仍按真实取得的资源清理，单列实际 005 证据和模拟结果。 |
| D1 · `EntryLifecycle.BridgeUnavailable`、`ProcessPrivacy.CaptureFailure` | 分别让测试工厂不提供桥、安装结果未确认及迟到，记录非零退出，资源、建窗、业务、开管、就绪全部 0，已有写者和在途任务收回，无活动桥时静默处理器吞弃合成标记。已有绑定但结果迟到时仅可有固定脱敏事件，解绑后恢复静默。均不得转发默认输出或再次绑定。对照写者不可用但桥安装成功，应用仍可就绪和退出。另使已启动写者遇到真实的隔离写入故障，内存调试接收器须实际收到 005 允许的受限事件，不以观察器自检代替。独立给捕获器模拟缺探针、两角色串流、跨块标记、超过 64 KiB、截断和 EOF 迟到，分别断言观察失败且不回显。 |
| D2 · `ProcessChannels.RejectPeer`、`ProcessPrivacy.RetiredContext`，002 T13 | 分别替换角色映像、提供旧实例、缺上级句柄、伪造登记、旧连接迟到、非法方向或错误握手。未就绪候选不得就绪。运行中的无效消息不得交付业务、执行硬件或配置动作。状态不明不返回伪确定值。让相同请求号出现在新旧连接上，不借新编号，不强行关联。只断健康或查询通道，核对许可失效范围，不取消有效控制流。 |
| D2 · `ProcessChannels.UnknownStatus`、`ProcessChannels.ExpiredQuery` | 每个子例先完成一次存在且接收中的查询。分别让 Watchdog 的存在证据不明、Service 业务状态不明，再分别延迟两类合法答复至超时后、在答复前断开对应连接。未知来源没有布尔答复。每轮一次未确认，旧在途句柄各收一次终态。Management 失败清空两值且不发 Settings 查询，Settings 失败清空接收值。放回旧回复和旧 GUI 通知仍不更新，不启动或自动重试。 |
| D2 · `ProcessPrivacy.FastReply` | 测试传输已实际写出请求，延迟本端写完成通知，让合法答复先到达读端，再放行原写完成。另在答复端延迟答复写完成。核实真实先后确已发生。分别覆盖查询、登记和停止。业务先独立完成各一次，在写任务回收前发起端无提前回复诊断，之后日志按原发布顺序每端各一对，原 `traceId` 一致且 `seq(request) < seq(reply)`。写入成功不可证时不得伪造关联。撤销未发出的另例没有伪造发送记录，未知结果不补回复。 |
| D2 · `ProcessPrivacy.CorrelationUnavailable` | 单独覆盖 Settings 查询、登记、绑定、显式与自动停止、新号复核、撤销。隔离编号源前三次失败第四次成功时照 B2 配对。另让四次均不可用或无占位。线上请求与回复均为原样 16 字节全零，原业务终态、失效及清理次数与相应对照一致。写完及受理两端各一次 `diagnostics.correlation`、`failed`、`unavailable`，无扩展或错误码。核对本次没有关联请求、答复或交接，无重复降级。未写的另例没有该次通知。下一正常新请求可独立确认。 |
| D2 · `ProcessPrivacy.TraceMismatch` | 逐项覆盖查询、登记、绑定、停止和撤销。只变答复扩展一字节，另测有效与零互换。接收端拒绝无关联，原请求仍在途且期限不变，无回复成功、就绪放行、状态或清理确认。期限内另发原号、原扩展且序号连续的合规回复时仅结算一次。另例到期仅一次 `Unknown`，旧回复不解除未确认。保留已真实写出的对端证据，不凭本端拒绝删改日志或构造成功链。 |
| D2 · `ProcessPrivacy.DiagnosticDrain` | 用受控传输令普通诊断达到 64 条边界，穿插无编号请求并恢复容量。核对 006 有序逐项交付和适配器逐条提交，无合并补号。与 005 接收端自身丢弃分开计数。分别观察未就绪失败、主动正常关闭、对端先关及排空故障，检查 `connect/failed`、`disconnect/stopped`、`disconnect/failed` 和无重复、无错误关联，断开后最后一次 `onClosed`。 |
| D3 · `ProcessChannels.ExpiredDelivery`、`ProcessChannels.StaleLease`，002 T13、T15、T16 | 固定频率 1000，业务出队分别延迟 999、1000、1001 tick，未来 1、2 tick，另测倒退、计时失败、跳号、消费者拒收、已交付时封锁和旧代迟到。前两项及未来 1 tick 有效，其余损坏当前流时本代只失效一次，无补交。旧代不清理新代，静默不合成松开。按 B6 开启详细模式，逐例对照最终消费数，入队后被撤下、过期或拒收均不计，已进入的有效消费只计一次。 |
| D4 · `ProcessChannels.UnconfirmedStop`、`EntryLifecycle.DrainTimeout`，002 T13、T17 | 分别在登记中、绑定写前后、快照待交付、等待停收和撤销时停止或断管。注入否定答复、重复停止、旧答复、确认超时、健康许可撤回，另持有一个容量凭据使首次关闭超时。只结算一次，业务清理不得被抢先销毁。未确认禁止新预留。旧句柄不满足新号查询。归还凭据、唤醒和回调排空后同轮关闭完成。检查所属线程、句柄和进程收回。 |

### D4 的逐分支断言

以下子例均用不同的隔离上下文，按方案第 4、5 节检查本轮业务结果和最终资源释放。不能只检查故障已经注入。

| 计划用例 | 时序和预期 |
| --- | --- |
| `ProcessChannels.StopDuringRegistration` | 保留 `RegisterReceiver` 句柄，在写入前、写入后或成功回复已排入邮箱时锁存停止。分别令其完成为 `NotSent`、明确拒绝、有效成功、`Unknown`。需触发未发送时在提交系统写前受控关闭原连接。每个受理请求只完成一次。未发、明确拒绝均不撤销。与首次提交未受理的另例一并核对，确认清理完成和等待中的 Receiver 已结束或从未启动后才用原始视图 `releaseUnregistered`，仅 `Released` 可再预留。完成槽未归还时 `Busy` 不释放。已登记或不明不能凭本地清理释放。后到成功只撤销一次。未知且原连接可用时只在原终态后撤销一次，否则保留未核实。在测试传输的 `verifyProcess` 复核点暂停 Watchdog，当 Service 得到登记唯一终态后再尝试同代撤销。复核在途登记已提交或到期作废，后续撤销不越过登记，旧核实无法恢复登记。无控制创建、绑定或快照，未启动接收的子进程不遗留。 |
| `ProcessChannels.RegistrationDrain` | 先交付有效登记回复及完成槽，再放行相同写操作的完成回收。开始停收时不得提前提交已受理的撤销。遇到 `Busy` 不生成句柄或重复通知，回收后只提交一次。对撤销再使有效回复先到，立即关闭控制，旧占位清空前禁止预留。单列等待从首次忙起及仅余旧占位时的 5 秒上限，有实际成功证据不得改写，超时只报告一次未确认，晚到完成仍回收。 |
| `ProcessChannels.PermitLost` | 分别在控制未就绪、已本地就绪且未调绑定、绑定排队未写、绑定已提交未放行、放行已完成时关闭 ServiceHealth。前四项无新放行。未就绪端无失效，已就绪未放行的每端失效和本地清理各一次，Service 接管一个内部停止完成，绑定按是否提交为 `NotSent` 或 `Unknown`。迟到就绪不重发。最后一项原控制仍可交付有效快照。任何分支均不激活恢复授权。 |
| `ProcessChannels.StopAtReady` | 分别在真正未就绪、已本地就绪但 `onReady` 未消费、对端就绪而本端未就绪时锁存停收。验证以实际裁决而非通知时间为准。取消先赢时 Service 的 `OpeningCancelled` 无句柄，本端没有停止帧或输入失效。Service 已就绪时仍发一次专用停止。对每个已就绪端点计一次失效、一次清理，未就绪端点均为 0。迟到就绪不能触发绑定，所有受理句柄各完成一次。 |
| `ProcessChannels.RecheckReceiver` | 保持连接可用，分别注入 `Stopped(false)` 和回复超时，原操作只报一次未确认。无自动查询或撤销。本地清理成功、槽归还后显式查询，检查新请求号及独立生成的新 `traceId`，旧回复不生效。只有新号成功才能撤销。另在未确认时要求退出，检查实际关闭和未核实记录，清理不重复。 |
| `ProcessChannels.UnregisterFailure` | 先观察远端与本地清理成功，原控制和 ServiceHealth 保持可用。分别注入撤销明确拒绝、超时、明确未受理和受理前持续忙至预算耗尽。均只报告一次撤销未确认，无再次停止查询或撤销，主动关闭控制并排空。保留本地和远端成功事实，迟到回复不解除下一轮预留禁令。 |
| `ProcessChannels.LocalCleanupFailure` | 停止时控制仍通，分别让本地返回未确认、超过 5 秒，远端成功先到与尚在途分别复现。立即报告本地失败，主动关闭控制并结算在途请求。不发撤销、新号查询或重复清理。在独立子例中故意保留原清理责任和未交付完的容量凭据，检查先启动关闭、暂保留责任，真实归还后排空。晚到清理不推翻原终态或启动下一轮。 |

## 版本、审查与验收记录

原始设计 `t02c_design`，2026-12-27。开工 `feature/client-architecture` 基准 `cd2a5d9`，设计期间主工作树已纳入 004 文档和工程，交审基准 `e2f511f`。本次仅新增 `specs/009-process-integration/spec.md`（边界与 AC）、`plan.md`（接口、进程与回收）、`tasks.md`（分项任务和证据）。三份文件的 SHA-256 摘要随交审清单提供。未执行实施、构建或测试。

每轮追加角色、代理、日期、审查范围、基准提交号、相对文件清单和每个文件内容摘要，包含未跟踪文件。已提交的记录写明文档及代码的独立提交号。验收记录本身追加时保留原始交审摘要。审查结论仅为 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`，注明问题、修订、复核与解除条件。进度文字不充当结论。

### 首轮意见及二审记录

2026-12-27，`review_009` 独立审查 A、B、C，三项均为 `CHANGES_REQUIRED`。基准 `e2f511f`，首轮 `spec.md B2538A97FEB1`、`plan.md 9AE8BB03C57D`、`tasks.md 446DB3696A11`。以下按首轮编号记录处置。

| 编号 | 范围及问题 | 本轮修订与验收位置 |
| --- | --- | --- |
| 1 | A · 隔离进程输出无法证明已捕获 | AC-02、方案第 6 节限定继承、逐流并发捕获、哨兵、正向探针与失败判据，A2、A3、D1 |
| 2 | A · 过滤桥安装失败没有独立处理 | AC-01、AC-02、方案第 1、5 节确认安装、保护原文和退出，T02、D1 区分写者不可用 |
| 3 | B · 缺席、接收中和未知缺少独立证据 | AC-03、方案第 2 节限定来源、单轮完成和失效，B4、D2 |
| 4 | B · 快速答复可能先于请求诊断 | AC-05、方案第 3 节要求提供方保序，T02 复核，B2、C3、D2 逐端检查 |
| 5 | C · 混淆远端停止、本地清理及撤销未确认 | AC-08、AC-09、方案第 4、5 节分开复核、关闭和在途责任，D4 分支断言 |
| 6 | C · 登记中和握手临界停收 | AC-06、AC-08、方案第 4 节锁存、登记结算、撤销顺序和本地就绪裁决，T02、D4 |

2026-12-27，`t02c_design` 第二轮仍仅修订本目录三份文档，基准 `e2f511f`。二审版本为 `spec.md F7D8D6ED3A7C`、`plan.md 50E7E79BCB7D`、`tasks.md DF1539838491`。独立复审 `review_009` 对 A、B、C 的 R1–R6 结论均为 `PASS`。该结论仅对应二审版本。

### 第三轮联动修订与审查记录

2026-12-27，`t02c_design`，主工作树与 006 独立工作树基准均为 `e2f511f`。005 代码首审发现跨连接残段可能误配，Qt 处理器还须覆盖应用构造、析构和 Debug 报告。此轮只改 009 三份文档，受审摘要随交审清单提供。下表均为核对时各文件的 SHA-256 前 12 位。006 采用单独工作树的 v2 文稿，主工作树同名目录仍是旧稿。相对链接保留最终合入路径。

| 上游设计 | spec.md | plan.md | tasks.md |
| --- | --- | --- | --- |
| 005 第四轮 `specs/005-process-logging/` | `82144341713E` | `4243F24CA42E` | `913C940F6C97` |
| 006 R10 `.build/work-006/specs/006-local-ipc/` | `6B82F3816E2F` | `76AAE18F9B6B` | `6B0D1CDB56FA` |

- A 复审 AC-01、AC-02、AC-10 及方案第 1、5、6 节。对照 005 T01b 复核保护安装与恢复、单次桥、不同线程的所有权、正式与观察构建、M、A1–A3 和 D1。R1–R2 的原始观察目的仍须满足。
- B 复审 AC-05、AC-09、AC-10 及方案第 3、6 节。对照 005 T01c 与 006 T06a1 复核 v2、五字段、单次编号不可用与错回显、两端保序、B2、B3、B5 和 D2。R3–R4 保留。
- C 复审 AC-05、AC-06、AC-08 至 AC-10 及方案第 3–6 节。复核相同编号约定在登记、绑定、停收、新号查询和撤销上的应用，核对原预留释放、就绪裁决、C1–C3、D2 和 D4。R5–R6 保留。

2026-12-27，`review_005_006_009` 对 009 A、B、C 做第三轮独立方案审查，均为 `PASS`。基准 `e2f511f`，`spec.md 59BE57A82E91`、`plan.md 778AE68A2485`、`tasks.md D8F566EA308C`。保留原结论及 005 T08、006 T07 通过后再做 T02 的条件。该轮不含下述实物修订及 X。

### T02 · 2026-12-27 实际交付接口核对

`t02c_design` 对照主仓 `d3df302` 各提交的头文件、实现、目标和测试。核对期间主仓已合入 007 至 `710c92a`，005、006 相关源未变化，保留新增的配置目标、共享 CMake 变化和正在迁入的 008 A。下列运行结果均引自提供方的独立验收记录。此次未执行构建或测试，未验证 009 程序。

| 提供方 | 已验收版本，摘要依次为 spec、plan、tasks | 可引用的既有证据 |
| --- | --- | --- |
| [005 T08](../005-process-logging/tasks.md) | 文档 `91392e5`，实现 `00570d5`。资料 `C7A48F76832D / DD0102DEF077 / 5711B345A2A6` | `verify_005` 独立验收通过。Debug、Release 各 27/27，其中 diagnostics 22/22。B1 的 TraceEvidence、B2 的 Ownership、B3 的 QtGuard / QtFatalPrivacy 及 CRT 导入记录可查。 |
| [006 T07](../006-local-ipc/tasks.md) | 文档 `6f491aa`，实现 `d3df302`。资料 `4B35748D88E7 / E097226E5FF6 / 9A5C969146E4` | `verify_006` 最终 T07f4 和 T07 通过。Debug、Release 各 47/47，其中 IPC 各 20/20。12 轮资源对照与回收证据保留。真实管道使用单测试映像，四映像另验。 |

下表根目录为 `apps/windows/motedeck-cpp/`。每一项按上表解析到提供方相应实现提交。若后续已验收实物发生变化，在接手范围内重新核对并附新版本。

| 范围 | 实物与核对结果 | 本次适配及未验事项 |
| --- | --- | --- |
| A · 保护 | 005 `src/common/diagnostics/qt_log_bridge.h/.cpp` 及 `qt_log_guard_observation.h`。保护检测已存在的应用与重复尝试，桥只绑定一次。解绑封口、恢复静默并排空。应用及桥都结束才可恢复原处理器与 CRT。T08 记录 Debug 的程序和 Qt5Cored 共用动态调试 CRT，Release 无调试导入。 | 方案第 1、5、6 节，M、A1–A3。复用 `tests/CMakeLists.txt` 的 `motedeck_diagnostics_guard_observer` 和固定原子计数，仍须核对新映像的符号与 CRT。 |
| A、B · 写者与读取 | 005 `process_log.cpp`、`event_codec.cpp`、`log_snapshot.h`、`request_correlation.cpp` 与 `src/platform/windows/diagnostics/windows_queue.cpp`。可用空接收端、非阻塞提交、批量取出反转后按发布次序处理。平台入口 `windows::makeLogPlatform()`，测试为 `tests/diagnostics/fixtures.cpp` 的 `platformForFixture`，配对由 `LogReader::faultReport` 返回。 | 第 1、3、5、6 节，A2、B2、B5、C3。区分正式与测试平台，保留同生产者先后和真实发布失败。 |
| B · 真实映像 | 006 `src/platform/windows/ipc/windows_ipc.h/.cpp`、`windows_pipe_impl.h` 和 `tests/ipc/windows_pipe_factory.h/.cpp`。正式工厂固定名称和映像，隔离工厂存在真实角色表变体。双方由同一组 API 获取实例并精确匹配 PID、创建 FILETIME。 | 第 2、6 节，B1、C1。接入 `makeWindowsIntegrationEndpoint`，不得调用单映像工厂。四个真实入口的授权与句柄清理尚待联调。 |
| B、C · v2 与诊断 | 006 `src/ipc/protocol/messages.h`、`channel/channel_session.h/.cpp`、`channel_messages.cpp`、`channel_worker.cpp` 与 005 `event.h`。核对 v2 扩展、原值回显、先匹配再结算、零号降级、有序通知和早到答复暂存。两套通道枚举顺序不同。既有 `SafeDiagnostics`、`UnavailableTraceOnQuery`、`DiagnosticSequence`、`TraceAcrossReconnect` 见 `tests/ipc/pipe_session_tests.cpp`。 | 第 3 节，B2、B3、B5、C3、D2。以 `Connect/Succeeded` 唯一开段，按名称映射，受控断开原因须与 006 实际结果一致。 |
| C · 登记及撤销 | 006 `src/ipc/channel/receiver_bindings.h/.cpp` 及 `channel_session.cpp` 的 `consumeFinished`、`channel_worker.cpp` 的写回收。协议写入口为私有。原预留、首次未发或拒绝、本地清理、撤销及终态隔离，登记占位等待完成槽和在写项都归还。既有 `ReleaseUnregistered`、`ReleaseBeforeRegistrationWrite`、`RegistrationLifecycle`。 | 第 4 节，C1、C3、D4。无权迁移登记或直接确认远端事实。补原操作等待、未受理和远端成功但尚待回收的判据。 |
| C · 许可和关闭 | 006 的 `requestStop` 与就绪串行，`controlPermitLost` 在候选时阻止就绪，已就绪未绑定时触发内部停止。失效通知可先于 `onReady`。完成、容量、唤醒及线程排空后才可 `waitClosed` 完成。既有 `CancelOpening`、`StopBeforeReadyDispatch`、`StopUnboundOnPermitLoss`、`OrderlyStop`。 | 第 2、4、5 节，C1–C3、D4。已绑定后健康失联不触发重新放行，原控制可继续，真实自动停止与关闭次序待验。 |

### 第四轮修订与本轮待审项

本轮只调整本目录三份方案文档。当前核对无需修改 005、006，008 的 X 规格由原作者在其独立副本同步。原 005、006 的后续扩展、恢复授权、配置通信和 008 I01 资源日志均无新增实现。新文档版本摘要随交审清单提供。

- T02R 分 A、B、C 核对上表及对应 AC、任务和用例。独立意见只对实际审查版本生效。
- X01 先对照 `.build/work-008a` 已独立通过的 A04 和 `.build/work-008b` 的 B03 修订中接口。两副本基准 `e2f511f`。X 对齐时的 008 B 修订草稿摘要为 `C223F8000961 / 194F6B379036 / 4CFB34884E99`，仅指该工作树的 spec、plan、tasks。核对时 B 的 `widget_main.cpp 572244F942EE`、`service_main.cpp FFF051A89153`、`catalog_loader.h 5A5021597C5C`、`translation_session.h E211FFB362BD`、`translation_session.cpp EB27C34FF08C` 仍为独立入口版本。应用线程的 `stop()` 不使挂起的读任务完成，析构仍可能等待。按两侧 X 方案移交真实 future，保留 B3 后续索引。上述只作设计核对，不是 B04 或 X01 的验收摘要。X01、X02 分别补录双方最新受审文档和已验收代码，变更时按最早受影响环节复审。

### T02R 独立审查与 R7 处置

2026-12-27，`review_009` 独立复审，基准 `710c92a`，`spec.md 5ECB058890DF`、`plan.md 9774A4CFCFDC`、`tasks.md C8857C15576F`。A 为 `PASS`，B、C 均为 `CHANGES_REQUIRED`，共同问题 R7。复核期间 008 A 已合入主仓至 `3329a94`。保留 A 的获批范围及原版证据。

- R7 涉及 AC-05。原设计在断开时把 006 全部业务帧计作 005 已校验快照，纯查询也会产生明细，且计数会跨越开关时点。处置范围限 B、C 的统计来源、逐次提交与对应断言。005 目录与 006 计数定义保持原样。基于 `3329a94` 核对 005 方案第 2 节的明细目录及 `EventSink::trySubmit` 的开关，再核对 006 的 `writtenFrames` 与 `acceptedFrames`。已改为 Service 最终消费快照、Watchdog 实际接收进度时分别提交增量 1，见方案第 3、4 节、B6、C4 和 D3。
- `review_009` 独立复审 R7，基准 `3329a94`，`spec.md 3635E890292F`、`plan.md 6525A0E889E5`、`tasks.md B022CA5EE8F6`。B、C 均为 `PASS`。A 沿用此前批准的契约及审查版本。X01 另审。
- X01 附带核对提前停止时会话与管理线程是否互等。原文可能要求先退出主循环再释放会话。已在 AC-11、方案第 7 节和 VX 区分原循环继续处理与外部提前返回，均先收回任务再确认清理。待双方 X01 审查，不作为 A、B、C 的交付前置。

| 范围 | 独立方案审查 | 前置与实施版本 | 全新 Sol 独立代码审查 | 另一位 Sol 独立验证 | 阻塞或未测项 |
| --- | --- | --- | --- | --- | --- |
| A | T02R `PASS` | `3329a94` 加 27 文件修订候选，摘要 `9F5F403CD037` | T04 三审 `PASS`，A-R1 至 A-R5 均关闭 | T05 `PASS`，两配置各入口 8/8、全量 103/103 | D1、正式启动器、完整发布 |
| B | T02R R7 `PASS` | 待 T05 | 未进入 | 未进入 | 三通道真实进程与诊断 |
| C | T02R R7 `PASS` | 待 T08 | 未进入 | 未进入 | 五通道、帧、清理与销毁 |
| X | X01 双方复审 `PASS` | X02 自查及首审修订见本页 | X03 首审 `CHANGES_REQUIRED`，修订版待复审 | 待 X04 | 共用入口及管理线程真实读取回收 |
| D | 待第二阶段逐项细化 | 待第一阶段联调 | 未进入 | 未进入 | 逐项增列扩展与修复记录 |

### T03 实施者自查及待审版本

主仓基准为 `3329a94`，含 005 T08、006 T07、007 和已验收的 008 A。候选仅含下列 26 项实现文件。完整清单以仓库相对路径、制表符和大写摘要逐行记录，行结束为 LF，含末尾换行，SHA-256 为 `A155BFFC40FC458C38B62262AA46E025727CA642FB99D3075ADB657A4AA25F5E`。原始清单保存在 `.build/t02c-a-implementer/candidate-sha256.tsv`。下表省略共同前缀 `apps/windows/motedeck-cpp/`。

| 文件 | SHA-256 |
| --- | --- |
| `src/app/process/entry_diagnostics.cpp` | `0BCD74C24A12C3011E9BC43C57B4822B56FA5417137A6EA68FCA133488AE9984` |
| `src/app/process/entry_diagnostics.h` | `BACF792C03710279E5BF99905A6DB5DEA76B05723DC63D4487D40EEE3D9D9D73` |
| `src/app/process/entry_factory.cpp` | `A53B8334C8967D07F386581E30CD2209ED9FFDD2979F3D5B8FF470ABC7C33E14` |
| `src/app/process/entry_host.cpp` | `87230042AFE1F598CC7C9A97BCC96195CE1FBFFDCF08B1742C99B83EDB98ED7A` |
| `src/app/process/entry_host.h` | `967F9FD18CF97374827E2001813E7DDEEB4526524B81E0F1B090D7905216E6A2` |
| `src/app/process/entry.cpp` | `35A338493965D94806178BF80F657ABF4373AB604CB908E9D63336D56DE41E58` |
| `src/app/process/entry.h` | `191C183EA5501F57E384F258019F4E681AE7D8E0B23BF4ED7DE037A531119159` |
| `src/app/service_main.cpp` | `BC6C277382D63FDF921EDC8526988FD05935C4ED737BC01A1C8D009AF1F58950` |
| `src/app/widget_main.cpp` | `89DAD284D11E94B551193FD550F4B5ED719968A972DFD29D416BCCA32F6003DA` |
| `src/CMakeLists.txt` | `7D813032FB43A5B28D585D9567AC9CAA84104A4EBE0CDC238746156F509D95A2` |
| `src/platform/windows/process/entry_signal.cpp` | `B0CEED0E34F105CBFFE78576CD4A796C30F1CC9C8DDCC78BFF405269E6C53735` |
| `src/platform/windows/process/entry_signal.h` | `C118F8223B28E20D663DB5A6879F28F4A1676024983A5E6D155C3C3A636D6EF6` |
| `src/receiver/main.cpp` | `665E9B18A6A0C8C7629C4B2B6072E0973E9A9B0D5D3C29E83AB516A38E96A501` |
| `src/watchdog/CMakeLists.txt` | `154DCD4DDEE0E4B9223FA0DC6B59F1ACB082FC77BA50C8401DD52C79BB6F97C6` |
| `src/watchdog/main.cpp` | `F9EF92E59A2ABECF4F06773DDC227802CFD5868CA7BE400295D7E4663C5DB9EF` |
| `tests/CMakeLists.txt` | `4C54A905AA87024CA0280F9BB73F9491EC87FD4D7F0C00D834E2B04DCD802459` |
| `tests/process/entry_boundary.cpp` | `D59FA0DFC367DDA8AF275EC5D671C16175C5029DDA17FE1B6BB005FCF073DD86` |
| `tests/process/entry_factory.cpp` | `492521348FA707E80CBDF6C2B6E0BC992B8D9B708A303381AEE946680DF1D8C8` |
| `tests/process/entry_tests.cpp` | `42AD1DAA332BAD5AC18D14257410B1CD441B46E57106110193048945B0CAA510` |
| `tests/process/fixture_child.cpp` | `9ED91B37BB76B6BFE77250BE5E7CE83E90A9526CADC43050A0E1319005C13639` |
| `tests/process/fixture_log_platform.cpp` | `82DBC3D2F1AC9F51B5CF6A184D3B6D5C1ABFC54DC4A7192434193543FB552F54` |
| `tests/process/fixture_markers.cpp` | `981AA0B8290B74AF0B5B4209B4A56AD5CC8E251A98C70EEEE4D05CC8E81A923D` |
| `tests/process/fixture.h` | `6A0376656D2ED59CC171F70CD46741498AE706F3B7BCD04396895BADA34B2F8B` |
| `tests/process/guard_boundary.cpp` | `1DE588CCA157C75853E41CFEF3E6163443635EB6926B0EB51925ABF3037322C4` |
| `tests/process/launch.cpp` | `FF733F1F0916A09E47E1F323A8304D6214F83702CF25134811B50B3A7D154A20` |
| `tests/process/launch.h` | `686A0BE8247EF42D10F6917FC606A946573BD4CA263E986EC53B9F249B9E2852` |

以 CMake 3.24.2、VS 2022 v143 x64、MSVC 19.44.35214、Windows SDK 10.0.26100.0、Qt 5.13.2 和仓库固定的 GoogleTest v1.14.0 归档配置 `.build/t02c-a-implementer`。测试启用，默认语言为 `zh_CN`。Debug、Release 分别执行 `cmake --build .build/t02c-a-implementer --config <配置> --parallel --verbose`、`ctest --test-dir .build/t02c-a-implementer -C <配置> -N -R '^process[.]'`、`ctest --test-dir .build/t02c-a-implementer -C <配置> -R '^process[.]' --output-on-failure --no-tests=error` 及全量 CTest。双配置各发现并通过 A1–A3 共 4/4，全量各 99/99，无跳过及超时。旧版三个对照模块通过 51/51。旧版测试在隔离的 Python 3.11 环境使用已固定的 `PySide6-Essentials==6.11.1`，源目录为 `apps/windows/motedeck/`，命令为 `python -B -X utf8 -m unittest tests.test_bridge_launcher tests.test_logging_efficiency tests.test_chromecast_client_evidence`，以该目录下的 `src` 设置 `PYTHONPATH`。

| AC | 自查观察 |
| --- | --- |
| AC-01 | `process.EntryLifecycle.IdleRoles` 逐一启动四个常规隔离映像。每角色情景各一次启动、就绪、停止、清理与退出，退出码为 0，通信状态为未打开，日志为完整。Widget 在本次 Qt 的离屏插件下建一个隐藏无边框窗口，尺寸为 880 × 660。 |
| AC-02 | `process.EntryLifecycle.CallbackOrder` 核对主线程、管理线程、最终回收通知顺序和日志写权归还。 `process.ProcessPrivacy.QtBoundary` 核对四个观察映像的静默差值均为 1 / 0 / 1，已知 Qt 前任保护期零命中且恢复正确，Debug 的窄、宽 CRT 保护期各 0，恢复后正向探针各 1。同版致命退出语义沿用 [005 T08 的 B3 验收](../005-process-logging/tasks.md)。 `process.ProcessPrivacy.CaptureEvidence` 在常规及观察映像各得 16 个正向输出探针，逐流精确匹配完整字节并到达 EOF，合成敏感标记零命中，隔离日志同样核对。四角色调试接收端的独立合规样本通过，实际降级未触发。 |
| AC-10 | 生成项目、链接命令和 PDB 核对每角色三个映像共用同一个入口对象。保护计数符号只出现在观察映像。Debug 四角色和 `Qt5Cored.dll` 共用动态调试 CRT，Release 无调试 CRT。008 A 的四处中文译本摘要与原独立验收一致，隔离子目录没有额外部署。Release 延续 Qt 预编译库缺失 `qtmain.pdb` 的 `LNK4099`，四个应用 PDB 已生成。 |

Release 大小以 008 A 主仓独立验收的 `.build/a04-main-6307d1b4/zh_CN` 为同配置基线。以下仅计正式 EXE。新增直接导入包括 005 Windows 日志使用的 `ole32.dll`、`WTSAPI32.dll`、`ADVAPI32.dll` 及现有动态 C++ 运行库 `MSVCP140.dll`。Widget 配置最后窗口关闭行为后直接导入既有 Qt 依赖 `Qt5Gui.dll`。三个后台角色仍只直接导入 Qt Core 模块。

| 角色 | 基线字节 | 候选字节 | 增量字节 |
| --- | ---: | ---: | ---: |
| Widget | 20480 | 222208 | +201728 |
| Service | 14848 | 217600 | +202752 |
| Receiver | 14336 | 217088 | +202752 |
| Watchdog | 14336 | 217088 | +202752 |

构建、CTest、导入及符号证据在 `.build/t02c-a-implementer/` 的 `implementation-final-*.log`、`implementation-ctest-*.log` 和 `binary-self-check.log`。本记录属于实施者自查。T04 独立代码审查、T05 独立验证、D1 故障注入及产品启动实测待执行。

### T04 首次独立代码审查与回归要求

2026-12-27，`code_review_009a` 对主仓 `3329a94` 加上表 26 项的 T03 候选逐项复核，清单 SHA-256 为 `A155BFFC40FC458C38B62262AA46E025727CA642FB99D3075ADB657A4AA25F5E`。结论 `CHANGES_REQUIRED`。审查只读，未执行构建或测试。以下为既有 A 契约的实现偏差或证据缺口，不更改 T02R 的 A、B、C 范围或引入 X。T03 的实现者按原范围先留可复现证据，逐项修正并自查，附新清单。T04 独立复审通过后才交 T05 独立验证。回归与已记录的原版自查分列，不能以等待第二阶段 D1 代替本次缺陷回归。

| 编号及已批依据 | 发现与复审、回归判据 |
| --- | --- |
| A-R1 · P1 · AC-02，第 5 节，A2、D1 | `entry_host.cpp:138–144` 处理主循环提前退出时，再次 `quit/exit` 可使收尾循环立即返回并空转。分别在退出槽和收尾通知中再触发外部退出，验证仍有实际调度，角色释放、管理者结束及线程回收各一次，无挂起或空转。 |
| A-R2 · P2 · AC-01，第 1 节，A1、D1 | `entry_host.cpp:88–104,149–154` 的待定读与超时取时分离。复现读到待定后暂停、按时发布成功或失败、截止后继续，均按真实发布裁决，不误判超时。另证实超时后才发布不能启动，所有在途工作仍回收。 |
| A-R3 · P2 · AC-01、AC-10，第 1 节及 004，M、A1 | `widget_main.cpp:32–37` 和 `entry.cpp:80–95` 上以 Core 静态类型调用主循环，跳过 GUI 入口。核对 Widget 真正经 `QApplication::exec` 进入原图形入口，三个后台角色仍用 Core。核实正式入口和隔离对象一致、链接依赖不变。 |
| A-R4 · P2 · AC-02，第 5 节，A2 | `entry_tests.cpp:52–82,165–176`、`entry_factory.cpp:55–78` 缺实际窗口销毁观察。用窗口对象销毁信号或等价的直接证据核实 GUI 线程销毁一次且早于末条退出和桥解绑。仅看 `RoleReleased` 或创建快照不足。 |
| A-R5 · P2 · AC-10，第 6 节，M、A3 | `fixture_child.cpp:116–128`、`entry_factory.cpp:15–19,103–106` 对可等待句柄、根和前缀的核验不足。分别用非事件等待对象、非测试前缀和非本轮隔离根复现，均须在连接写者前拒绝，无用户目录读写。保留合法常规与观察映像阳性检查。 |

### T04 首审修订候选与实施者回归

基准仍为 `3329a94`，完整候选为 27 项实施文件，清单 SHA-256 为 `50AE53720B7876164E9659A2BED35F4B80258EB3E1FA9FFD62B1CC667A526FE8`。清单格式沿用首版，文件为 `.build/t02c-a-implementer/candidate-t04-r2-sha256.tsv`。以下为相对 T03 首版新增或变更的 14 项，其余 13 项以首版摘要为准。路径相对 `apps/windows/motedeck-cpp/`。

| 文件 | SHA-256 |
| --- | --- |
| `src/app/process/bridge_confirmation.h` | `9CF85780E66FA04FC18EABE479FC0CD20894F82F10E49D47FD6A752A88CABA1E` |
| `src/app/process/entry_diagnostics.h` | `B2BDAE201CC22840418965170D362F32BC9E41EC71713BDA931A9D8256E96FA4` |
| `src/app/process/entry_host.cpp` | `32F765E20A7A47F4583669C7A0828BED54D6D04766DA67E946ACD431394DE6D8` |
| `src/app/process/entry_host.h` | `EEBE5CC0F4482FD38D97D3171D312BB83EF20FC110A66F0CAFBCDE610E871EF9` |
| `src/app/process/entry.cpp` | `FF1CED1C9BA145A853C9ECAB521072E59383A1CBFDAFF1EE9E3B88AE87FFAB9B` |
| `src/app/process/entry.h` | `CE8CA3CFDC68B1BF4220286594CF4F43A744BD6987757C18E6A012F1B6FB40C6` |
| `src/app/widget_main.cpp` | `4CC479A0545EA81D32DB183C5A5838280BCEF535A580A81E7CA489181B005BBA` |
| `src/CMakeLists.txt` | `94091A66DCFF1B8F20F340D1DA07D12087310BE59364A76D03F89E99DCC4C413` |
| `tests/process/entry_factory.cpp` | `520CBA932050C62F0A3F52034F424CB09D1CD67688732EE82249796B4FCF8ADD` |
| `tests/process/entry_tests.cpp` | `D765C0CE6366730B1420C72ED0DF8829D3E73C1AA60DE061D532EB2266AC87B3` |
| `tests/process/fixture_child.cpp` | `9879DDDBA313D21B36E5C692B5419B3E7D0C5BDF598946C5CC266A8B6296CDA2` |
| `tests/process/fixture.h` | `FA436F59183F8A3EDDBC95E99ABA80FA6B21D9322F04B7F02FEA2C5676658939` |
| `tests/process/launch.cpp` | `30D56D067AC232652F594E7C98505CA3C6308268872977E20A14ABB68F181270` |
| `tests/process/launch.h` | `C73284E8BE27670C6AD9EDC0EE62CF8AC1881D5A2731DC467BE4DA5FB316218C` |

| 编号 | 修改与回归证据 |
| --- | --- |
| A-R1 | `process.EntryLifecycle.RepeatedExternalExit` 从 Widget 角色初始化事件提前退出，再于退出槽和收尾队列各触发一次。实际触发数为 3。主循环返回后由 `QEventLoop::processEvents` 调度限定收尾，窗口销毁、管理线程退出及日志关闭各一次，进程正常退出。 |
| A-R2 | `process.EntryLifecycle.BridgeConfirmationDeadline` 核对按时发布成功与失败在迟读时得到原判定、已锁定的超时不被覆盖，以及迟到发布的超时。管理线程和主线程竞争同一个原子待定状态。 `process.EntryLifecycle.LateBridgeIsDrained` 在实际桥已安装时暂挂确认，跨过 5 秒后用主线程事件释放管理线程。未建窗、零就绪记录，启动为未确认，桥解绑一次、日志完整、进程非零退出。 |
| A-R3 | 角色入口传入各自的具名 Qt 循环。Release 的正式、常规和观察映像由 `dumpbin /imports` 确认 Widget 为 `QApplication::exec`，三个后台进程为 `QCoreApplication::exec`。保留相同入口对象、Qt 模块依赖及 PDB。Widget 正式 EXE 为 222720 字节，较 008 A 基线加 202240 字节。其余三份 EXE 尺寸与首版候选相同。 |
| A-R4 | `process.EntryLifecycle.CallbackOrder` 等用例直接记录实际 Widget 的 `QObject::destroyed`，证实在 GUI 线程触发一次，介于工作线程提出释放和 GUI 确认释放之间，早于退出记录与解绑。 |
| A-R5 | `process.ProcessPrivacy.RejectInvalidLaunchDescription` 分别传入有信号的信号量、另一个真实隔离目录及无效测试前缀。三轮的保护观察映像均非零退出且未创建写者，标准输出及标准错误正向探针仍完整。合法隔离映像以继承的查询句柄确认该轮根目录身份，检查其直接父目录为系统临时目录，核对定型测试 UUID 前缀并使用事件专有操作核对停止事件。 |

构建和回归与 T03 首版采用同一工具链和目录。Debug、Release 的 `cmake --build`、`ctest -N -R '^process[.]'` 及 `ctest --test-dir .build/t02c-a-implementer -C <配置> --output-on-failure --no-tests=error` 均退出 0。双配置各发现并执行 8 个入口用例，全部通过。全量各 103/103，无失败、跳过及超时。构建、CTest 与 EXE 导入证据分别记在 `t04-r2-build-*.log`、`t04-r2-ctest-*.log` 和 `t04-r2-exec-imports.log`。本节为实施者记录，T04 独立复审及 T05 独立验证仍待执行。

### T04 二审与 A-R2 再修订

`code_review_009a` 只读复核了 `3329a94` 上清单摘要为 `50AE53720B7876164E9659A2BED35F4B80258EB3E1FA9FFD62B1CC667A526FE8` 的 27 项文件，二审结论为 `CHANGES_REQUIRED`。A-R1、A-R3、A-R4、A-R5 已关闭。A-R2 仍有竞态。管理线程若在截止前取时、截止后才发布，且 GUI 尚未裁决，原实现可按旧时间接受这次迟到发布。二审未运行构建及测试。

再修订先原子发布桥的实际安装结果，待核实时保持不可用。管理线程在发布后取时，或由 GUI 在取得该结果后取时。只有取时仍早于截止才可确认发布。超时与确认裁决同一原子状态，终态一经确认即固定。GUI 读取待定后遇到及时发布时按照更新状态裁决。

`process.EntryLifecycle.BridgeConfirmationDeadline` 在管理线程取得截止前的时间后推进逻辑时钟，期间没有 GUI 裁决，再发布成功、失败各一次，两种均为超时。另用交错回调核对 GUI 可在管理线程取时前观察已发布的结果，以及 GUI 读取待定后及时发布依然可确认。`process.EntryLifecycle.LateBridgeIsDrained` 继续用真实隔离进程确认迟到时零建窗、零就绪、桥与日志各关闭一次。

新候选仍含 27 项实施文件，较二审候选只改以下三项。清单格式沿用首版，SHA-256 为 `9F5F403CD037788CC56E8CD93D69E12742EDA8DC155C5432D0FE7DA531F7158C`，文件为 `.build/t02c-a-implementer/candidate-t04-r3-sha256.tsv`。

| 文件 | SHA-256 |
| --- | --- |
| `src/app/process/bridge_confirmation.h` | `CD0F3901F4356A84F548791367E0492982B8C3A9EFF7D65D7E09F23570EB0BA3` |
| `src/app/process/entry_host.cpp` | `B0B34D964B141F08113BF30A9647DF3E58466E2B41F0BD453B454B2DF18A3D13` |
| `tests/process/entry_tests.cpp` | `314944E6E3AEFF290B77182E8BDCA2E2D993529B99F9592C39BC8AEF93BE9016` |

Debug、Release 的构建、发现、A-R2 两例专项和全量 CTest 均退出 0。两种配置各发现并通过入口用例 8/8、A-R2 专项 2/2、全量 103/103，无失败、跳过及超时。Release 四个正式 EXE 依次为 Widget 222720、Service 218112、Receiver 217088、Watchdog 217088 字节。相对二审候选仅 Service 增加 512 字节。实际 Qt 循环导入及 CRT 核对通过。证据为同一构建目录中的 `t04-r3-build-*.log`、`t04-r3-deadline-*.log`、`t04-r3-ctest-*.log` 及 `t04-r3-exec-imports.log`。独立审查与验收见下两节。

### T04 第三轮独立代码审查

`code_review_009a` 对 `3329a94` 上 SHA-256 为 `9F5F403CD037788CC56E8CD93D69E12742EDA8DC155C5432D0FE7DA531F7158C` 的 27 项清单给出 `PASS`。已确认发布后核对上界，迟到成功和失败均不能放行，A-R2 关闭。首轮其余四项已在二审关闭。运行结果见 T05。

### T05 A 独立验收

`verify_009a` 在主工作区 `feature/client-architecture` 独立验收，结论为 `PASS`。基准为 `3329a94f63f72ef2808220a9fe0d7aeffa10fa14`，包含 004、005、006、007 和 008 A 的已交付接口。验证前后均逐项复算上节的 27 项 SHA-256，完全一致。`git status --short --branch`、`git branch -vv`、`git diff --check` 与新增实施文件的行尾检查均完成。旧版源码与测试、根构建、公共日志和 IPC 实现、设备档案及资源未受本候选改动。

以 CMake / CTest 3.24.2、Visual Studio 2022 v143 x64、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0 和 Qt 5.13.2 MSVC x64 配置新树 `.build/t02c-a-verify-7cfad62b`。默认 `zh_CN`，`BUILD_TESTING=ON`，通过 `MOTEDECK_GTEST_ARCHIVE` 使用主仓 `packages/googletest-v1.14.0.tar.gz`，SHA-256 为 `8AD598C73AD796E0D8280B082CEBD82A630D73E73CD3C70057938A6501BBA5D7`。按 M 执行 `cmake --build $build --config $mode --parallel 3 --verbose`、`ctest --test-dir $build -C $mode -N`、`-N -R '^process[.]'`、`-R '^process[.]' --output-on-failure --no-tests=error` 和全量 `--output-on-failure --no-tests=error`。Debug、Release 各发现 8 项入口及 103 项全部用例，两配置均通过入口 8/8、全量 103/103，退出码均为 0，零失败、跳过或超时。与 008 A 同配置基线逐名对照，原 95 项全部保留。证据见隔离树的 `configure.log`、`<配置>-build.log`、`<配置>-discovery.log`、`<配置>-process-discovery.log`、`<配置>-process.log`、`<配置>-full.log`。

| 范围 | 两配置实测结果 |
| --- | --- |
| A1 · AC-01、AC-02、AC-10 | `EntryLifecycle.IdleRoles` 逐一运行四个常规隔离映像。各有一个 Qt 应用、一个固定角色、一次保护安装和恢复、一次写者启动和桥绑定、一次启动、就绪、停止、清理、末条退出，退出码 0。通信未打开，正常日志完整且可独占重开，写者状态为离线。确认 Widget 用本轮 Qt 离屏插件建立一个隐藏的 880 × 660 无边框窗口，三个后台角色无窗口。四角色均按计划走无外部上下文的本地退出路径。 |
| A2 · AC-01、AC-02 | `EntryLifecycle.CallbackOrder` 核对主线程建应用、管理线程开写者和装桥、主线程初始化角色、管理线程请求释放、主线程释放、末条退出、解绑、关闭写者、应用销毁后恢复保护。常规四角色活动桥内的合成警告各有一条固定脱敏事件。`ProcessPrivacy.QtBoundary` 的四个观察映像逐个得到静默差值 1 / 0 / 1，前任保护期命中 0，最后恢复原处理器。Debug 的窄、宽 `_CRT_ERROR` 均在保护期命中后继观察器 0 次，恢复后各命中 1 次。另对同版本执行 `ctest --test-dir $build -C $mode -R '^diagnostics[.]ProcessLogs[.](Privacy\|FaultReport\|QtGuard\|QtFatalPrivacy\|DurableFaultCounts)$' --output-on-failure --no-tests=error`，005 B3 两配置均 5/5。`QtFatalPrivacy` 每配置核对 6 个异常终止和 2 个可返回对照子进程。证据见 `<配置>-005-B3.log`。 |
| A3 · AC-02、AC-10 | `ProcessPrivacy.CaptureEvidence` 在四个常规映像与四个观察映像分别验证每流两条探针。两种映像每配置各计 16 条，stdout 和 stderr 分流核对系统句柄与 CRT 路径、角色归属、精确字节数、完整 EOF、无额外字节或溢出。合成身份、令牌、路径、文本和按键标记在隔离日志和标准流均零命中。四角色的内存调试接收器均通过独立合规样本，降级未触发。 |
| A-R1 · AC-02 | `EntryLifecycle.RepeatedExternalExit` 记录三次实际外部退出触发，涵盖初始化、退出槽及收尾队列。主循环返回后收尾仍获得调度。窗口回收、管理者结束、桥和写者关闭均一次，进程退出 0。 |
| A-R2 · AC-01 | `EntryLifecycle.BridgeConfirmationDeadline` 核对成功或失败及时确认后被迟读、超时先锁定、GUI 在发布者取时前看到已发布结果，以及 GUI 初读待定期间获及时确认。发布者曾在截止前取时、直到截止后才发布时，成功、失败两种均锁为超时，且此前没有 GUI 超时裁决。`EntryLifecycle.LateBridgeIsDrained` 在真实隔离 Widget 使桥确认跨过 5 秒，进程非零退出，启动未确认、零建窗、零就绪，桥绑定与解绑各一次、日志完整并已关闭。 |
| A-R3 · AC-01、AC-10 | 检查 Widget 入口 OBJECT 的 `dumpbin /relocations`，调用定位到 `QApplication::exec`。两配置的正式、常规和观察映像用 `dumpbin /imports` 复核该 GUI 循环，三后台角色均走 `QCoreApplication::exec`。 |
| A-R4 · AC-02 | `CallbackOrder` 直接观测窗口 `QObject::destroyed`，在 GUI 线程一次，介于管理线程请求释放与主线程确认之间，并早于末条退出与桥解绑。三个后台角色的窗口销毁观察均为零。 |
| A-R5 · AC-10 | `ProcessPrivacy.RejectInvalidLaunchDescription` 逐个提交已设置信号的信号量、另一个隔离根和非法前缀。三轮均非零退出、写者启动零次、未建日志文件，两个标准流的阳性探针完整。A1–A3 的合法根、前缀和事件均通过。 |

M 的 VS 项目、实际编译与链接、PDB 及 `dumpbin /symbols`、`/dependents`、`/imports` 逐角色核对共 24 个映像。每配置三类目标共用对应入口 OBJECT，正式目标仅链接正式工厂，常规与观察目标链接测试工厂。四个观察目标各直接链接一份 005 同源保护实现的观察 OBJECT，`silentQtMessageCount` 只在观察 PDB 出现，正式静态库及常规 PDB 无该符号。正式程序无夹具、GoogleTest、测试入参或写入重定向。Debug 四角色与 `Qt5Cored.dll` 共用 `MSVCP140D.dll`、`VCRUNTIME140D.dll`、`ucrtbased.dll`，两种 CRT 注册接口均可见，Release 无调试 CRT。检查 C++ 英文源码、具名回调和清理分支，正式链接命令的清单声明 `asInvoker`。A 的运行只使用合成资料、隔离 Windows 文件和测试命名空间的写者。通信状态未打开，运行范围限于本地入口与日志。008 A 的两份中文 QM 在 Debug、Release 的 `bin/<配置>/translations` 与 `tests/<配置>/translations` 四处均与已验摘要一致，每处合计 118,418 字节。两个隔离子目录没有 X 的译本部署。见 `binary-audit.log` 和逐角色的 `*-link.log`、`*-deps.log`、`*-imports.log`。

同工具链、同语言、同配置的基线为 008 A 主仓验收树 `.build/a04-main-6307d1b4/zh_CN`。Release 链接参数包含 `/DEBUG:FULL /OPT:REF /OPT:ICF /INCREMENTAL:NO`，编译包含 `/O2 /Zi`。四个正式程序与 PDB 实测如下。Qt 预编译 `qtmain.lib` 仍出现基线 `LNK4099`，四份项目 PDB 均非空。

| 角色 | 基线 EXE 字节 | 本次 EXE 字节 | 差值字节 | 本次链接 PDB 字节 |
| --- | ---: | ---: | ---: | ---: |
| Widget | 20,480 | 222,720 | +202,240 | 4,354,048 |
| Service | 14,848 | 218,112 | +203,264 | 4,083,712 |
| Receiver | 14,336 | 217,088 | +202,752 | 4,059,136 |
| Watchdog | 14,336 | 217,088 | +202,752 | 4,059,136 |

四份 EXE 合计增加 811,008 字节，来自 009 入口及静态接入 005 的日志实现。四角色新增直接导入 `ole32.dll`、`WTSAPI32.dll`、`ADVAPI32.dll` 和既有 MSVC 运行库的 `MSVCP140.dll`，三后台还直接导入 UCRT 的 `api-ms-win-crt-string-l1-1-0.dll`。Widget 新增直接导入既有 Qt 依赖 `Qt5Gui.dll`，后台三个角色的 Qt 导入仍仅为 Core。没有新增第三方运行依赖或许可材料。实际包体、关闭测试及干净机启动分别留 001 T08、002 T13。测试映像和符号未计入运行体积。

双配置 MSVC 布局探针实测 005 `RequestRef` 为 40 字节、8 字节对齐，`QueueNode` 为 256 字节、16 字节对齐，2016 个普通槽和 32 个保留槽分别占 516,096 和 8,192 字节。006 `ValidatedRequest` 为 32 字节、8 字节对齐，按 `Diagnostic` 与前置计数的实际字段测得每诊断槽为 80 字节，64 槽共 5,120 字节。两库的类型和容量与基线一致。009 A `BridgeConfirmation` 为 16 字节、8 字节对齐，`EntryResult` 为 28 字节、4 字节对齐。A 未构造跨进程请求引用或新增队列，B、C 的请求暂存随各自验收。见 `<配置>-layout.log` 与 `<配置>-queue-layout.log`。

旧版对照使用新树内独立的 Python 3.11.15 环境和 `PySide6-Essentials==6.11.1`。在 `apps/windows/motedeck/` 设置 `PYTHONPATH` 为其 `src` 后，运行 `python -B -X utf8 -m unittest tests.test_bridge_launcher tests.test_logging_efficiency tests.test_chromecast_client_evidence`，通过 51/51，覆盖早停与重复停止、正常日志排空及详细证据开关。另跑 `tests.test_qt_settings_app.DiagnosticsShutdownOrderingTests`，通过 4/4，核对退出先锁存停止、再收回任务、最后释放 Qt 缓存。按 AGENTS.md 跑 `python -B -X utf8 -m unittest discover -s tests -t . -p 'test_chromecast*.py'`，通过 69/69。三条命令均退出 0，各自计数，Chromecast 集合与前组有重叠。旧 QML 的 880 × 660 无边框与 Qt Widgets 离屏实测一致。证据见 `legacy-comparison.log`、`legacy-window-shutdown.log`、`legacy-chromecast.log`。

本次通过 009 A 所属的 AC-01、AC-02、AC-10 第一阶段范围。B 的查询和关联、C 的登记和停收、X 的共用资源入口、第二阶段 D 矩阵、真正的生产启动器和桌面操作、正式发布及 Chromecast 实机继续由各任务验收。第三阶段语音另验。

### X01 首次联合审查与处置

2026-12-27，`review_008_009_entry` 对两侧 X01 均为 `CHANGES_REQUIRED`。首审 `spec.md / plan.md` 的 SHA-256 前 12 位为 008 的 `C223F8000961 / 194F6B379036` 及 009 的 `3635E890292F / 6525A0E889E5`。当时两侧任务记录继续追加，未锁定首审清单摘要。主仓本轮修订基准 `3329a94`，修订前 009 的 `tasks.md` 为 `CD795D9909F9`。对照 `.build/work-008b` 基准 `e2f511f` 的 B04 独立验证记录及 `t04a_design` 的 X 修订 `FA19DFB2F997 / BDA9C5BB26E6 / CC80530E227E`。真实 B04 与 T03 资料各自保留。X 仍待双方同版复审，X02 还须核对 T05 已验版本与本轮设计的一致性。

| 首审意见 | 本轮 009 处置与复审范围 |
| --- | --- |
| X-R1 · 真实取值异常与代理交付异常 | AC-11、方案第 7 节与 VX。分开判定语言回退、工作回收、清理和启动。核对交付失败时的三种通知顺序、终态、005 记录和进程退出码。 |
| X-R2 · 宿主原有同步接口及取消 | 第 7 节列出一次准备、异步待定、管理线程取槽条件和双重准入。覆盖受理后即停、主循环与收尾、任务和通知交界、同步安装重入、已取消会话的真实回收。 |
| X-R3 · 夹具和消歧证据 | 仅 Widget、Service 提供专用链接工厂。真实启动与合成夹具分开，核对真实读取、交付前注入、索引随快照移交、独立正确值、受限观察与构建隔离。 |

`review_008_009_entry` 对 X-R1 至 X-R3 的双方修订版独立复审，008 与 009 均为 `PASS`。受审 `spec.md / plan.md / tasks.md` 的 SHA-256 前 12 位为 009 主仓的 `EDF2367F9CCA / B281C1206377 / D117BBF0701B` 与 008 副本的 `FA19DFB2F997 / BDA9C5BB26E6 / CC80530E227E`。X02 须等待 009 A 的 T05 独立验证，接手时核对已验收 A 实物与受审接入点。X02 未开始。

### X02 实施及自查

共用候选位于 detached 工作树 `.build/work-entry-x`，基准 `5105d46c56ee3b4ac01e556f29c5c03fe98785f9`。X01 双方已同版通过，008 B04 来源为 `.build/work-008b`，009 A 的 T05 清单 27 份文件逐一匹配基准。受审接点与实物一致。候选 `.build/x-review/` 留存逐文件 SHA-256、两处分步 CMake 补丁、产物导入和交审清单。见 [008 同版 X02](../008-ui-resources/tasks.md#x02-实施及自查)。

使用 Windows x64、VS 2022 v143、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、Qt 5.13.2 MSVC x64、CMake/CTest 3.24.2 和固定 GoogleTest v1.14.0 归档。分别配置 `.build/x-zh_CN` 和 `.build/x-en`。两语言各 Debug、Release 构建、显式翻译检查、发现列表及 CTest 均退出 0。四组各发现并通过 115/115，其中流程 11/11、新增 VX 3/3、资源和 UI 12/12，无失败、跳过或超时。T05 的原 103 个发现名称均保留。构建、发现及各组日志见候选内 `.build/x-logs/`。

| 用例 | 实施者自查证据 |
| --- | --- |
| `SharedStartup` | 常规及保护观察映像均先有效保护和 Qt 桥，再创建唯一翻译会话。中文两角色分别通过就绪先到、回收先到及正常组，单一条件到达时角色初始化和上下文均为零。两个条件到齐后各初始化一次，本地就绪成功，退出 0。英文零任务和回收。Receiver、Watchdog 零会话。实际窗口销毁先于译者卸载。 |
| `EarlyStop` | 中文两角色各验证受理后未启动、实际读取中，分别由原主循环和外部提前返回后的收尾路径完成。受控阻塞放行前取得应用线程独立回执。另测循环交接、已读未交付、回收先到、转送先到以及 Qt 安装内同步停止。英文在会话首次轮询前取消。全部零初始化、零上下文、零本地就绪，启动 `NotApplicable`、清理 `Succeeded`、系统退出 0。 |
| `LoaderOutcomes` | 提交前失败、启动抛出、无效与延迟 future 按 `WorkerStart` 结算，延迟函数零次执行。真实 `get` 抛出用 `ReadException` 正常交付，单文件缺失保留分项结果。三类代理交付失败次序均无角色初始化及业务，保留启动 `Failed` 或先锁存的 `NotApplicable`，清理 `Failed`。关闭后日志为 `process.cleanup/failed`，阶段 `cleanup`，原因为 `unavailable`，及 `process.exit/failed`。系统实际退出 1。合成消歧经实际槽及原注册器验证四份 QM，`BadEntry` 与英文回退相符。 |

在两语言两配置检查 48 个正式、常规和保护映像的导入、PDB、入口循环及工厂归属。Widget 使用 Widgets，Service、Receiver、Watchdog 的 Qt 直接导入仅 Core。Receiver 和 Watchdog 的 PDB 没有翻译工厂，正式程序 PDB 没有测试工厂或保护观察实现。中文 `bin`、`tests` 和两个测试子目录均有同一份已验应用 QM 与 Qt QM，共 118,418 字节。英文对应目录无部署。关闭测试时的单目标构建复核两语言部署。

Release 以 T05 中文验收产物和同工具链重建的 `5105d46` 英文基线对照。Widget 和 Service 中文分别为 313,344 和 308,736 字节，各增加 90,624。英文分别为 305,664 和 301,056 字节，各增加 82,944。Receiver 和 Watchdog 两语言均为 219,136 字节，各增加 2,048，来自共享宿主，Qt 导入和翻译链接边界保持。Release 的四份 PDB 均生成。Qt 预编译启动库仍有基线的 `LNK4099`。

本节为实施者自查。X03 与 X04 待独立执行。正式应用启动及实机操作仍归对应验收任务。

### X03 首审与实施修订

`code_review_entry_x` 对基准 `5105d46c56ee`、清单 SHA-256 `EFB05E3B94AF01A9BAA30A15851BA39110CC609E7402CBF032CE74EBCFCC4644` 的联合候选给出 `CHANGES_REQUIRED`。以下两项只修复既有 VX 约定的证据。首审清单与 X02 自查保留，修订版使用候选中的 `.build/x-review/candidate-x03-r1-sha256.tsv`。

| 首审发现 | 实施修订及断言 |
| --- | --- |
| `SharedStartup` 与 `FailedReadyFirst` 可能由夹具计时回调先放行，缺少等待回收时的真实准入判断。 | 宿主实际判定资源已就绪且仍须等槽回收时发布一次应用线程回执。夹具在工作端仍扣住回收的情况下等到这条回执，核对零初始化和零上下文，然后放行。逐项比较就绪转送、真实判断、放行及回收的次序。 |
| `FailedReclaimFirst` 只在取消调用栈里对清空的槽尝试转送。 | 夹具保留已收到的真实就绪，停止时撤销其转送资格。完成停止后，由独立 Qt 投递取出该次就绪并拒绝转送。宿主在后续应用线程调度释放资源。核对收回失败、停止、独立尝试、会话析构和资源释放的顺序，以及零转送、零初始化、零上下文、清理失败日志与系统退出 1。 |

中文 Release 的进程组及额外复跑各出现一次旧父夹具的 `jobEmpty=false`，其余进程结果和清理断言通过。旧夹具在关闭已退出进程的父端句柄前只读取一次作业计数。按方案第 6 节的原有预算，父夹具先取已确认的退出码与结果，释放本轮进程和线程句柄，再等待实际的作业计数归零。截止仍有成员或查询失败继续判失败。首轮反例保留在 `.build/x03-r1-logs/`，最终回归单列于 `.build/x03-r1-final-logs/`。[Microsoft 作业计数说明](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-jobobject_basic_accounting_information)

修订只改宿主观察点、释放调度和隔离测试。规格、方案、008 B04 资源库和正式部署输入均沿用已审版本。复审所需的版本及运行证据见候选 `.build/x-review/REVIEW-X03-R1.md`。独立复审与 X04 待执行。

### 逐项验收

各项按下表在对应列追加测试名或操作、实际命令、环境、版本、期望与实测计数、退出码、结论、未通过原因及脱敏证据位置。M 每轮执行。B 覆盖 B 的端点，C 重验全部端点。第一阶段需 A、B、C 各自必需证据齐备才可交接 T02c。第二阶段实测前不关闭 009。

| AC | 第一阶段 · Debug 与 Release | 第二阶段 · 边界与回归 |
| --- | --- | --- |
| AC-01 | [T05](#t05-a-独立验收) `PASS`。M、A1、A2、A-R2、A-R3 双配置通过。 | D1 待验证 |
| AC-02 | [T05](#t05-a-独立验收) `PASS`。A1–A3、A-R1、A-R4 及同版 005 B3 双配置通过。 | D1、D4 待验证 |
| AC-03 | B1、B4、C3 待验证 | D2 待验证 |
| AC-04 | B1、C1 待验证 | D2、D4 待验证 |
| AC-05 | B2、B3、B5、B6、C3、C4（复用 A2、A3 的捕获）待验证 | D1、D2、D3、D4 待验证 |
| AC-06 | C1 待验证 | D2、D4 待验证 |
| AC-07 | C2 待验证 | D3 待验证 |
| AC-08 | C3 待验证 | D3、D4 待验证 |
| AC-09 | B1、B3、B5、C3 待验证 | D1、D2、D4 待验证 |
| AC-10 | [T05](#t05-a-独立验收) 的 A 范围 `PASS`。M、A1、A-R3、A-R5 双配置通过，构建独立性、旧版对照和产物已核对。[X04](#x04-独立隔离验收) 的 M、A、VX 及单目标发布构建通过，已完成[主工作区复测](#009-x-主工作区正式集成回归)。B1、C1–C3 待验证。 | M、D1–D4 待验证 |
| AC-11 | [X04](#x04-独立隔离验收) 与 [主仓集成回归](#009-x-主工作区正式集成回归) 均通过 | D1 相交路径按第二阶段再复测 |

**验收界限。** 第一阶段四个真实进程使用与正式目标相同的入口对象，并装配测试工厂。生产程序的正式启动和桌面交互由 002 T04c、T11 待实测。Chromecast 实机、普通按键、输入释放和恢复由 002 T05–T08、T10–T11 及第二阶段相应任务待实测。第三阶段语音另验。

### X03 修订版独立复审

`code_review_entry_x` 对基准 `5105d46c56ee3b4ac01e556f29c5c03fe98785f9` 的 45 项修订候选给出 `PASS`。`.build/x-review/candidate-x03-r1-sha256.tsv` 的 SHA-256 为 `5B5934C1EC12137081576B6F861E77B351487A31D4B7D82FA01E2E70EBA51543`。独立复审核对 X-R1 至 X-R3、宿主真实准入判断、失败后的独立迟到转送及实际作业排空。首审意见和实施修订留存。

### X04 独立隔离验收

2026-12-27，`verify_entry_x` 独立验证同一版本，AC-01、AC-02、AC-10 的交叉回归与 AC-11 隔离结论均为 `PASS`。验证前后核对 45 项摘要和全部改动路径，23 项 B04 原样文件与来源匹配。009 受审规格、方案的摘要前 12 位为 `EDF2367F9CCA / B281C1206377`。工具链为 Windows x64、VS 2022 v143、MSVC 19.44.35214.0、SDK 10.0.26100.0、CMake/CTest 3.24.2、Qt 5.13.2 MSVC x64、GoogleTest 1.14.0 固定归档。命令及证据相对候选内 `.build/x04/`。

| 检查 | 实际命令及结果 |
| --- | --- |
| M、VX、上游回归 | 分别以 `cmake -S . -B <新树> -G "Visual Studio 17 2022" -A x64 -T v143` 配置两树，固定 Qt 前缀、GoogleTest 归档和 `BUILD_TESTING=ON`，仅英文树传 `-DMOTEDECK_DEFAULT_LANGUAGE=en`。各组执行 `cmake --build <树> --config <配置> --parallel 6 --verbose` 及同配置 `--target motedeck_check_translations`，用 `ctest --test-dir <树> -C <配置> -N` 查发现并对入口组追加 `-R '^process[.]'`。按组、VX、K/P、005 B3 与全量执行 CTest，带 `--output-on-failure --no-tests=error`。四组全量各 115/115，由 core 23、buttons 1、diagnostics 22、config 46、resources 9、ui 3、process 11 组成；VX 各 3/3、K/P 各 5/5、005 B3 各 5/5、显式检查各 17 条。原 103 个测试名全部保留。命令均退出 0，无跳过、超时或失败。中文 Release 的 `SharedStartup`、`LoaderOutcomes` 用 `--repeat until-fail:6` 复跑共 12 次，全部通过。 |
| A1–A3、A-R1–A-R5 | 四角色的空闲、回调、重复外部退出、桥确认截止与迟到清理通过。真实 Widget 窗口为 GUI 线程隐藏的 880 × 660 无边框窗口，`QObject::destroyed` 在清理前实际触发，后台零窗口。三种非法描述非零退出且零写者，正向输出探针仍完整。常规、观察映像每类各 16 个探针，stdout 和 stderr 独立检查归属、字节和 EOF，合成隐私标记零泄漏。静默差值 1/0/1，前任处理器恢复，Debug 窄宽 CRT 钩子成对恢复。同版 005 B3 的异常终止与可返回对照均通过。证据见 `*-process.log`、`*-005-B3.log`。 |
| `SharedStartup` · 每配置中文 14 个、英文 6 个子进程 | Widget、Service 常规与观察映像均先保护及绑桥，再各建一次真实会话。中文 Widget 依次读标准和应用，Service 仅读应用，均实际 `launch/get` 各一次。就绪先到时顺序为实际 `ready`、转送、宿主等待回收判断、检查零准入、放行、回收；回收先到时顺序为回收、检查零准入、转送。两条件齐备后才初始化和就绪各一次，实际窗口销毁先于卸载。英文零槽、零读、零回收，Receiver、Watchdog 零会话。`EntryResult` 启动和清理均 `Succeeded`，实际退出 0。 |
| `EarlyStop` · 每配置中文 18 个、英文 2 个子进程 | 已受理未启动和真实读取中各走原循环及外部提前返回后的收尾循环。工作端放行前应用线程完成停止及独立回执。覆盖循环交接、读完未交付、回收先到、转送先到、安装中同步停止。已终结结果保留，其余一次取消。英文初轮询前停止且零工作。全部零建窗、自检、本地就绪、上下文或业务；回收后才析构会话、确认清理、解绑和关闭写者。启动 `NotApplicable`、清理 `Succeeded`、实际退出 0。 |
| `LoaderOutcomes` · 正常交付 | 各中文配置 Widget 7 个、Service 10 个子进程。提交拒绝零受理、启动、取值、回收。启动抛出、无效及 `deferred` 各一次启动尝试、零 `get`、零延迟执行、结果 `WorkerStart`。真实 `get` 抛出正常交付 `ReadException`。单文件失败保留可用应用译本或撤销已装的标准译本。正常交付后成功回收、资源就绪、初始化、本地就绪各一次，启动及清理均 `Succeeded`、实际退出 0。四份合成 QM 只由隔离 Service 装配。各英文配置两个子进程验证主动英文、零槽及零工作。 |
| `LoaderOutcomes` · 代理交付故障 | 各配置中文 8 个子进程在真实 `get` 后、`set_value` 前注入异常。失败先锁存，释放 promise 后仅发布与消费一次失败回收。先见代理异常时为 `ReadException`、一次资源 `ready` 和转送，宿主检查仍待回收，启动 `Failed`。宿主先见失败回收时先停止并撤销转送，独立排队迟到尝试在析构前被拒，零转送，启动 `Failed`。应用先停有读取中和失败已锁存未回收两种，前者只取消，后者保留已终结结果，启动均 `NotApplicable`。各轮零初始化、就绪、上下文或业务，清理 `Failed`。已关闭日志为 `process.cleanup/failed`、`stage=cleanup`、`reason=unavailable` 和 `process.exit/failed`。受控 Qt 退出码为 0，MSVC 实际进程退出 1，作业无残留。 |

M 审计 48 个正式、常规和保护观察映像。生成项目及编译、链接日志证明同一角色共享入口 OBJECT。正式目标装配正式工厂，隔离工厂限于测试；保护观察 OBJECT 与 `silentQtMessageCount` 仅在观察映像。`dumpbin /relocations` 及 `/imports` 证实 Widget 经 `QApplication::exec`，三个后台角色经 `QCoreApplication::exec`。`dumpbin /dependents` 核对后台仅 Qt Core，Debug 与 Qt 共用动态调试 CRT，Release 无调试 CRT。四正式程序均为 `asInvoker`，Release 使用 `/O2 /Zi /DEBUG:FULL /OPT:REF /OPT:ICF /INCREMENTAL:NO`。以 009 T05 中文产物及同工具链重建的 `5105d46` 英文产物为基线。四角色无新增直接导入，增量来自共用入口及静态翻译适配。Release 仍有 Qt 启动库的基线 `LNK4099`，四个产品 PDB 均非空。参见 `binary/images.tsv`、同目录实际导入、重定位及清单。

| 语言 | 角色 | 基线 EXE 字节 | 本次 EXE 字节 | 差值字节 | 本次 PDB 字节 |
| --- | --- | ---: | ---: | ---: | ---: |
| zh_CN | Widget | 222,720 | 314,368 | +91,648 | 5,885,952 |
| zh_CN | Service | 218,112 | 309,248 | +91,136 | 5,607,424 |
| zh_CN | Receiver | 217,088 | 219,136 | +2,048 | 4,075,520 |
| zh_CN | Watchdog | 217,088 | 219,136 | +2,048 | 4,083,712 |
| en | Widget | 222,720 | 307,200 | +84,480 | 5,853,184 |
| en | Service | 218,112 | 301,056 | +82,944 | 5,566,464 |
| en | Receiver | 217,088 | 219,136 | +2,048 | 4,083,712 |
| en | Watchdog | 217,088 | 219,136 | +2,048 | 4,083,712 |

四正式程序合计分别增加 186,880 字节（中文）和 171,520 字节（英文）。中文两份共享 QM 合计 118,418 字节，与基线相同；英文无运行译本部署。测试映像与符号未计入运行体积。四棵独立 `BUILD_TESTING=OFF` 新树分别单建两语言的 Widget、Service，两配置的首建、重建、部署及显式校验均通过，未获取或链接 GoogleTest。部署及合成翻译回归见 [008 X04](../008-ui-resources/tasks.md#x04-独立隔离验收)。

独立布局探针确认 Debug、Release 的 005 `RequestRef` 为 40 字节、8 字节对齐，`QueueNode` 为 256 字节、16 字节对齐，普通和保留槽分别占 516,096 和 8,192 字节。006 `ValidatedRequest` 为 32 字节、8 字节对齐，64 个诊断槽合计 5,120 字节。009 `BridgeConfirmation` 为 16 字节、8 字节对齐，`EntryResult` 为 28 字节、4 字节对齐，与 T05 一致。沿用独立 Python 3.11.15、PySide6-Essentials 6.11.1 环境重跑旧版桥和日志对照、`DiagnosticsShutdownOrderingTests`、Chromecast unittest 发现，分别通过 51/51、4/4、69/69，均退出 0。证据见 `*-layout.log`、`*-queue-layout.log` 和 `legacy-*.log`。

主仓同步核对与正式集成回归待执行。009 B/C、第二阶段 D、008 I01/I02 与真实 UNC、干净机与完整发布、正式启动器和桌面操作、Chromecast 实机及语音继续在所属任务验收。

### 主工作区同步与提交边界

同步基准为 `feature/client-architecture` 的 `6fb7549`，包含已交付的 007 F 和 012 A。接入 X04 已验的 45 项，保留独立复审和隔离验收原文。除本页和 008 任务清单追加同步记录外，非共享 CMake 文件按验收版本原样接入。两处分步 CMake 接线保留当前基准的发现库、发现测试和实体键分配测试。

文档、008 B 的翻译库及资源测试、X 的生产共用入口分开交付。008 B-only 可在本基准上单独构建及验证库与测试。X 要求先有 B 库，在包含 B 步的基准上独立提交入口适配和测试。X04 验证的是已装配这两步的入口。主仓的独立复核与正式全量回归另行记录。见 [008 同步记录](../008-ui-resources/tasks.md#主工作区同步与提交边界)。

### 009 X 主工作区正式集成回归

2026-12-27，`verify_entry_x` 在 `feature/client-architecture` 的 `6fb7549` 上独立验收，`code_review_entry_x` 的同步复核为 `PASS`。同版 `.build/xm6/synchronized-sha256.tsv` 摘要为 `9536637C4F12F08335E1164C742548A67E47914D22102FEC3124B3AA034F93B3`。验前、验后逐一核对 45 项同步文件和 13 个既有改动，两个共用 CMake 均保留 007 F 和 012 A。AC-11 及 AC-01、AC-02、AC-10 的实际入口交叉回归均通过，X 结论为 `PASS`。证据位于 `.build/xm6-verify/`。

| 主仓验证 | 实测 |
| --- | --- |
| M、A、VX · 双语双配置 | 在 `x/zh_CN`、`x/en` 配置独立 VS 2022 x64 v143 树，指定固定 Qt 5.13.2 MSVC x64 和 GoogleTest 1.14.0，中文用缺省，英文显式 `-DMOTEDECK_DEFAULT_LANGUAGE=en`。各运行 `cmake --build <树> --config <配置> --parallel 4 --verbose`、`--target motedeck_check_translations`、`ctest --test-dir <树> -C <配置> -N` 及分组、全量 CTest（`--output-on-failure --no-tests=error`）。四组合各通过 129/129，本地进程 11/11、VX 3/3、005 B3 5/5、K/P 5/5、资源和 UI 12/12、配置 50/50、发现 10/10，显式校验各 17 条。无跳过、超时或失败。保留 012 A 的 117 个测试名，且相对 B-only 的 126 个用例恰新增三个 VX 用例。 |
| 主仓 VX 的正常与早停 | `SharedStartup` 复核先桥后会话、中文 Widget 读取两份而 Service 仅读应用、英文零读和后台零会话。两种到达次序均先验证零准入再放行，双条件后才一次初始化和本地就绪，消费者销毁先于译者卸载。`EarlyStop` 复核受理未启动、读取在途、外部返回及收尾、安装重入和通知交界，独立回执在放行前到达。无迟到初始化和业务，收回后清理，启动 `NotApplicable`、清理 `Succeeded`、实际退出 0。 |
| 主仓 VX 的异常与消歧 | `LoaderOutcomes` 区分 `WorkerStart`、真实 `get` 抛出后正常交付的 `ReadException`、单文件失败以及代理交付失败。正常交付只初始化一次、实际退出 0。代理失败的三类通知顺序均无角色准入，先应用停则启动 `NotApplicable`，其余为 `Failed`。清理 `Failed`、`process.cleanup/failed` 的 `stage=cleanup`、`reason=unavailable`、`process.exit/failed`，实际退出 1。失败回收先到后独立迟到转送在析构前被拒绝。Service 合成 QM 经真实槽与注册器核对双向缺键、兄弟项和 `BadEntry`。每个顺序的计数、线程和关闭条件沿用 [X04](#x04-独立隔离验收) 同一断言。中文 Release 额外对 `SharedStartup` 与 `LoaderOutcomes` 各重复六轮，全部通过。 |
| 入口、导入、部署及旧版对照 | 48 个正式、常规、观察映像复核入口 OBJECT、正式和隔离工厂、观察符号、Widget 实际 `QApplication::exec`、三个后台的 `QCoreApplication::exec`、Debug 动态 CRT、Release 无调试 CRT、`asInvoker` 及 PDB。005 B3、精确双标准流、真实窗口销毁和排空均通过。MSVC Debug/Release 布局与 T05 相同。旧版合成对照仍分别通过 51/51、4/4、69/69。参见 `x/binary/`、`layout/`、`single/`。 |

以下发布差额从同工具链重建的 `6fb7549` 两语言基线，逐一比较 B-only 和主仓 X 的四份正式 Release EXE。同角色直接 DLL 导入列表保持一致，后台 Qt 依赖仅 Core。符号、测试映像和构建工具另计。Qt 启动库仍报告既有 `LNK4099`，项目 PDB 均非空。证据见 `audit/release.tsv` 和 `x/binary/images.tsv`。

| 语言 | 角色 | 基线 EXE 字节 | B-only EXE 字节 | X EXE 字节 | B 较基线 | X 较 B |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| zh_CN | Widget | 222,720 | 222,720 | 314,368 | 0 | +91,648 |
| zh_CN | Service | 218,112 | 218,112 | 309,248 | 0 | +91,136 |
| zh_CN | Receiver | 217,088 | 217,088 | 219,136 | 0 | +2,048 |
| zh_CN | Watchdog | 217,088 | 217,088 | 219,136 | 0 | +2,048 |
| en | Widget | 222,720 | 222,720 | 307,200 | 0 | +84,480 |
| en | Service | 218,112 | 218,112 | 301,056 | 0 | +82,944 |
| en | Receiver | 217,088 | 217,088 | 219,136 | 0 | +2,048 |
| en | Watchdog | 217,088 | 217,088 | 219,136 | 0 | +2,048 |

四角色合计，B-only 较基线为中文 0 字节、英文 0 字节，X 较 B-only 增加中文 +186,880 字节、英文 +171,520 字节。中文两份共享运行 QM 合计 118,418 字节且摘要与基线一致，英文无运行译本部署。B 的独立验证及 V1/V2/V2-R 证据见 [008 B 主工作区独立回归](../008-ui-resources/tasks.md#008-b-主工作区独立回归)。

009 B/C 的查询、关联和接收停收，第二阶段 D，008 的真实 UNC、资源日志、桌面及原生托盘，正式启动器、Chromecast 实机、完整发布及干净机、第三阶段语音仍按所属任务验收。
