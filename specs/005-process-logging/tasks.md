# 005 · 诊断任务与验收记录

按[规格](spec.md)、[方案](plan.md)及 [002 审查顺序](../002-client-architecture/plan.md)执行，承接 [002 T02a](../002-client-architecture/tasks.md) 和 [001 T02](../001-client-conventions/tasks.md)。本页任务编号仅属 005。各轮版本、状态和结论见[独立审查与验收记录](#独立审查与验收记录)。

## 第一阶段 · 诊断库和正常检查

主代理只负责调度和管理。原始设计和独立方案审查分别由两位 `gpt-6.3-astra xhigh` 承担。实施、全新独立代码审查、独立验证分别由三位不同的 `gpt-6.2-sol xhigh` 承担。五个岗位互不兼任，均为默认速度。沿用 [004 清单](../004-build-skeleton/tasks.md) 的顺序，T02–T06 是同一模块的交付步骤。各步检查只核对当步可用的产物及接口，不要求后续测试、目标或接线已经存在。实施者自查不能作为验收结果。只有 T07 通过后才由 T08 在已审版本开始 A、B 的独立验证。C、D 按所属任务另行审查与验证。

- [x] T01 · AC-01 至 AC-09 · 前置为 [004 角色与目标契约](../004-build-skeleton/plan.md)定稿及 005 三份文档齐备。独立审查本项范围、001、002、004、006 边界、隐私表、权限、异常、导出和分期方法。记录版本与意见。当前版本获得 `PASS` 且 002 T01 工程交付已独立验证后方可实施。
- [x] T01a · AC-04、AC-05、AC-07、AC-08 · 前置为第二轮独立方案通过、实施反馈和本轮三份文档修订。独立复核方案第 1、3、4.2 节的旧会话证据和内部收据，以及 B2、B4、C1、C3、C4 的断言。通过后再实施 T03–T06 的受影响部分，其余部分沿用已审约定。
- [x] T01b · AC-01 至 AC-09 · 依赖 T07 首轮意见和 005 第四轮三份文档。独立复审第 1–5 节、B、C 新断言及 009 A 入口契约，核对 Qt 5.13.2、调试 CRT、所有权、故障计数、同源刷新和取消。记录各部分获审版本，未通过的部分不得开工。
- [x] T01c · AC-01、AC-03、AC-05、AC-09 · 依赖 T07 首轮遗漏配对案例及 005、[006](../006-local-ipc/tasks.md)、[009](../009-process-integration/tasks.md) 各自修订。先在三份规格核对 v2、编号大小和来源、回显、全零哨兵、缺失和歧义、字段及测试，再由相应独立审查人核实一致版本并记录。该项只依赖设计通过，不依赖下游代码。T06b 实施前须 T01b、T01c 均通过。
- [x] T01d · AC-05 至 AC-08 · 依赖 T07 二审意见及 005 第五轮三份文档。独立复审第 1、4.1–4.3 节与 B5，核对探查的作废状态到达屏障提交点、来源自动发布、断写判据、异常退路及目标预检优先级。记录受审版本和结论，通过后才能实施 T06f–T06j。保持第四轮 T01b、T01c 已通过的其余范围。
- [x] T02 · AC-01、AC-02、AC-03、AC-09 · 依赖 T01。修改 `src/CMakeLists.txt`，新增 `src/common/diagnostics/` 的 common 静态库、事件表、受控序列化与平台接口，对应契约测试放 `tests/diagnostics/`。对照方案第 1、2 节核对字段、方向、整数类型、无自由文本、依赖方向及已列源文件，交付可编译的库，未交付的测试入口不提前纳入 CMake。
- [x] T03 · AC-03 至 AC-06、AC-09 · 依赖 T02，旧组判定另依赖 T01a。将 `src/platform/windows/diagnostics/` 适配源和系统库加入 `src/CMakeLists.txt` 的 windows 目标，交付会话、互斥、句柄、原子队列、文件、取消与调试后端。附 `tests/diagnostics/` 可控平台替身。核对平台工厂、单写者、固定槽位及失败返回。`windows_session` 保留两轮定向结果供比较，测试能分别控制定向查询、枚举和写权结果。无业务回调、用户路径注入或额外常驻文件即可交付。
- [x] T04 · AC-01 至 AC-06 · 依赖 T02、T03。在 common、`src/CMakeLists.txt` 和对应测试源中交付 `ProcessLog`、`EventSink`、Qt 桥、详细开关、队列与屏障、限流、轮转、降级和关闭。对照方案第 3 节逐项核对所有权、封口和注销顺序、容量、计数与失败恢复。确认热路径不等待和屏障无悬空引用，不要求已有 ZIP 或测试进程。
- [x] T05 · AC-02 至 AC-08 · 依赖 T03、T04。修改 `src/common/diagnostics/`、`src/platform/windows/diagnostics/`、`src/CMakeLists.txt` 及 `tests/diagnostics/`，交付 `LogReader`、故障组与轮转保留块、同一写者的快照接线、受控 ZIP 编码及 Windows 发布和取消。按方案第 4 节核对状态优先级、计数、上限、句柄和清理。确认各出口共用白名单、保留块不会递归生成日志，临时和发布阶段可区分。
- [x] T05a · AC-05、AC-07、AC-08 · 依赖 T01a。随 T04 在 `src/common/diagnostics/` 交付内部刷新接口、屏障票据和写线程收据，随 T05 将协调器与读取器接通。对照方案第 4.2 节核对可见性、同一控制块、超时和身份变化分支。公开四态不变，无新通道或对外标识，票据和回执分别可测。B4 的匹配用例随 T06 交付。
- [x] T06 · AC-01 至 AC-09 · 依赖 T02–T05 及 T05a。修改 `tests/CMakeLists.txt` 和 `tests/diagnostics/`，合并独立角色子进程、替身、合成隐私样本、期望表、独立 ZIP 读取和 B 的完整正常用例。核对测试注册、隔离与各断言。提交待审版本清单，含基准提交、所有新增和修改的相对路径、逐文件内容摘要、依赖与构建变更、测试范围和未测项。确认无四入口、旧工程或真实输入改动后交审。
T02–T06 已勾选项仅为首版实施交付，保留原版清单与实际自查记录。下列各项针对 T07 首轮退回版本，需另交付并独立审查。

- [x] T06a · AC-03、AC-05、AC-09 · 依赖 T01b。修改 `src/common/diagnostics/`、`src/platform/windows/diagnostics/` 与 `tests/diagnostics/`，按需更新所属源及测试 CMake 列表。交付一次性 Qt 保护与绑定、CRT 保护、构造失败返回、明确关闭与销毁所有者。对照第 1–3 节及 B2、B3 核对所有调用路径和子进程探针。无重入、未经确认的安装、阻塞式 GUI 销毁或缺少阳性观察的自查结论才可交审。
- [x] T06b · AC-01、AC-03、AC-09 · 依赖 T01b、T01c。只在 common 事件、编码、请求配对、故障报告及诊断测试中交付完整引用和关联失败事件。核对 B1 用例、2048 字节上限及无 IPC 依赖，确认不同编号的残余本地对不能拼接。006 协议与 009 入口接线由各自模块实施。
- [x] T06c · AC-02、AC-03、AC-05、AC-06 · 依赖 T01b。在 common 的写者、故障组、保留块、编码、快照与诊断测试中交付分组绝对计数、显式固定项、截断和有界签名。核对 B3 的屏障前后与回读、C2 的恢复设计，逐项可从持久化记录重建并区分已知缺失才可交付。
- [x] T06d · AC-04 至 AC-08 · 依赖 T01b、T06a 的生命周期契约。在 common、Windows 诊断后端及对应测试中交付同源身份和读取句柄、共享截止点和可回收探查、目标边界与提交点取消。以 B4 核对真实收据及同源正常路径，以 C3、C4 逐项核对保护分支，不添加远程刷新通道。
- [x] T06e · AC-01 至 AC-09 · 依赖 T06a–T06d 及完整 T07 代码问题单处理。在本清单追加逐条处理、未决项、受影响文件、实施自查和新 T06 完整版本。按 T06 原规则核对 A、B 的实现及可发现性，保护逻辑按 C、D 列出后续验证边界。保留独立代码审查人发给实施者的其余意见，四类设计问题不能替代完整问题单。
以下仅处理 T07 二审的五个反例，均在第一阶段交付。T06e 清单和自查作为返工前基线保留。

- [x] T06f · AC-05、AC-07、AC-08 · 依赖 T01d。在 `src/common/diagnostics/` 的刷新协调器、探查和写者及 `tests/diagnostics/` 的包装器中交付同一 SnapshotFlushContext 及原子作废、发布次序。以 B5 的提交前后对照核对真实标记数和代次，公开四态及通道不变，旧操作不能消耗下一代或确认新操作。
- [x] T06g · AC-05、AC-06、AC-07 · 依赖 T01d。修改 common 写线程、写者状态及诊断测试，交付失权撤销和成功重开即发布的来源。按 B5 在不调用公开 flush 时检查恢复后的第一份快照。实际来源匹配、能取得新屏障的 Incomplete 收据才可交付。
- [x] T06h · AC-06 · 依赖 T01d。在 common 写者恢复、必要的行解析及诊断测试中保留原始行边界，区分非法完整行与能证明的中断保留块。按 B5 对照两槽字节与截短调用，污染原件无变动、合法恢复路径仍可用才可交付。
- [x] T06i · AC-05、AC-07 · 依赖 T01d、T06f 的探查上下文。修改 common 探查任务、结果交付和诊断测试，提供不复制动态身份的异常退路。以 B5 检查在线状态、空结果、任务唤醒及后续可用性。异常不得越过线程边界或阻止回收。
- [x] T06j · AC-08 · 依赖 T01d。修改 common 导出入口、必要的 Windows 诊断路径校验及对应测试。交付独立的纯语法校验和第 4.3 节预检顺序，按 B5 逐项核对结果、phase 和零文件副作用。
- [x] T06k · AC-01 至 AC-09 · 依赖 T06f–T06j。按 T06 规则在本清单另附五项处理、B5 测试名和实施自查、未测项、完整版本及摘要。逐一对照 T07 二审，核实未改变 T01c 已批准的公共约定后交第三轮代码审查，不能覆盖 T06、T06e 的原记录。
- [x] T07 · AC-01 至 AC-09 · 首审依赖 T06，二审依赖 T06e，三审依赖 T06k 和本版独立设计通过。由全新的独立代码审查人核对版本清单、CMake、源文件、接口及全部测试。对照 A、B 和 C 的保护逻辑审查所有权、隐私、取消、资源与发布边界。第四轮 `PASS`，三审问题关闭，详见[审查记录](#独立审查与验收记录)。
- [x] T08 · AC-01 至 AC-09 · 依赖 T07。第三位独立 Sol 核实提交及全部文件与 T07 通过的版本一致。[独立 A、B 验收](#t08-独立验收证据)在 Debug、Release 各通过 27/27，含 B5 定向回归。已回填 001 T02 和 002 T02a 的第一阶段记录。

## 接入、第二阶段与语音

- [ ] T09 · AC-01 至 AC-03、AC-05、AC-07、AC-09 · 依赖 T08 及 [006](../006-local-ipc/spec.md)的实际通信交付，分别由 002 T02c、T03–T10、T11 负责。在对应规格中接入四入口、合法请求引用、设置、资源、设备、按键、停止、恢复和设备页导出。按 D 分录真实程序、离屏、桌面与实机结果。只完成 T02a 时本项仍待验证。
- [ ] T10 · AC-01 至 AC-08 · 依赖 T08、T09。由 002 T13、001 T11 在隔离环境新增 C1–C4 的扩展 GoogleTest 与可控故障夹具。按 A 跑双配置并发轮转、故障与恢复，复查普通日志、报告、调试记录和解包内容。缺陷逐项先登记复现和 AC，再按规格、方案、任务、实现、独立审查与独立验证顺序修复，原用例与 A、B、D 全部回归。未解决项不勾选。
- [ ] T11 · AC-09 · 依赖 T09 及 001 T08 的发布候选。在发布任务的干净 Release 清单上对照接线前后的新增文件、传递依赖、字节差和许可，复查无测试、符号和额外诊断运行库随包分发。记录未安装开发工具的环境结果。

第三阶段由 001 T09 和 002 T09、T12 在语音规格中扩展事件表、合成隐私用例和实测记录。此前不得用语音服务、设备录音或真实识别文本测试 005。上述 T09–T11 不阻塞 T02a 的第一阶段交付，也不能用本项库级结果直接判定 002 AC-12 全部通过。

## 验证方法

### A · 双配置与产物

以下命令供 T08 在独立代码审查通过后执行。沿用 [004 清单 A](../004-build-skeleton/tasks.md) 在仓库根目录的临时 PowerShell 会话核对分支、`QT5_ROOT`、工具链、Qt DLL 路径与离屏插件，准备同一组 `$options` 参数及可选本地 GoogleTest 归档。每轮换独立目录。

```powershell
$build = Join-Path '.build' ('t02a-' + [guid]::NewGuid().ToString('N'))
cmake -B $build @options
if ($LASTEXITCODE -ne 0) { throw '诊断配置失败' }
foreach ($mode in 'Debug', 'Release') {
    cmake --build $build --config $mode --parallel --verbose
    if ($LASTEXITCODE -ne 0) { throw "$mode 构建失败" }
    foreach ($file in "lib/$mode/motedeck_common.lib", "tests/$mode/motedeck_diagnostics_tests.exe") {
        $item = Get-Item -LiteralPath (Join-Path $build $file) -ErrorAction Stop
        if ($item.Length -le 0) { throw "产物为空 $file" }
        $item | Select-Object Name, Length
    }
    ctest --test-dir $build -C $mode -N
    if ($LASTEXITCODE -ne 0) { throw "$mode 发现失败" }
    foreach ($group in 'core', 'buttons', 'ui', 'diagnostics') {
        ctest --test-dir $build -C $mode -R "^$group[.]" --output-on-failure --no-tests=error
        if ($LASTEXITCODE -ne 0) { throw "$mode $group 测试失败" }
    }
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode 全量测试失败" }
}
git diff --check
if ($LASTEXITCODE -ne 0) { throw '变更格式检查失败' }
git status --short --branch
```

核对 CTest 列表中适用的下列用例逐一出现，无跳过和超时。核对生成项目、编译链接命令、四程序及 PDB 延续 004。记录工具链、版本、库与四个 Release 程序字节数、与同工具链 004 的差值及导入 DLL。T02c 前未引用的静态对象可能没有进入程序，接入后再测。检查测试开关范围及无测试文件进入生产路径。 记录程序和 Qt5Cored 的调试 CRT 导入是否为同一动态运行库，核对 Release 导入不含调试 CRT，另列变更前后的 RequestRef 和固定队列字节数。

### B · 第一阶段正常与隐私检查

测试名均为计划，组前缀为 `diagnostics.`。使用每次新建的临时目录和合成资料。角色夹具使用真实 Windows 文件操作和进程，但根目录、会话视图、互斥命名空间及注入的业务事件均隔离。子进程超时只回收本轮持有句柄的实例，记录非零退出码，不按进程名清理。

| 方法与 GoogleTest | 操作及必须断言 |
| --- | --- |
| B1 · `ProcessLogs.EventContract`、`ProcessLogs.Correlation` | 独立字段表核对合法组合、角色、级别、时间、运行号、序号和 64 位大整数。分别重放 Widget 向 Service、Widget 向 Watchdog、Service 向 Watchdog 及 Service 向 Receiver 请求并收到相应答复。以合法 Settings 与 ReceiverControl 引用单独构造本地父子交接夹具，不改变 006 的实际业务。握手、单向和拒绝消息无请求组。重启后运行号更新。 |
| B1 · `ProcessLogs.TraceEvidence` | 每组使用 16 字节非全零诊断编号，独立核对小写原序编码、请求和答复四条等值、双方本地先后及父子引用。正例必须 confirmed。另取两条同三元组、不同 traceId 的合法连接 A、B，只保留 A 的 Widget 完整请求和答复、B 的 Service 完整请求和答复，两个稳定来源在其他方面完整，断言未确认并保留两段，交接不得确认。全零哨兵仅用两端各一条 diagnostics.correlation 表示，拒绝将零号、缺项或额外字段写成合法组。 |
| B2 · `ProcessLogs.FourRoles`、`ProcessLogs.DetailAndClose` | 同时启动四个测试子进程，以同步信号确认均已就绪。依序提交启动、资源加载、配置、选择、连接、映射、取消、释放、停收和退出，核对各角色文件不串写。详细开关关、开、关各一次。基础事件齐全，只有开启时有详细计数。关闭前提交末条，确认落盘、处理器恢复，退出后临时文件可重新独占打开。 |
| B2 · `ProcessLogs.Ownership` | 由非 GUI 管理线程构造和回收日志，核对成功路径 join 先于析构，桥解绑后、控制块外部句柄最后释放前再提交返回 Closed。空后端时 start 为 Unavailable，提交、flush、close 均 Closed，空接收端桥仍可安装。不加载真实业务。 |
| B2 · `ProcessLogs.EndedGroups` | 在隔离目录预置当前组、同号同登录且已断开的活动组和三个已结束的旧组。定向查询替身分别给出两次同一新登录时间、两次明确 7022 且当前会话健康且枚举无冲突。控制文件修改时间，检查四角色互斥锁内复核，保留当前、活动和最近一个已结束组，仅清理更早已结束组的固定槽位。不可仅注入一个最终 Ended 布尔值。 |
| B3 · `ProcessLogs.Privacy`、`ProcessLogs.FaultReport` | 运行时生成不同类别的虚构蓝牙地址、HID 路径、凭据、用户路径、消息、按键与草稿、恢复记录、音频片段及识别文本。分别进入 Qt 消息、异常替身、非法字段和专供读取器的受污染文件。构造合法故障、怀疑原因、重试与恢复记录。检查普通日志、备份、诊断报告、注入的调试输出接收器、归档成员名与解包字节，原值及转义和编码形式零命中。每种输出另断言合法对照事件存在，未见恢复的报告不得宣称恢复。 |
| B3 · `ProcessLogs.QtGuard`、`ProcessLogs.QtFatalPrivacy` | 桥前、活动、解除后三段各投入合成正文和来源，静默阶段不转发，活动阶段只落合法摘要。第二个桥与解绑后重绑均失败，旧函数延迟调用不写入新接收端。保护结束后恢复最初处理器。独立子进程分别触发直接 Fatal、环境提升的 Warning 和 Critical，另测未提升可正常返回。两种配置核实致命路径已进入且实际异常终止，没有返回哨兵或弹窗。分别在静默期和活动期核对原文、文件与函数标记零命中。 |
| B3 · `ProcessLogs.DurableFaultCounts` | 同一可控窗口向两个组分别提交 12、15 条相同签名 fault，均无请求组，首条各 1 次。无轮转下完成屏障并用独立读取器核对 repeats 分别为 11、14，确认实际限流数单独统计。再刷新、追加重复、关闭和重开，组计数只增加应增量。预置一份合法保留块，按 Device、Startup 先建组又按 Startup、Device 停止，检查固定 Device，换运行读取仍一致。 |
| B4 · `ProcessLogs.ExportSelection`、`ProcessLogs.EmptyExport` | 写入当前、备份和旁置的旧日志、其他会话、配置、恢复标记、测试回放等合成文件。关闭详细记录后按单角色、四角色导出到含空格的 Unicode ZIP 路径。用独立的 ZIP 读取实现核对名称、数量、长度、CRC、清单及规范行，逐字节确认源文件未改。另用没有日志的根目录和既有目标验证 no_logs、原包未改、源目录仍不存在。 |
| B4 · `ProcessLogs.LocalFlushReceipt` | 先用公开屏障确认写者已经建立受管组。在同一活动写者上交错调用公开 flush、查询报告和导出。用真实本地协调器捕获各次发布的票据和写者收据，独立比较受管根、组、登录及写者身份均一致且代次各异，报告及 ZIP 能看到屏障前的末条记录。清单只列刷新状态，不含来源身份、票据、代次或收据。 |

B3 的备份和读取异常样本用隔离夹具预置，降级筛选用同一输出函数及内存调试接收器直接验证，不把它们算作 C1 的实际轮转或 C2 的真实写失败。禁止把污染夹具与待查输出混放，或在失败断言、日志、测试报告中打印原值。只记录类别、命中数量和检查过的成员数。B4 可在 Windows 测试环境用 PowerShell 的 `System.IO.Compression.ZipFile.OpenRead` 做独立解包，另用测试侧 CRC 参考值核对归档，运行程序不调用 PowerShell。

B3 的致命子进程专门核对第一阶段隐私，未执行的系统性故障注入仍列 C。每个子进程有独立的受控环境，环境提升分别用 `QT_FATAL_WARNINGS=1`、`QT_FATAL_CRITICALS=1`，确认目标调用前没有其他消息先触发终止。以合成字符串产生已知标记，不把字符串放在命令行。按方案第 5 节验证独立标准流、ANSI 与 Unicode 调试字符串、Debug 后继 CRT 观察点以及已有角色文件。分别注入可区分的安全阳性标记，确认捕获完整和来源正确。检查异常退出来自预期 Qt 终止路径，不能将普通启动失败、超时回收或无输出算通过。文件在触发前先写入并确认安全对照记录，致命行本身不保证落盘。观察缺失、截断、溢出、混流或未结束均不得判定零泄漏。

### B5 · T07 二审定向回归

作为 A、B 的第一阶段补充，在同一诊断测试组中用隔离目录、可控后端、确定的线程同步点和合成数据重放下列具体反例。命名为计划，交付时记录实际测试名。只覆盖本轮返工，第二阶段 C1–C4 的完整矩阵仍单列。

| GoogleTest | 操作及必须断言 |
| --- | --- |
| `ProcessLogs.CancelBeforeBarrier` | 真实本地协调器配合可观察标记的队列。分别让公开刷新持有串行权、让已超时的旧标记仍在途。确认快照进入等待后作废或取消，再于共同截止点之前释放阻塞。等待该任务实际退出，断言没有新的 publishBarrier 调用、无 issued 和 receipt，下一有效刷新只递增一代。另测到期后释放。反向在本次标记已发布后取消，原标记只排空一次、无有效确认，下轮不接受旧收据，用户取消返回 Cancelled。不得只断言外层已经返回。 |
| `ProcessLogs.RecoveredWriterSource` | 控制首次打开失败，确认写者无来源。到重试时间提交普通事件并通过后端观察恢复。全程不调用公开 flush，直接用本地协调器查询或导出。核对第一份新票据、实际同源收据、恢复行及 Incomplete。失权再检查旧来源不能继续确认。 |
| `ProcessLogs.DamagedRetainedTail` | 预置有效备份和合法连续的保留行，最后追加一条以 LF 结束的非法行。让恢复处理该槽，断言不截短、不追加、不轮转，当前与备份逐字节不变，写者进入降级。另用同一合法块在结束标记写到一半时截断的副本重放，确认只能依据有效备份和已验证前缀重建。 |
| `ProcessLogs.ProbeFailure` | 首次观察取得含动态来源的有效身份，收集后复查由协调器替身抛出分配异常。核实后继处理只使用无分配状态，已知在线为 unconfirmed，首次探查未取得身份即失败为 unknown。均不冒充 offline 或 complete，任务退出并唤醒调用方，下一次可正常探查。代码审查同时核对 try 前和 catch 内没有复制动态身份。 |
| `ProcessLogs.AbsentPlatformDestination` | 空平台下分别以非法角色集、相对路径、非 ZIP、合法绝对 ZIP 与已取消标记叠加，依次断言 invalid_selection、invalid_destination、invalid_destination、write_failed 且仅末项 phase=temporary。另以可预检平台验证目标合规后已取消为 cancelled，未取消而源查询失败为 read_failed。所有分支无临时包、既有目标不变。 |

### C · 第二阶段边界、故障与恢复

沿用 A 的两种配置及测试前缀。原行为参照[日志恢复](../../apps/windows/motedeck/tests/test_logging_recovery.py)、[首个故障](../../apps/windows/motedeck/tests/test_failure_retention.py)、[异步写入](../../apps/windows/motedeck/tests/test_logging_efficiency.py)、[关闭](../../apps/windows/motedeck/tests/test_shutdown_diagnostics.py)和[导出](../../apps/windows/motedeck/tests/test_log_export.py)。仅在临时目录、可控时钟和隔离进程上注入。

| 方法与 GoogleTest | 操作及必须断言 |
| --- | --- |
| C1 · `ProcessLogs.ConcurrentRotation`、`ProcessLogs.Retention` | 四子进程同步开始，多轮越过上限。长度判定覆盖文件 524287、524288、524289 字节和单条含 LF 长度 2048、2049 字节。实际写入只用合法事件，检查每次写入及轮转后字节数、完整行、序号、8 文件和 4 MiB 上限。模拟跨用户、断开未注销、会话号复用、已注销多组、枚举受限、查询失败、零时间、两次结果不一致。争抢接管、维护中新增写者和互斥遗弃均复查，活动或未知组及未知文件未删。 |
| C1 · `ProcessLogs.RequestIsolation` | 保持三元组相同，分别在同角色重连和进程重启前后产生请求对。再删去对端一半证据，断言关联不确定，各段保留且不拼接。拒绝 Watchdog 发起、ReceiverHealth 请求、零请求号、半组、错角色和已关闭的 span。保持完整快照再做 B1 的交叉丢半边，对照四条等值、缺一编号、不同编号、重复候选、同一编号跨键和父子组混用。 |
| C1 · `ProcessLogs.SessionEvidence` | 两次成功枚举均缺旧号时，分别注入访问拒绝、服务失败、普通未找到、零时间与无有效定向结果，全部保留。再测仅一次 7022、7022 但枚举仍可见、枚举失败、当前登录变化、复用时间两次不同、复用与 7022 交替、锁内变成活动、写权争用、目录身份改变及保留组排序变化。存疑组原文件逐字节不变。下一次启动给出一致明确证据，复核仅剩最近已结束组。 |
| C2 · `ProcessLogs.StorageRecovery` | 注入根不可用、目录不可写、打开、短写、刷新、重命名和新建当前文件失败，模拟跨重启。核对首次失败、1 秒前和到期重试、恢复、原件、未重复移动备份、无超限。生产只查调试调用尝试，内存替身拒绝时不递归。分开核对未确认保存数、尝试数和可观测的拒绝数，恢复仍见 Incomplete。对全部出口重跑 B3。 |
| C2 · `ProcessLogs.IncidentRetention` | 对同一故障重复 1000 次，交错另一目标、相同目标不同阶段、怀疑转确认、新错误码、重试、达到上限停止和恢复。覆盖 2、3、4 组及 31、32、33 条，检查首条、前因、首个确认、独立确认事实、停止结果、截断和重复数。制造至少两次轮转使原始行离开两文件，再重启并查询。中断保留块写入及刷新，验证最后有效备份仍在。文件失效时检查监测替身仍能查询被固定的停止原因，无恢复的组不得被推断成功。 |
| C2 · `ProcessLogs.CountAndPinRecovery` | 交错同一目标、不同阶段的两次 halt，再让另一目标停止，加入第 4 组并轮转两次。重启后分别核对各目标显式固定组，跨运行新增恢复和停止只影响对应目标。检查签名淘汰后再次出现、绝对计数重复或倒退、回执前后写失败、缺锚点、截断或损坏、计数饱和、块中重复固定和错误固定。核对可证明的下限及不完整，不能以首次建组顺序替代终态顺序。 |
| C3 · `ProcessLogs.PressureAndShutdown` | 暂停写者及一名已取槽未发布的生产者，强制其他 Qt、硬件及管理事件并发提交。容量充足时均接收，回调不等磁盘。核对限流窗、普通池和保留池前后边界。满队列时插入独立屏障，首个已接收故障不丢。屏障前后分别更新计数，验证此前记录齐全，汇总精确且不重复。先超时再等待新屏障，不认旧回复。 |
| C3 · `ProcessLogs.CloseRace` | 停在 Qt 绑定已登记、业务回调已入门、末条丢弃已计数三个时点分别关闭。封口前的调用获准完成，之后返回 Closed。无更多事件时末尾计数仍可见。超时后原管理者继续持有，再调用 close 得同一轮最终结果。重入、迟到和重复关闭无越界，线程、处理器、句柄恢复。 |
| C3 · `ProcessLogs.GuardLifetime`、`ProcessLogs.FactoryFailure` | 保存 Qt 已取出的旧函数指针，解除绑定、释放旧接收端、尝试重绑后再调用，确认无新写入。对已登记处理器验证先等其归零，直接重入不能调用 Qt 输出。替身分别模拟 CRT 部分注册失败、平台和线程创建失败、写入无法立即取消。验证未安装前不进入 Qt、逆序清理、接收端可安全关闭、Timeout 后管理者继续持有，另一线程保持可调度，实际 join 一次后才析构。 |
| C3、C4 · `ProcessLogs.FlushReceiptIsolation` | 先超时再交付旧收据，另测未发布、已发布无回执、错角色、错运行、错代次、状态冲突、超出共同截止时间、控制块失效和收集时换实例。不得标 complete 或转为 offline。真实匹配的 Incomplete 报 incomplete，错误或迟到收据报 unconfirmed。有有效行时导出标部分，无有效行时返回 read_failed。 |
| C3、C4 · `ProcessLogs.SourceAndDeadline` | 保持角色、运行、代次相同，只改变收据来源，拒绝确认。在探查、前查、读取、后查与重读间分别切换用户、登录时间、根或组身份，断言丢弃全部来源、read_failed，零临时包。阻塞首个 writerState、协调器查询或收集后复查超过 1 秒，后续角色不能获得新预算，不能补认 complete 或 offline。迟到探查不触碰下一次请求，释放阻塞后只由管理者回收。 |
| C4 · `ProcessLogs.ExportRecovery` | 读取时轮转一次、持续变化、残行、重复键、非法保留块、个别或全部不可读。核对至多两轮、去重与部分标记。交叉组合缺失、合法空文件、有效行与刷新失败。在线无协调、失联、过时代次、超时、未知和离线分别验证。无行且有错为 read_failed，无行无错为 no_logs，有行有错仍 exported 并标部分。清单逐角色状态、槽位、尝试次数、稳定性、实际成员和结果一致。 |
| C4 · `ProcessLogs.PublishIsolation` | 覆盖相对路径、非 ZIP、受管组内及其别名、根和父目录重解析点、硬链接、临时文件调换、目标由无到有和原目标换 ID。发布前注入身份变化，实际句柄阻止的改名用替身再验证拒绝分支。区分创建、写入、刷新、替换、清理失败及各取消点，验证 phase 和优先级。逐项对比源、既有目标及旁置文件，未发布半包、不按路径删被调换的文件。另测目标合规而当前 WTS 查询失败返 read_failed，目标违规仍优先。最终核验期间取消、紧邻系统改名前取消均不改原件，已提交后取消不回滚。重复 B3。 |

### D · 下游验收

T02c 在双配置用真实入口和五通道，核对应用前保护、一次绑定、合法请求的 v2 扩展与双端关联、随机不可用时的清理通路和拒绝帧不带原文。按 009 B、C 分别保留原要求的请求组数、双方先后和拒绝帧位置检查。T04d 先用替身对照[旧窗口用例](../../apps/windows/motedeck/tests/test_qt_settings_app.py)的诊断开关、打开位置、唯一导出入口、忙状态、取消与关闭后忽略结果。T11 用实际设置和导出复核同一操作，串联连接、映射、停止与退出。T13 重放失败、实际轮转及恢复，核实可查询报告。T17 在达到重试上限后分别保持磁盘正常、强制写失败和积压队列，检查 002 T10 的监测方仍可查询脱敏停止事实，恢复后历史与当前状态分开。硬件按 002 的实体和权限重新检查，只留脱敏摘要。任何模拟或开发机文件检查均不能替代遥控器实测。

## 独立审查与验收记录

每轮追加版本、审查人、问题、处理和证据。审查结论仅用 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`。待审、待实现、待验证、待实测均为进度。须修改时回到受影响的最早环节，公共契约先同步相关规格再复审。阻塞时列明解除条件。本项作者不得自批。

| 环节 | 人员、日期、版本与范围 | 结论或进度 | 问题、处理和复核证据 |
| --- | --- | --- | --- |
| 原始设计 | `t02a_design`，2026-12-27，首轮 | 已交审 | 基准 `cd2a5d9`。本目录 `spec.md`、`plan.md`、`tasks.md` 的 SHA-256 前 12 位依次为 `89A701F520E3`、`D124178842AF`、`1334B4BD8432`。 |
| 独立方案审查 | `review_005`，2026-12-27，首轮同版 | `CHANGES_REQUIRED` | 任务交付循环与岗位隔离、关联方向、并发与屏障、故障保留、导出状态、会话与目标身份、调试输出可观测性。 |
| 修订 | `t02a_design`，2026-12-27，第二轮，基准 `cd2a5d9` | 待复审 | 本目录 `spec.md` 细化 AC-01、02、05、06、08，`plan.md` 第 1–4 节细化接口及保护逻辑，`tasks.md` 修订 T01–T08、B1、C1–C4 和记录表。精确摘要随交审清单提供。 |
| 方案独立复审 | `review_005`，2026-12-27，第二轮，HEAD `cd2a5d9` | `PASS` | 主代理转交七项复审结论。仅对应本目录 `spec.md`、`plan.md`、`tasks.md` 的 SHA-256 前 12 位 `95966A37B9B3`、`DBA1E8F4C132`、`A0335C3772B0`。 |
| 实施反馈 | `implement_005`，2026-12-27，HEAD `e2f511f` | 部分实施中 | 普通权限 WTS 枚举没有可证明全机完整的返回标志，列表缺号不能确认注销。公开 flush 四态不足以核对写者与屏障。暂停受影响分支，其余按已审范围继续。 |
| 第三轮设计修订 | `t02a_design`，2026-12-27，HEAD `e2f511f` | 待独立复审 | 本目录 `spec.md` AC-04、AC-07，`plan.md` 第 1、3、4.2 节，`tasks.md` T01a、T03、T05a、T06 及 B2、B4、C1、C3、C4。微软 WTS 与 7022 依据见方案。未改上层容量、保留数量、权限或刷新条件。精确摘要随本轮交审清单提供。 |
| 第三轮方案独立复审 | `review_005`，2026-12-27，第三轮，HEAD `e2f511f` | `PASS` | 主代理转交复审结论。对应审查时 `spec.md`、`plan.md`、`tasks.md` 的 SHA-256 前 12 位 `8AF3F84F1A48`、`E9025F817A3F`、`C085E1E8400E`。两轮旧组证据和同一写者的内部刷新收据获准实施。 |
| 实施交付 | `implement_005`，2026-12-27，HEAD `e2f511f` 工作树 | 待代码审查 | T02–T06、T05a 实施和自查见下方 T06 交审版本。 |
| 全新 Sol 独立代码审查 | `code_review_005`，2026-12-27，T07 首轮，HEAD `e2f511f` | `CHANGES_REQUIRED` | 受审 `spec.md`、`plan.md`、`tasks.md` SHA-256 前 12 位依次为 `8AF3F84F1A48`、`E9025F817A3F`、`82D7455D93EF`。首版清单摘要 `067BE3118820`。Qt 致命旁路与重绑、跨端误配、故障计数和固定项、同源刷新与生命周期均需修订。完整代码意见由审查人另交实施者。 |
| 第四轮设计修订 | `t02a_design`，2026-12-27，HEAD `e2f511f` | 待独立复审 | 改动 AC-01 至 AC-03、AC-05 至 AC-08，方案第 1–5 节、T01b、T01c、T06a–T06e 和 A–D 断言。Qt 源码与 CRT 依据见方案第 2 节。跨端编号及缺失行为须 006、009 一致复审，A 入口保护由 009 补齐。保留首版交审与自查，不代表修订已实施。精确摘要随本轮交审清单交付。 |
| 第四轮方案独立复审 | `review_005`，2026-12-27，T01b，HEAD `e2f511f` | `PASS` | 主代理转交结论。005 `spec.md`、`plan.md`、`tasks.md` 的受审 SHA-256 前 12 位为 `82144341713E`、`4243F24CA42E`、`913C940F6C97`。通过后实施 T06a、T06c，并在生命周期契约落实后实施 T06d。 |
| 第四轮联动设计独立复审 | `review_005_006_009`，2026-12-27，T01c，HEAD `e2f511f` | `PASS` | 主代理转交三项联合通过结论。005 摘要同上，006 隔离副本为 `6B82F3816E2F`、`76AAE18F9B6B`、`6B0D1CDB56FA`，009 为 `59BE57A82E91`、`778AE68A2485`、`D8F566EA308C`。通过后实施 T06b。 |
| 二审前交审状态 | T07 首轮退回后 | 已交 T06e | 历史版本与自查见下方原交付记录，二审结论见下。 |
| 实施返工 | `implement_005`，2026-12-27，HEAD `e2f511f` 工作树 | 待代码复审 | T06a–T06e 已交返工版本。十项逐项处理及自查见下方 T06e 交审版本。 |
| Sol 独立代码复审 | `code_review_005`，2026-12-27，T07 二审，HEAD `e2f511f` | `CHANGES_REQUIRED` | 受审 `spec.md`、`plan.md`、`tasks.md` SHA-256 前 12 位依次为 `82144341713E`、`4243F24CA42E`、`030C7493E56F`，T06e 清单 `F03E954154E2`。五项为取消后发布屏障、恢复后来源未公布、损坏完整行被截短、探查失败路径再次分配、空平台跳过目标预检。 |
| 第五轮设计修订 | `t02a_design`，2026-12-27，HEAD `e2f511f` | 待独立复审 | AC-05 至 AC-08、方案第 1、4.1–4.3 节、T01d、T06f–T06k、T07 和 B5。保留第四轮已通过的其余约定及原始交审清单。版本摘要随交接提供。 |
| 第五轮方案独立复审 | `review_005`，2026-12-27，T01d，HEAD `e2f511f` | `PASS` | 主代理转交独立复审结论。受审 `spec.md`、`plan.md`、`tasks.md` 的 SHA-256 前 12 位为 `C7A48F76832D`、`DD0102DEF077`、`2319445A6AC0`，允许实施五项返工及 B5。 |
| 二审意见实施交付 | `implement_005`，2026-12-27，HEAD `e2f511f` 工作树 | 待代码三审 | T06f–T06k 已交付，逐项处理、自查及版本见 T06k 交审版本。 |
| Sol 独立代码三审 | `code_review_005`，2026-12-27，T07 三审，HEAD `e2f511f` | `CHANGES_REQUIRED` | 受审 T06k 文件集摘要前 12 位为 `F0229DA65223`，当时的 `tasks.md` 为 `4493B7C5EB07`。复核发现探查退路遗失已知在线状态、残尾截短缺少边界证据，以及保留块计数差额未留下不完整标记。 |
| 三审意见实施交付 | `implement_005`，2026-12-27，HEAD `e2f511f` 工作树 | 待下一轮代码复审 | 依 T01d 已批准的 T06h、T06i 契约补正三项，见下方新版完整清单及自查。 |
| Sol 独立代码四审 | `code_review_005`，2026-12-27，T07 四审，HEAD `e2f511f` | `PASS` | 主代理转交结论。复核三审的在线状态、残尾保护、保留块计数差额三项均关闭。受审 48 项文件集 SHA-256 为 `DA3F2D49F5371606B5DAB32ACC9F40A2061C11A97B04A9F9388130CC3368896B`，交接时 `tasks.md` 为 `81F3576101A4A1E655C6A2FB06764F64A212ADBA40636C84498D4C9E3FFB7634`。 |
| 第三位 Sol 独立验证 | `verify_005`，2026-12-27，T08，HEAD `e2f511f` | `PASS` | 验收前逐一核对 48 项文件摘要、文件集摘要和交接时 `tasks.md`，与四审版本一致。Debug、Release 构建通过，CTest 各发现并通过 27/27，B1–B5 分组复跑均通过。[命令、环境及证据](#t08-独立验收证据) |

下表每格追加实际命令或步骤、配置、结果、未通过原因及脱敏证据位置。保留前轮记录，不用后续结果覆盖。实际程序、界面和硬件分开填。“真实接入”列的任务号属于 002。

| AC | 第一阶段库级检查 | 真实接入 | 第二阶段边界与回归 |
| --- | --- | --- | --- |
| AC-01 | 双配置 B1、B2 通过。`EventContract` 核对规范字段与大整数。`Correlation`、`TraceEvidence` 确认四个合法方向以及同号异编号不误配。`FourRoles`、`DetailAndClose` 确认四个角色分写和重启更换运行号。 | T02c 待验证 | C1、C2 待验证 |
| AC-02 | 双配置 B2、B3 通过。`DetailAndClose` 核对关、开、关的基础记录与统计。`FaultReport` 区分确认、怀疑及恢复。`DurableFaultCounts` 从持久化行回读 11、14 次重复，单列 9 次限流，追加并重开后回读 13、15 次及固定的 Device 组。 | T10、T11 待验证 | C2、C3 及 002 T17 待验证 |
| AC-03 | 双配置 B3、B4 通过。`Privacy` 核对普通日志、备份、降级接收器、报告及两个 ZIP 成员的名称和内容，合成敏感值及编码形式零命中，合法对照可见。`QtGuard`、`QtFatalPrivacy` 核对前任处理器恢复、静默与活动期及标准流、ANSI、Unicode 和 Debug CRT 阳性对照。 | T02c、T11 待验证，实机待实测 | C1–C4 待验证 |
| AC-04 | 双配置 B2 通过。`FourRoles` 使用四个同时就绪的测试子进程。`EndedGroups` 核对锁内定向查询、会话号复用和 7022，保留当前、断开仍登录、最近已结束的组及未知文件。 | T02c 待验证 | C1、C2 待验证 |
| AC-05 | 双配置 B2–B5 通过。`Ownership`、`DetailAndClose` 核对关闭、迟到提交、超时回收和空后端。`DurableFaultCounts`、`LocalFlushReceipt` 核对屏障覆盖的末条与计数。`CancelBeforeBarrier` 核对提交前不发新标记，提交后只排空原标记。`ProbeFailure` 核对失败唤醒与下一次探查。 | T11 待验证，硬件回调待实测 | C3、C4 待验证 |
| AC-06 | 双配置 B3、B5 通过。`Privacy` 验证降级出口过滤。`RecoveredWriterSource` 核对初次打开失败后直接探查获得同源 `Incomplete` 收据。`DamagedRetainedTail` 核对非法行及无法证明边界的两槽原样保留、有证据的断写可重建、计数差额留下不完整标记。 | T11 正常关闭待验证 | C2、C3 待验证 |
| AC-07 | 双配置 B3–B5 通过。`ExportSelection` 用独立 ZIP 读取检查单角色两个日志成员、全角色八个日志成员及清单。`LocalFlushReceipt` 核对同源票据、代次 2 和 4 及末条可见。`RecoveredWriterSource`、`ProbeFailure` 核对在线恢复和失联时的刷新标记。 | T04d、T11 待验证 | C4 待验证 |
| AC-08 | 双配置 B4、B5 通过。`EmptyExport` 无日志返回 `no_logs`，原目标与源目录状态符合预期。`AbsentPlatformDestination` 核对选择、目标、临时失败、已取消及源读失败的优先级，原目标无变化。额外通过 `SourceChange` 和 `PublishCommitCancellation`。 | T04d、T11 待验证 | C4 待验证 |
| AC-09 | A 通过。双配置全部目标、发现和回归通过。四个 Release 程序字节差均为 0，DLL 导入与 004 一致，Release 产物不导入调试 CRT。检查了 GoogleTest 构建范围和固定队列布局。[产物和命令](#t08-独立验收证据) | T02c 接线后字节差待验证 | 001 T08 发布与干净机待验证 |

## T08 独立验收证据

验收使用 Windows x64、Visual Studio 2022 v143、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、CMake / CTest 3.24.2、C++17 和 Qt 5.13.2 MSVC x64。按 004 A 检查 Qt 路径、MOC 及双配置离屏插件，配置信息确认 Debug、Release 的 Qt 链接探针均通过。GoogleTest 使用 `packages/googletest-v1.14.0.tar.gz`，SHA-256 `8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7` 与固定值一致。证据目录为隔离构建树 `.build/t02a-verify-bc443123fe024fcda027c6313d61afb5/acceptance/`。

根目录按 A 执行 `cmake -S . -B $build -G 'Visual Studio 17 2022' -A x64 -T v143 "-DCMAKE_PREFIX_PATH=$env:QT5_ROOT" -DBUILD_TESTING=ON "-DMOTEDECK_GTEST_ARCHIVE=$env:MOTEDECK_GTEST_ARCHIVE"`，两配置均运行 `cmake --build $build --config $mode --parallel --verbose`、`ctest --test-dir $build -C $mode -N`、四次 `ctest --test-dir $build -C $mode -R "^$group[.]" --output-on-failure --no-tests=error` 及 `ctest --test-dir $build -C $mode --output-on-failure --no-tests=error`。core、buttons、ui、diagnostics 两配置各为 3/3、1/1、1/1、22/22，全量均为 27/27，无跳过或超时。证据见 `configure.log`、`{Debug,Release}-build.log`、`{Debug,Release}-discovery.log` 及各组与全量日志。

B 按每组测试名继续执行 `ctest --test-dir $build -C $mode -R '^diagnostics[.]ProcessLogs[.](测试名1|测试名2|...)$' --output-on-failure --no-tests=error`。下表用例统一省略 `diagnostics.ProcessLogs.` 前缀，验证使用隔离文件、合成会话和合成隐私样本。`QtFatalPrivacy` 在每种配置检查 6 个异常终止子进程及 2 个可正常返回的对照子进程，源文件阳性记录与各捕获渠道均有断言。

| 方法 | 实际测试 | Debug / Release | 证据 |
| --- | --- | --- | --- |
| B1 | `EventContract`、`Correlation`、`TraceEvidence` | 3/3、3/3 | `Debug-B1.log`、`Release-B1.log` |
| B2 | `FourRoles`、`DetailAndClose`、`Ownership`、`EndedGroups` | 4/4、4/4 | `Debug-B2.log`、`Release-B2.log` |
| B3 | `Privacy`、`FaultReport`、`QtGuard`、`QtFatalPrivacy`、`DurableFaultCounts` | 5/5、5/5 | `Debug-B3.log`、`Release-B3.log` |
| B4 | `ExportSelection`、`EmptyExport`、`LocalFlushReceipt` | 3/3、3/3 | `Debug-B4.log`、`Release-B4.log` |
| B5 | `CancelBeforeBarrier`、`RecoveredWriterSource`、`DamagedRetainedTail`、`ProbeFailure`、`AbsentPlatformDestination` | 5/5、5/5 | `Debug-B5.log`、`Release-B5.log` |

A 产物核对使用同工具链的 004 独立验收构建作为基线。`motedeck_common.lib` 为新增静态库。两配置各四个程序、七个静态库及四个测试程序均非空。四个骨架入口在双配置下共八次正常退出，耗时 157–218 毫秒，见 `004-skeleton-entry-regression.log`。Release 编译使用 `/O2 /Zi`，四个入口链接含 `/DEBUG:FULL /OPT:REF /OPT:ICF /INCREMENTAL:NO`。四次 `LNK4099` 均为 004 已记录的 Qt `qtmain.pdb` 缺失，四份本工程的 Release PDB 均已生成。

| 产物 | Debug 字节数 | Release 字节数 | Release 对 004 增量 | Release PDB 字节数 |
| --- | ---: | ---: | ---: | ---: |
| `MoteDeckWidget.exe` | 81,408 | 20,480 | 0 | 1,404,928 |
| `MoteDeckService.exe` | 71,168 | 14,848 | 0 | 1,044,480 |
| `MoteDeckReceiver.exe` | 66,048 | 14,336 | 0 | 1,019,904 |
| `MoteDeckWatchdog.exe` | 66,048 | 14,336 | 0 | 1,019,904 |
| `motedeck_common.lib` | 11,618,264 | 3,216,696 | 3,216,696 | 见构建树 |
| `motedeck_windows.lib` | 5,194,180 | 1,867,526 | 1,836,930 | 见构建树 |
| `motedeck_diagnostics_tests.exe` | 4,033,536 | 1,013,248 | 1,013,248 | 见构建树 |

`dumpbin /dependents` 核对四个程序的直接导入与 004 逐项一致。Widget 直接导入 Qt Widgets 和 Core，Gui 经 Widgets 导入，三个后台程序仅导入 Qt Core。core 与 buttons 的测试程序不导入 Qt。Debug 使用 `/MDd`，四程序、诊断测试与 `Qt5Cored.dll` 均导入 `ucrtbased.dll`、`VCRUNTIME140D.dll`。诊断测试和 Qt Core 还导入 `MSVCP140D.dll`，使用较新工具链构建的程序另有 `VCRUNTIME140_1D.dll`。Release 使用 `/MD`，检查过的 Release 程序及 Qt Core、Gui、Widgets 均无调试 CRT 导入。见 `*-deps.log`、`imports-summary.log`、`program-size-delta.log` 和 `library-size-delta.log`。

对照根工程的 `BUILD_TESTING` 分支、生成的 `.vcxproj` 和编译链接命令，GoogleTest、诊断测试源及观察开关均局限于测试目标。另以 `-DBUILD_TESTING=OFF` 在子目录配置，未生成测试项目或 `_deps`。两配置用 `cl /std:c++17 /MDd|/MD /c /d1reportAllClassLayout` 编译同一队列实现，比较受审版本与隔离目录中仅去掉 `traceId` 的对照布局。`RequestRef` 从 24 增至 40 字节，队列槽从 224 增至 256 字节，2,049 槽共从 458,976 增至 524,544 字节，整个 `WindowsQueue` 从 459,040 增至 524,608 字节，增量 65,568 字节。证据见 `layout/`、`production-project-scope.log` 及 `without-tests-*.log`。

本轮验收按第一阶段的库级范围通过。真实四入口和通信接入、设备页与桌面交互、C1–C4 完整矩阵、安装发布、干净机和遥控器待相应任务验证。硬件项待实测。关联 001 AC-07、AC-08 和 002 AC-12 的第一阶段记录已回填。

## T06 交审版本

以下保留 T07 首轮历史交付，待复审的第四轮方案及后续返工须另列清单。

基准为 `feature/client-architecture` 的 `e2f511f`，当前交付使用未提交的工作树。T01a 第三轮通过版本及本次实施记录见上表。以下 SHA-256 清单覆盖全部生产、测试、构建文件及受审的 `spec.md`、`plan.md`。`specs/005-process-logging/tasks.md` 的当前摘要随交接提供。

- T02 交付封闭事件契约、规范 JSON Lines、平台接口和静态 `motedeck_common`。T03 交付 Windows 会话与旧组证据、写者互斥、对齐 SList、文件句柄和调试输出。
- T04、T05a 交付接收端、Qt 消息桥、限流计数、刷新屏障与同实例收据。T05 交付故障分组、轮转保留、回读、请求关联和 ZIP32 STORE 发布。T06 注册十项 `diagnostics.ProcessLogs.*` 用例，涵盖 B1–B4。
- 构建使用现有 MSVC x64 v143、CMake 3.24.2、Qt 5.13.2 Core 和固定的测试专用 GoogleTest 1.14.0。common 公开链接 core，私有链接 Qt Core。Windows 目标私有链接 common 与 Kernel32、Shell32、Ole32、Wtsapi32、Advapi32。生产入口接线及发布增量留待 T02c 和发布任务。
- 实施者自查在独立的 `.build/t02a-implementer` 树执行 `cmake --build .build/t02a-implementer --config <Debug|Release> --parallel`，随后用 `ctest --test-dir .build/t02a-implementer -C <Debug|Release> --output-on-failure --no-tests=error` 两种配置各通过 15/15。一次隔离 Debug 自查使用预置合成日志触发两次轮转，复核保留块中的首个故障、停止结果、原始运行号和序号，以及两个槽位各自的 512 KiB 上限。已检查受控变更和新增源文件的空白格式。Release 延续 004 记录的 Qt `qtmain.pdb` 链接警告 `LNK4099`，构建和测试完成。
- 正式代码审查 T07、独立 A/B 验证 T08、实际进程接入、第二阶段 C1–C4、完整发布与实机仍待相应岗位和任务验证。

下表按路径排序，逐行将路径、制表符、完整大写摘要和 LF 拼接后的 SHA-256 为 `067BE31188208707A18A98C82F000AFA290A44247478169E188506A2D8B5D331`。

| 仓库相对路径 | SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `A07197AC48D56FED94E801F129C62F6B607116791848EB460D89AA07ACA95C08` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/admission_gate.h` | `1D8B3C0EEF995A65EA4E63D281C89C83C92D7745B606DB1B365185C47CBBADB3` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event.h` | `1920E2C2E4DF3CAEC4291889AF804613BAE564F1B47045C4EDFDFB648BFD87B7` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_codec.cpp` | `49C334EBAC2570AAA454B4717097B9E901008277A980CAD2DEDC219977647588` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_codec.h` | `B8EF04AD159C520B545E684600A3649DBA67D61A7A3E2E06746A9BA1B5F6C90D` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_sink.h` | `83F6961F02106E4213148A748DB605AD19FFC4EC4833013F7874B67D95C699ED` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/fault_book.cpp` | `DAF06897A2D2CCDA13F30C7053F012CBB16D5617C84A0FF883A0CBDFE5FAEDC3` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/fault_book.h` | `A8198E169EA08775A5A06E035980DDC5D672733B942B53C2142CF29B3166BC8D` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/flush_coordinator.h` | `C8F57E55F58EA26BB6322CD6CAAEB8A001B067BB6ED7202908FBBB1A44A79614` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_export.h` | `D964E1A8194A50E899D1CBCB3B5765FCCA7FD75A9BC0BE067350CB7921251E8D` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_platform.h` | `62F93BFDDAA7B719BAF2560D231AFC7EB374EBB02D362629061329B2A6C0BEEB` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_snapshot.cpp` | `7B5518DA0979B3CB6CF4DD801E4E8D4A1D22E406F5E337BA8E4171850DAA7460` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_snapshot.h` | `758800F4701BCF95E5E30DC0CF3B5DFE6298767B96FF6D9228624334BD7E2FC6` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_writer.cpp` | `FEAA5ADCFF0CA66679B38C0B10EED990269EE818065F6ED8AD08037CD978D196` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_writer.h` | `7D6B2EC89C4BEE7AF8387273B2F22836DAFE5002A767A7F6D7AF57FC11C840E3` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/process_log.cpp` | `00D596D6844DBDE6E3D843E2C7EB4FCDC33ABF821093466064E0D2E4FFFB2D9E` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/process_log.h` | `66BEBAC93217AB9C72EB1F09E7BFF8AC92F9B1A42C965CAC3EE6D46C07DB7822` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_bridge.cpp` | `1A9E481903C136A5899D9D0E7D06B4C3EBFBCFF2C792E4117C614354CA53B86C` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_bridge.h` | `591A6F7F207C43C3092737A8F1CACBF0C26A908B46793DF8D9837D41EA4CBA65` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/request_correlation.cpp` | `4D04A19AE2E726199007255A2805992FDB87456CBACD343AD3FA5E7585F77484` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_data.cpp` | `9414D1CE336BC9AEDAF0BB154B279A9E780EE540BEBC5F353B4010090C0CF3E4` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_data.h` | `9ACC6266E9A6259F974BFB8C39AF34CB9E12097EBF271EE1F0098F1E809C4BA8` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/zip_store.cpp` | `B926378D9D05D7B0B1933CE230FDC8F8CA36CDC0911FD5A2430650612A943D03` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/log_platform.h` | `99ABF084E7BAAAC2D6F718364F9B8C7B77C91B5F4AED0561BCAD09E853215A2D` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_archive.cpp` | `2A4BA606A8FFB38CFBB919E3FA00B4E92A85BD2434D8D5E4ECE43AB56F990109` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_archive.h` | `72999EBA45D2848BC57A8E6F5767E2BC589433FE79326EAF745C00C244F29288` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_files.cpp` | `BDA7F6972EF077CFBD70462CB32A2C95FA4B328CBA1B37A6650247A8FC42022B` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_files.h` | `D3E43F49D3320F02912C23298FFB87640CEBEC329D98A19713830BC6EEF6CE23` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_log_platform.cpp` | `17CCE9661D04E8FB7A7E2969EF6AA9F14B6D367197C1DFA6371BFD3ADEDF3E6D` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_log_platform.h` | `69E7EB80BFDAD58D929785B1A4D759FBE3785BA8521CB6A593F763A016004322` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_maintenance.cpp` | `B7C7C5657AB172C8EDA2AF29F9697D8E5387D139B8A7392F06915956CD21788C` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_queue.cpp` | `7CA70F7E0D344866FC3901BEA0DCA71F22849BDC7E10373B9A04BFE1472B3E84` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_queue.h` | `AC1A4E25662646129A9801B042FEB07D829D06962C506B6D6B3062FB668DF41A` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_session.cpp` | `107B4B7F7DD42B1426AAD53AAFABFBC2ACD80822586ED8ED9DAFAA68180667B6` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_session.h` | `7CB092BF142E064606F0584DA98084B7F52E7F3A4CC91BB6CD02FAB8058AEDEA` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `605D25BE7484923D939CF10F02674805B1F88C3CA88127DB962588F638BAC6F9` |
| `apps/windows/motedeck-cpp/tests/diagnostics/fixtures.cpp` | `AD640B82E2AD6FDEE937CE9139DA3E3CFD3905C63DF70E85E259986C3F997324` |
| `apps/windows/motedeck-cpp/tests/diagnostics/fixtures.h` | `DA579CA71B0D1834D32952994836DDCE9803F6CF9E3A226C7682E0627F01B65F` |
| `apps/windows/motedeck-cpp/tests/diagnostics/process_logs_tests.cpp` | `B589838E5BC4A73E30B988CB93E8635F35EF6B04F7342305E335CBA3751D7C54` |
| `specs/005-process-logging/plan.md` | `E9025F817A3F07CD5548C6599EF1F5CA686092938658A18716A1ADDE00BE943E` |
| `specs/005-process-logging/spec.md` | `8AF3F84F1A4868BD4AF470A08A1C16959323143B7AA06466A5AEDDBA98272391` |

## T06e 交审版本

基准为 `feature/client-architecture` 的 `e2f511f`，交审范围为未提交工作树。005、006、009 联动方案的通过版本见前表。本轮交付 005 的生产源、测试、客户端两处 CMake 及本清单，保留 T06 首版交审记录。

| T07 首轮问题 | 本轮处理与实施自查 |
| --- | --- |
| 1 · Qt 致命旁路及旧处理器 | 应用前静默注册与 MSVC Debug 窄、宽报告钩子，一次性活动绑定，解绑后接收门永久封闭。测试专用同源 OBJECT 暴露固定静默计数，正式库未检出观察符号。`QtGuard`、`QtFatalPrivacy` 检查旧指针、监督子进程终止、CRT 对照和标准流、ANSI、Unicode 输出。 |
| 2 · 连接残余误配 | 16 字节编号参与回读与配对，检查同键跨段、跨键复用及本地父子引用。无编号时以 `diagnostics.correlation` 记录。`TraceEvidence` 核对正例及两个不同连接各保留完整半边的反例。 |
| 3 · 恢复错误固定项 | 保留块组首显式记录固定项，解析核对同目标唯一性、终态、原始来源与可比较历史。`DurableFaultCounts` 检查交错终态换运行后仍固定最后停止的 Device。 |
| 4 · 故障重复和容量计数 | 按 recovery 锚点落绝对累计值，窗、刷新、屏障及关闭结算脏组。回读分别处理绝对值、容量截断及缺失证据。`DurableFaultCounts` 核对两个组的重复数、限流数、再次刷新及重开。 |
| 5 · 共享截止点及来源一致性 | 写者独立绑定来源，读取器固定目录与登录身份，可回收探查使用共同截止点。`LocalFlushReceipt` 交叉比对真实记录和来源，`SourceChange` 核对匹配收据后变更登录仍返回 read_failed。 |
| 6 · 取消与实际替换之间的间隔 | 完成最终身份和重命名参数核验后，在系统调用前检查取消位。`PublishCommitCancellation` 核对最后取消分支及既有目标。 |
| 7 · 导出目标与 WTS 查询耦合 | 目标预检独立查询当前用户受管根。合法目标而来源无法证实按 read_failed 结算。 |
| 8 · 污染文件轮转与读回内存 | 当前槽含非法完整行时保留原件并降级，相邻非法行只累计数量。回读和导出重新校验。`Privacy` 使用合法骨架附加合成越权字段，核对过滤和解包。 |
| 9 · 生命周期和本地协调器 | 依第四轮设计使用显式 `LocalFlushCoordinator(const ProcessLog&)` 和弱控制块。管理者确认 close、join 后析构。`Ownership` 核对空平台、超时再等及迟到提交。 |
| 10 · B1–B4 断言 | 扩充字段和角色矩阵、四角色两槽清理、调试输出拒绝以及归档成员和清单白名单。B1–B4 的正式独立验证仍待 T08。 |

实施者在 `.build/t02a-implementer` 执行 `cmake --build .build/t02a-implementer --config <Debug|Release> --parallel`，随后运行 `ctest --test-dir .build/t02a-implementer -C <Debug|Release> --output-on-failure --no-tests=error`，两种配置均通过 22/22，含 17 项诊断用例。检查 Debug 测试程序与 Qt5Cored 的 `ucrtbased.dll` 和 Debug VC 运行库导入，以及 Release 测试程序的导入表。Release 出现 004 已记录的 `qtmain.pdb` 警告 `LNK4099`。T07 代码复审、T08 独立验收、002 实际接线、第二阶段矩阵、完整发布和实机均待对应阶段。

返工版完整内容清单按路径、制表符、完整大写摘要及 LF 计算的 SHA-256 为 `F03E954154E24443CD2344F3A8CF4FC22712314F83775D6F1D998C5BF47DE9E4`。本文件的摘要随交接提供。

| 仓库相对路径 | SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `CB4AB2889AE41DF1D70E6F55A2965D119336C84B03ED6FE6AECBE828D953BB3C` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/admission_gate.h` | `1D8B3C0EEF995A65EA4E63D281C89C83C92D7745B606DB1B365185C47CBBADB3` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event.h` | `540F259C2B6A1BFBD00189099A5A41014E551DC468FD80601112AEEBEB9C1F09` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_codec.cpp` | `08F2C59DB176C4FD8F5729FD2F28F9AF9752C2CA11B170937A183FDA841A322B` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_codec.h` | `DBFE5AF5539CF56EEAFB0E77C9791E596694D2C49243796A07A11F0CB0911F2B` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_sink.h` | `83F6961F02106E4213148A748DB605AD19FFC4EC4833013F7874B67D95C699ED` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/fault_book.cpp` | `793826E959AAD4B390E2573860BD9015D83A8072EBCC118293895F9E6AFA27D7` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/fault_book.h` | `7FCE1CCDB683E9BD8602A377F494B29E265CCDB5C2BCD1EA5F0D1C3FD193F76C` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/flush_coordinator.h` | `E771FBF88AD03EC6C1BE03F96E34B38092ACCA81BB516363FC68839E8D6E2F53` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_export.h` | `57A73718634F382BF646FA573BD9B46CAAA7EC6FAB301A39C61ACB4B8262AE90` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_platform.h` | `106AFAC486EC46D9937480C2F92059CB202AC499F19A4BBF7F5FEB7714E9D751` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_snapshot.cpp` | `502AAC6A4D06BDEC74D6B7B919D9971ED1A0C5D83797B1E45D8167D15A097C76` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_snapshot.h` | `17EC8AEF4D101060672FECF515CD35EFD973A3513F1292A2B6792140F8E8454A` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_writer.cpp` | `4BD137192E8A027C21DB3B152CA167B0F8DBE04F89DF57CE326EA85DE0C5FB70` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_writer.h` | `776ED9A735873716D7192456112709F27B0C085CFACEBCE0E9743B6E54533814` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/process_log.cpp` | `209C1E7CA939310529FF582439DE264C8208D9870CC2D629F07B68C04FFF81F2` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/process_log.h` | `275450F6333B17442C2C1E8516775B8AE2C7C9EC3F3D51B900780F261DCD9BAF` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_bridge.cpp` | `E38158C3AE8287985AB00ECD7509D49E8A8A501EDFD74D3AA94E6F57FDA659ED` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_bridge.h` | `782A3B0A07A0CA592F10F6143E7ECCB7CBB889F0000C7E085A65622550D00163` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_guard_observation.h` | `6F6CCDC203D7E0791961105F344B2B0CEA0BE7BB15B2EE2F90CA3486718B444D` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/request_correlation.cpp` | `BD40614F53E95D6D37313394BE9A1C1F01C460103655522E7FC6E1C82984ACC0` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_data.cpp` | `70143A92E28B047A1E5A1B772776102BA8C855F97A45977EAA68FA1AD698A302` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_data.h` | `BE1377BEA566E8DECB96B0E4B1331D41982C3CDB0FB3F91F602DA1783AEBC10B` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_probe.cpp` | `0BA20431553E75B151E69D1879625186855DAC4EEC8DED9A8371424A834B2A52` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/zip_store.cpp` | `41A676DB1932A313FBA946D4A2A1289F222F8C223F4008FEAC1C81ADAFD2E72F` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/log_platform.h` | `61C8159A89CC3FF6D6563D17F5A3A456952138A5E9B1CAC35928DC138943BB4C` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_archive.cpp` | `0F66B384FA168AB4000454516F1606686E73774B8D2C722491FE40D598CD0FF1` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_archive.h` | `72999EBA45D2848BC57A8E6F5767E2BC589433FE79326EAF745C00C244F29288` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_files.cpp` | `BF75B96EEEF9F2979AD8B806F6DFEB6BA11E783771395F39A99A32F4133BC289` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_files.h` | `EB6E7FFD5B547DF904CA12E8AD35E1213545D1F96C767DB7BF9A328B3D02C957` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_log_platform.cpp` | `626F467788DF7BA87302DCFDD6DD62D92F7D7DCC3CF016E21B28AFDF9830B6F5` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_log_platform.h` | `69E7EB80BFDAD58D929785B1A4D759FBE3785BA8521CB6A593F763A016004322` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_maintenance.cpp` | `B7C7C5657AB172C8EDA2AF29F9697D8E5387D139B8A7392F06915956CD21788C` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_queue.cpp` | `7CA70F7E0D344866FC3901BEA0DCA71F22849BDC7E10373B9A04BFE1472B3E84` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_queue.h` | `AC1A4E25662646129A9801B042FEB07D829D06962C506B6D6B3062FB668DF41A` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_session.cpp` | `6A2306D2663B1E758BB8DB4C9CCFC48193C78588A1AEA173655DA4C0BFE60217` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_session.h` | `329D14C3264C50BA71CA4081A52FA3975458020CBAD930A37E0AB389C36A7A74` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `E88D8D61AD31E02F5DDA8BB7DDEFA8AA8F26F5F9AFAC62E5EE1AA1BE85337C7C` |
| `apps/windows/motedeck-cpp/tests/diagnostics/fixtures.cpp` | `F75FD561DBC90C424B626D6CFEE3FBD5827E7372987248CE5EF05CAA75407284` |
| `apps/windows/motedeck-cpp/tests/diagnostics/fixtures.h` | `0DD9895A39157ABFA18A6A8BFB169D6331C1C4ABF06803FFEB44EA0AEED4FBEB` |
| `apps/windows/motedeck-cpp/tests/diagnostics/process_logs_tests.cpp` | `66F94589335C8B9165E054901768F6E8C903561B6A6B54F789BA7533715D1932` |
| `apps/windows/motedeck-cpp/tests/diagnostics/qt_guard_tests.cpp` | `2B6CCB9DE5B7A5FD8B8C85F78EDD352B847894F4B437BB951BC7D063C25956FD` |
| `apps/windows/motedeck-cpp/tests/diagnostics/revision_tests.cpp` | `96C1B41146D69E327C612A9219CD7D1C3810B80CB280831AD515EF531C0C678F` |
| `specs/005-process-logging/plan.md` | `4243F24CA42E37A94D3CAD90414E5D76F55FCB817308E9EC5EDEA076CFA81E5F` |
| `specs/005-process-logging/spec.md` | `82144341713EC8242FDD94F20E137B8B3949D56082A3B3D0D5B99D6D3AE1AA45` |

## T06k 交审版本

基准为 `feature/client-architecture` 的 `e2f511f`，交审范围为未提交工作树。保留 T06、T06e 两次原交审。T01d 批准的五项返工与 B5 对照如下。

| T07 二审问题 | 本轮处理与 B5 自查 |
| --- | --- |
| 1 · 写者恢复后来源缺失 | 写线程在打开、复核与重建后发布来源，降级、关闭或失权时撤销。`ProcessLogs.RecoveredWriterSource` 验证普通事件触发恢复，无公开 flush 即取得同源首张收据，既往损失仍为 Incomplete。 |
| 2 · 污染末行被截短 | 保留完整 LF 行与残尾区别。截短前核对完整行、保留前缀与备份事实，并复查受管槽位。`ProcessLogs.DamagedRetainedTail` 对照完整污染、组号冲突及合法断写，验证两槽字节保留或当前槽重建。 |
| 3 · 已取消探查仍发布屏障 | 原始 stop、共用截止点及独立原子状态抵达提交点，等待串行权、旧标记及收据时复查作废。提交后保留已发布标记供正常清退。`ProcessLogs.CancelBeforeBarrier` 核对取消、到期、在途标记数、代次及下一次有效刷新。 |
| 4 · 探查退路再次分配 | 失败回退仅返回空身份和已知在线性，正常结果移动交付。`ProcessLogs.ProbeFailure` 对照初查与复查的分配异常、唤醒及下一次可用性。 |
| 5 · 空平台跳过目标检查 | Windows 与 common 共用纯路径语法。先判选择与语法，再判安全预检，通过后才查取消与源。`ProcessLogs.AbsentPlatformDestination` 核对结果、阶段、无临时包及既有文件完整。 |

实施者在 `.build/t02a-implementer` 执行 `cmake --build .build/t02a-implementer --config <Debug|Release> --parallel` 和 `ctest --test-dir .build/t02a-implementer -C <Debug|Release> --output-on-failure --no-tests=error`。Debug、Release 各通过 27/27，B5 五项在两种配置各用 `ctest --repeat until-fail:3` 复跑通过。Release 延续 004 记录的 Qt `qtmain.pdb` 警告 `LNK4099`。已检查 Git 和新增文件空白格式。T07 独立代码三审及 T08 独立 A/B 验证待执行。第二阶段 C1–C4、生产接线、完整发布与实机仍待各自阶段验证。

完整内容清单按路径、制表符、完整大写摘要及 LF 计算的 SHA-256 为 `F0229DA652234C6F3048F0497CB6E24DF37ADA854D61B200C826C1CFBBA45B8A`。本文件当前摘要随交接提供。

| 仓库相对路径 | SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `B65627A898034BB0EEA04E1AEAB36B67CBC11D088016D208DF7BAD312E755B1E` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/admission_gate.h` | `1D8B3C0EEF995A65EA4E63D281C89C83C92D7745B606DB1B365185C47CBBADB3` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event.h` | `540F259C2B6A1BFBD00189099A5A41014E551DC468FD80601112AEEBEB9C1F09` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_codec.cpp` | `08F2C59DB176C4FD8F5729FD2F28F9AF9752C2CA11B170937A183FDA841A322B` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_codec.h` | `DBFE5AF5539CF56EEAFB0E77C9791E596694D2C49243796A07A11F0CB0911F2B` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_sink.h` | `83F6961F02106E4213148A748DB605AD19FFC4EC4833013F7874B67D95C699ED` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/fault_book.cpp` | `376232DB004DD5EDE615AEE2363DCB13D42D746338D537B79F105B3E44A68B38` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/fault_book.h` | `3D6EADD3285CB0DD05846B778ABCFA07F4D3119AEB3772B90EAD22442A5710DA` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/flush_coordinator.h` | `08B61FB43E68234F3C07E6DF52F550734B3D1A5833D9974D858EEC88F28D24D8` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/local_destination.cpp` | `8B5A910AE678E745953A6E773166CA85CD9FD1510C65817FF047FF1446F80496` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/local_destination.h` | `160ECEDDF690690320F53E278E283077F8BE23DD1C26CFF19E6A912E15DBEC5D` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_export.h` | `57A73718634F382BF646FA573BD9B46CAAA7EC6FAB301A39C61ACB4B8262AE90` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_platform.h` | `106AFAC486EC46D9937480C2F92059CB202AC499F19A4BBF7F5FEB7714E9D751` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_snapshot.cpp` | `78C08A4C222644D3B3E9C2075984961C805F0CC57C5D35565223B7B862D51AE8` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_snapshot.h` | `17EC8AEF4D101060672FECF515CD35EFD973A3513F1292A2B6792140F8E8454A` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_writer.cpp` | `7D41BD5F1913E2B00B368CDAAB4C680347ACD890B63D55ED1F954BEE791E7A83` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_writer.h` | `E2ED970E15A23209CF5CB4B91395C3B6336D5514FB047AF87BD88A86C25DAE65` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/process_log.cpp` | `31A6EF21D056DC9F906D42826CC12724B63E8A03914EEF9F6712D9BAD7A9433C` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/process_log.h` | `275450F6333B17442C2C1E8516775B8AE2C7C9EC3F3D51B900780F261DCD9BAF` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_bridge.cpp` | `E38158C3AE8287985AB00ECD7509D49E8A8A501EDFD74D3AA94E6F57FDA659ED` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_bridge.h` | `782A3B0A07A0CA592F10F6143E7ECCB7CBB889F0000C7E085A65622550D00163` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_guard_observation.h` | `6F6CCDC203D7E0791961105F344B2B0CEA0BE7BB15B2EE2F90CA3486718B444D` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/request_correlation.cpp` | `BD40614F53E95D6D37313394BE9A1C1F01C460103655522E7FC6E1C82984ACC0` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_data.cpp` | `A5FB1BE3AE8867AE5D53FE8ED42AE96F9AB795AD40123C5603FE41A68C526F4B` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_data.h` | `03D5A1F0DEC441CD4B3F05A2B7345A0FE34F061EF03C4E0ECD0CD3A5B1C0354D` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_probe.cpp` | `B866EFC43D760DD15A667F2803416E657F06AB3417A8C21C2E720CF065CF087F` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/zip_store.cpp` | `41A676DB1932A313FBA946D4A2A1289F222F8C223F4008FEAC1C81ADAFD2E72F` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/log_platform.h` | `61C8159A89CC3FF6D6563D17F5A3A456952138A5E9B1CAC35928DC138943BB4C` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_archive.cpp` | `FA37AC81F554F5F727C4CCD9984597E2CF772BF5839D2123DB28DBBB5FB18C78` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_archive.h` | `72999EBA45D2848BC57A8E6F5767E2BC589433FE79326EAF745C00C244F29288` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_files.cpp` | `379B0CCB67D3B500C9522094D7790FC0B52801B0C9277FE0AA7D4D524A1E03B3` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_files.h` | `EB6E7FFD5B547DF904CA12E8AD35E1213545D1F96C767DB7BF9A328B3D02C957` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_log_platform.cpp` | `626F467788DF7BA87302DCFDD6DD62D92F7D7DCC3CF016E21B28AFDF9830B6F5` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_log_platform.h` | `69E7EB80BFDAD58D929785B1A4D759FBE3785BA8521CB6A593F763A016004322` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_maintenance.cpp` | `B7C7C5657AB172C8EDA2AF29F9697D8E5387D139B8A7392F06915956CD21788C` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_queue.cpp` | `7CA70F7E0D344866FC3901BEA0DCA71F22849BDC7E10373B9A04BFE1472B3E84` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_queue.h` | `AC1A4E25662646129A9801B042FEB07D829D06962C506B6D6B3062FB668DF41A` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_session.cpp` | `6A2306D2663B1E758BB8DB4C9CCFC48193C78588A1AEA173655DA4C0BFE60217` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_session.h` | `329D14C3264C50BA71CA4081A52FA3975458020CBAD930A37E0AB389C36A7A74` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `83003390BFBD43EE12C77FDC1A78A471A5DB73253264D2CC5EB2181316672513` |
| `apps/windows/motedeck-cpp/tests/diagnostics/fixtures.cpp` | `F75FD561DBC90C424B626D6CFEE3FBD5827E7372987248CE5EF05CAA75407284` |
| `apps/windows/motedeck-cpp/tests/diagnostics/fixtures.h` | `0DD9895A39157ABFA18A6A8BFB169D6331C1C4ABF06803FFEB44EA0AEED4FBEB` |
| `apps/windows/motedeck-cpp/tests/diagnostics/process_logs_tests.cpp` | `EA0D5431D97CD02193C824875F2522EC77D282EF25BD416626285A08F3EBE80B` |
| `apps/windows/motedeck-cpp/tests/diagnostics/qt_guard_tests.cpp` | `2B6CCB9DE5B7A5FD8B8C85F78EDD352B847894F4B437BB951BC7D063C25956FD` |
| `apps/windows/motedeck-cpp/tests/diagnostics/recovery_tests.cpp` | `F14871AE794D4681482B3CE6F87503833D8838B26A85909EBF8095131C391390` |
| `apps/windows/motedeck-cpp/tests/diagnostics/revision_tests.cpp` | `92FC0F2E08B57D7DF0834C08FA54FE91FF2B98153C21C2886B7A8C4122123BC8` |
| `specs/005-process-logging/plan.md` | `DD0102DEF077676C69DCC59C5915D28BD287C2342A31E8590C6604AA349B645B` |
| `specs/005-process-logging/spec.md` | `C7A48F76832DD8A5C2D184EA7F8052D16D0333AF943CB3D92812F6063E0A9E3F` |

## T07 三审返工交审版本

基准为 `feature/client-architecture` 的 `e2f511f`，交付未提交工作树。保留 T06、T06e、T06k 三份历史清单。本轮按第五轮已通过的 T06h、T06i 契约修正三项，沿用 T01c 公共约定和原验收边界。

| T07 三审问题 | 本轮处理与定向回归 |
| --- | --- |
| 1 · 探查回退遗失已知在线 | 从取得写者身份起，以标量保留已知在线事实。超时或协调器异常时清空动态身份，复查缺席仍标 unconfirmed，确认仍须实际同源收据。`ProcessLogs.CancelBeforeBarrier` 核对到期状态，`ProcessLogs.ProbeFailure` 核对取得身份后刷新异常且复查无法取得身份的分支。 |
| 2 · 无法证实写前边界仍截短 | 保留块修复须通过有效备份和连续前缀校验，唯一未结束残尾必须短于 2048 字节。普通尾行依赖平台已有的写前长度证据，来源不明时保留两槽并降级。`ProcessLogs.DamagedRetainedTail` 验证超长保留块尾部、普通过长尾部、普通短残尾的原件保留，以及合法结束标记断写的修复。 |
| 3 · 重建丢失计数差额的证据 | 保留块有更高的重复数或新增计数不完整证据时，用备份恢复可证下限，将受影响统计持久化为不完整，并在写者结果和快照中保留该状态。`ProcessLogs.DamagedRetainedTail` 比较备份 8 次与残块 12 次、同值副本及新增不完整标记，验证报告和 ZIP 结果。 |

实施者使用 `.build/t02a-implementer`，分别执行 `cmake --build .build/t02a-implementer --config <Debug|Release> --parallel` 和 `ctest --test-dir .build/t02a-implementer -C <Debug|Release> --output-on-failure --no-tests=error`。Debug、Release 各通过 27/27。上述三项相关 B5 用例在两种配置各执行三轮复跑。Release 延续 004 的 Qt `qtmain.pdb` 警告 `LNK4099`。已检查 Git 和新增文件空白格式。T07 独立代码四审、T08 独立 A/B 验证及真实接线、第二阶段矩阵、完整发布与实机均待执行。

完整内容清单按路径、制表符、完整大写摘要及 LF 计算的 SHA-256 为 `DA3F2D49F5371606B5DAB32ACC9F40A2061C11A97B04A9F9388130CC3368896B`。本文件当前摘要随交接提供。

| 仓库相对路径 | SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `B65627A898034BB0EEA04E1AEAB36B67CBC11D088016D208DF7BAD312E755B1E` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/admission_gate.h` | `1D8B3C0EEF995A65EA4E63D281C89C83C92D7745B606DB1B365185C47CBBADB3` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event.h` | `540F259C2B6A1BFBD00189099A5A41014E551DC468FD80601112AEEBEB9C1F09` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_codec.cpp` | `08F2C59DB176C4FD8F5729FD2F28F9AF9752C2CA11B170937A183FDA841A322B` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_codec.h` | `DBFE5AF5539CF56EEAFB0E77C9791E596694D2C49243796A07A11F0CB0911F2B` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/event_sink.h` | `83F6961F02106E4213148A748DB605AD19FFC4EC4833013F7874B67D95C699ED` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/fault_book.cpp` | `80FDE8D310414F6AAB0A19B15726A4478EE23D75E06C8B9001A981C2B48C0919` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/fault_book.h` | `E45A147B795736B78F6FCBCB58729B2D794FED5AC8AC07F755885C60EED9A018` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/flush_coordinator.h` | `08B61FB43E68234F3C07E6DF52F550734B3D1A5833D9974D858EEC88F28D24D8` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/local_destination.cpp` | `8B5A910AE678E745953A6E773166CA85CD9FD1510C65817FF047FF1446F80496` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/local_destination.h` | `160ECEDDF690690320F53E278E283077F8BE23DD1C26CFF19E6A912E15DBEC5D` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_export.h` | `57A73718634F382BF646FA573BD9B46CAAA7EC6FAB301A39C61ACB4B8262AE90` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_platform.h` | `106AFAC486EC46D9937480C2F92059CB202AC499F19A4BBF7F5FEB7714E9D751` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_snapshot.cpp` | `78C08A4C222644D3B3E9C2075984961C805F0CC57C5D35565223B7B862D51AE8` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_snapshot.h` | `17EC8AEF4D101060672FECF515CD35EFD973A3513F1292A2B6792140F8E8454A` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_writer.cpp` | `B57952BB99372A991CC1E5DCFB8CF38703F21A0CEAB97562DAB926E2F4650BE6` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/log_writer.h` | `E2ED970E15A23209CF5CB4B91395C3B6336D5514FB047AF87BD88A86C25DAE65` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/process_log.cpp` | `31A6EF21D056DC9F906D42826CC12724B63E8A03914EEF9F6712D9BAD7A9433C` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/process_log.h` | `275450F6333B17442C2C1E8516775B8AE2C7C9EC3F3D51B900780F261DCD9BAF` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_bridge.cpp` | `E38158C3AE8287985AB00ECD7509D49E8A8A501EDFD74D3AA94E6F57FDA659ED` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_bridge.h` | `782A3B0A07A0CA592F10F6143E7ECCB7CBB889F0000C7E085A65622550D00163` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/qt_log_guard_observation.h` | `6F6CCDC203D7E0791961105F344B2B0CEA0BE7BB15B2EE2F90CA3486718B444D` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/request_correlation.cpp` | `BD40614F53E95D6D37313394BE9A1C1F01C460103655522E7FC6E1C82984ACC0` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_data.cpp` | `90DC4086C4ADF82AD15EBE018EA5E1959C9BA051B7973BB428C545989D03B7C8` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_data.h` | `92496784F0E53DC9E645107223AA27518AF24F6D1187B4E6E2328026031067B1` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/snapshot_probe.cpp` | `55D53A18D7531C32BDCE165D4FAF662CBABDB0DFB01CFDF2A9C72FA277961F18` |
| `apps/windows/motedeck-cpp/src/common/diagnostics/zip_store.cpp` | `41A676DB1932A313FBA946D4A2A1289F222F8C223F4008FEAC1C81ADAFD2E72F` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/log_platform.h` | `61C8159A89CC3FF6D6563D17F5A3A456952138A5E9B1CAC35928DC138943BB4C` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_archive.cpp` | `FA37AC81F554F5F727C4CCD9984597E2CF772BF5839D2123DB28DBBB5FB18C78` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_archive.h` | `72999EBA45D2848BC57A8E6F5767E2BC589433FE79326EAF745C00C244F29288` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_files.cpp` | `379B0CCB67D3B500C9522094D7790FC0B52801B0C9277FE0AA7D4D524A1E03B3` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_files.h` | `EB6E7FFD5B547DF904CA12E8AD35E1213545D1F96C767DB7BF9A328B3D02C957` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_log_platform.cpp` | `626F467788DF7BA87302DCFDD6DD62D92F7D7DCC3CF016E21B28AFDF9830B6F5` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_log_platform.h` | `69E7EB80BFDAD58D929785B1A4D759FBE3785BA8521CB6A593F763A016004322` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_maintenance.cpp` | `B7C7C5657AB172C8EDA2AF29F9697D8E5387D139B8A7392F06915956CD21788C` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_queue.cpp` | `7CA70F7E0D344866FC3901BEA0DCA71F22849BDC7E10373B9A04BFE1472B3E84` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_queue.h` | `AC1A4E25662646129A9801B042FEB07D829D06962C506B6D6B3062FB668DF41A` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_session.cpp` | `6A2306D2663B1E758BB8DB4C9CCFC48193C78588A1AEA173655DA4C0BFE60217` |
| `apps/windows/motedeck-cpp/src/platform/windows/diagnostics/windows_session.h` | `329D14C3264C50BA71CA4081A52FA3975458020CBAD930A37E0AB389C36A7A74` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `83003390BFBD43EE12C77FDC1A78A471A5DB73253264D2CC5EB2181316672513` |
| `apps/windows/motedeck-cpp/tests/diagnostics/fixtures.cpp` | `F75FD561DBC90C424B626D6CFEE3FBD5827E7372987248CE5EF05CAA75407284` |
| `apps/windows/motedeck-cpp/tests/diagnostics/fixtures.h` | `0DD9895A39157ABFA18A6A8BFB169D6331C1C4ABF06803FFEB44EA0AEED4FBEB` |
| `apps/windows/motedeck-cpp/tests/diagnostics/process_logs_tests.cpp` | `EA0D5431D97CD02193C824875F2522EC77D282EF25BD416626285A08F3EBE80B` |
| `apps/windows/motedeck-cpp/tests/diagnostics/qt_guard_tests.cpp` | `2B6CCB9DE5B7A5FD8B8C85F78EDD352B847894F4B437BB951BC7D063C25956FD` |
| `apps/windows/motedeck-cpp/tests/diagnostics/recovery_tests.cpp` | `AFEAC66F72DB2F9EC5552E3ED54055CCE06678FAB9542A809932FA1EBAF29A15` |
| `apps/windows/motedeck-cpp/tests/diagnostics/revision_tests.cpp` | `92FC0F2E08B57D7DF0834C08FA54FE91FF2B98153C21C2886B7A8C4122123BC8` |
| `specs/005-process-logging/plan.md` | `DD0102DEF077676C69DCC59C5915D28BD287C2342A31E8590C6604AA349B645B` |
| `specs/005-process-logging/spec.md` | `C7A48F76832DD8A5C2D184EA7F8052D16D0333AF943CB3D92812F6063E0A9E3F` |

## 后续增补 · 013 Settings 配置通信

本节单列 [005 增补 AC-10 至 AC-12](spec.md) 与[方案第 6 节](plan.md) 的责任。对照 [013 清单](../013-settings-protocol/tasks.md) 的 T01–T14、P1–P4、M 和 A1–D6。下文 X 编号只用于本次联动，AC 编号属于 005。原 005 T08 已验结果、T09–T11 后续范围及 [009](../009-process-integration/tasks.md) 原有入口、查询和接收交付均可独立验收，不依赖本节。旧范围的通过记录不证明本扩展已通过。

### 版本与联审

起草基准为 `feature/client-architecture` 的 `3329a94`。005 原文档 `91392e5` 与实现 `00570d5`，原三份文档摘要 `C7A48F76832D / DD0102DEF077 / 5711B345A2A6`。读取的 013 初稿为 `0B7E02B43403 / B85338359716 / 0DCEFB2C27A9`。均按 spec、plan、tasks 顺序列 SHA-256 前 12 位。以上为起草对照，联审及实施另固定实际整合版本。每次新审只追加记录，不更改原清单或将起草方列为批准人。

- [ ] X01 · AC-10 至 AC-12 · 对应 013 T01。前置为 013 三份初稿及各方既有契约。005 仅在本目录三份文档交付增补需求、方向表、第 6 节与本清单。对照 013 P1、P3、P4，核对 006 的八对消息、009 的引用来源、010 的首次提交、005 的旧事件及导出边界。待各方同步且接口无缺项再交联审，不以新实现为前置。
- [ ] X02 · AC-10 至 AC-12 · 对应 013 T02，依赖 X01 和 013 T01 完成。独立方案审查人按 A–D 分别核对 002、005、006、009、010、013 的实际交审增量与下表断言，记录摘要、范围和结论。具体分段的方案 PASS 后才可按其原有实施前置开工。接口冲突先回受影响的三份文档，不能改期望绕过。

### 分段交付与验证

下列步骤在 013 对应任务中执行并引用其证据，不另开 005 实现分支。每段沿用 013 的五个独立岗位和默认速度。实施者按 M 自查，另一位全新的独立代码审查人对同版逐条复核，代码 PASS 后再由未参与该项的验证者在新构建树独立运行 M 的 Debug、Release 专项及全量 CTest。前段独立验收通过才可进入依赖它的后段。实施自查不得充当验证。

| 任务与对应 AC | 前置与修改范围 | 交付、核验和完成条件 |
| --- | --- | --- |
| X03 · AC-10、12 · 013 T03–T05 | X02 的 A 通过及 [006 T07](../006-local-ipc/tasks.md) 原验收通过。由 013 A 在 IPC、IPC 测试和所属目标清单交付。 | T03 提交变更与受控诊断用例，T04 独立审查收发与早到次序，T05 独立验证 M、A1–A4 和原五通道回归。八对消息的有号、无号、错回显和拒绝符合下表才通过。此时不要求真实角色写入。 |
| X04 · AC-12 · 013 T06–T08 | X02 的 B 通过、X03 及 [007 T08](../007-config-compatibility/tasks.md) 原验收通过。由 B 在值协议、分片、测试和对应目标清单交付。 | T06 交付受限编解码及测试输出，T07 独立审查字段和失败出口，T08 独立验证 M、A、B1–B5。片段、内层值、问题和失败样本均无原文外泄，原构建回归通过。 |
| X05 · AC-10 至 AC-12 · 013 T09–T11 | X02 的 C 通过、X04、009 T11 和 [010 T11](../010-config-transactions/tasks.md) 各自原范围独立验收通过。按 P3、P4 复核实物，由 C 在 Service、配置端口、角色装配和受控对端测试交付。 | T09 交付首次引用、重复、失效和排空，T10 独立审查原始凭据与一次处理，T11 独立验证 M、A–C。使用真实 006 回调、受控客户端和 010 隔离三槽。正常、无号和重复结果符合下表且无配置原文才通过。 |
| X06 · AC-10 至 AC-12 · 013 T12–T14 | X02 的 D 通过且 X05 通过。由 D 在 Widget 客户端、两端装配、对应测试和目标清单交付。 | T12 提交双端观察与隐私样本，T13 独立审查完整链路，T14 独立验证 M、A–D。D1、D2 标客户替身，D3–D6 用 009 同入口的隔离进程和真实管道。原诊断组及角色回归、下表各项均通过后才交 002 T04 的首次真实读写接线。 |

### 判定及验收记录

| 增补 AC | 必须检查的实际证据 | Debug | Release |
| --- | --- | --- | --- |
| AC-10 · X01–X03、X05、X06 | 013 A1、A4、C6、D3–D6。原 GetStatus 不变。逐类核对合法问答、Pending 与 Denied。小型完整样本按实际成功问答数 N 检查 4N 条 IPC 行，分两端核对请求早于答复及完整组一致，另列配置事件。各片、各轮询及重复另发新号。错回显、协议拒绝、重连残段和删去一端证据的隔离副本均不得误配。 | 待验证 | 待验证 |
| AC-11 · X01、X02、X05、X06 | 013 A2、C1、C3、C5、C6、D4、D5。首次处理观察 Service 的 begin 和结算行，只能对应同次 Apply。区分 Queued、业务结果与清理故障。以实际处理次数核对 Replay、Conflict、立即拒绝和重开不补提交。全零时按两端真实触发点数无号事件，提交行无组。用空接收端再核对业务结果、写入次数与资源回收不变。 | 待验证 | 待验证 |
| AC-12 · X01–X06 | 013 M、B3、B5、D6。只在隔离样本放入合成值及跨片转义标记。先核实受控阳性探针，再检查当前及备份、报告、Qt、标准流至 EOF、调试尝试、测试输出、ZIP 成员和清单。按字段核对独立编号与票据禁入，不能仅按相同数字搜全文。零泄漏、无片段统计、缺失不补链。未产生的介质单列，缺必需观察不能通过。 | 待验证 | 待验证 |

每轮按 013 同版清单追加实施者、审查人、验证者、文件摘要、实际测试名、配置、命令、结果、未通过原因和脱敏证据。不得打印请求及业务值或把生产日志纳入测试。第二阶段容量、压力、轮转、中断和长时回归仍按 002 T13、T14、T17、T18 分项验收。桌面、真实遥控器、完整包与第三阶段语音均未在本节实测。

| 范围 | 联动设计与版本 | 实施、代码审查及验证 |
| --- | --- | --- |
| X01、X02 | 2026-12-27，`t02a_design`，005 增补第一版，待各方同步与独立联审。 | 无代码变更，未执行构建或测试。 |
| X03 · A | 待 013 T02 对 A 复审 | 待 T03、T04、T05 |
| X04 · B | 待 013 T02 对 B 复审 | 待 T06、T07、T08 |
| X05 · C | 待 013 T02 对 C 复审 | 待 T09、T10、T11 |
| X06 · D | 待 013 T02 对 D 复审 | 待 T12、T13、T14 |
