# 009 · 四进程入口实施方案

对应[规格](spec.md)和[任务清单](tasks.md)。路径相对 `apps/windows/motedeck-cpp/`。A、B、C 依次独立验收。第 7 节 X 与 008 B 联合验收，单独提交。以 [004](../004-build-skeleton/plan.md) 的入口、[005](../005-process-logging/plan.md) 的诊断和 [006](../006-local-ipc/plan.md) 的通信约定为准。本轮按 005 T08、006 T07 已验收的实际头文件、实现与测试修订，T02 证据及版本见清单。实施前对照届时整合版本确认共用文件。若缺少所需语义，先在提供方及本项同步需求、方案和任务并复审，禁止在入口另造协议、放宽身份或从日志反推状态。

## 1. A · 目标与组装边界 · AC-01、AC-02、AC-10

### 源与链接

| 范围 | 修改位置与交付 |
| --- | --- |
| A | 保留 `src/app/widget_main.cpp`、`src/app/service_main.cpp`、`src/receiver/main.cpp` 和 `src/watchdog/main.cpp` 的固定角色。新增 `src/app/process/`，放入口生命周期、角色依赖、诊断持有者及正式工厂。Windows 句柄操作在 `src/platform/windows/process/`，沿用 `motedeck_windows`。 |
| B | 在 `src/app/process/` 加入连接持有者及诊断适配。在 `src/app/` 和 `src/watchdog/` 分放 Widget 查询、Service 响应及 Watchdog 查询处理。Windows 层只把本地已知进程句柄转换为可信实例证据。 |
| C | 在 `src/app/`、`src/receiver/`、`src/watchdog/` 增加各自的接收协调和清理回调。实际登记、握手、队列、时钟校验及清理协议仍由 006 管理。三个角色分别持有自己的绑定，不在平台层或公共日志层跨角色做业务决定。 |
| X | 与 008 B 共用 Widget、Service 两个入口和目标定义。仅在同一交付中合入 008 B 已验收的资源源文件、工程变更及对应测试，009 增量限第 7 节的入口、读取适配、接线和验证。 |
| A–C | 按需修改 `src/CMakeLists.txt`、`src/watchdog/CMakeLists.txt` 和 `tests/CMakeLists.txt`，测试均在 `tests/process/`。不改根工程、旧版、角色枚举、端点表、core、buttons、已有测试分组、005 事件目录或 006 帧格式。 |

每个角色建一个 `motedeck_entry_<role>` OBJECT 目标，后缀为小写英文，含该角色的 `main` 和角色专用源。共享的应用层源编为 `motedeck_process` STATIC。用 004 的 `motedeck_configure_target` 配置 OBJECT，补 `src` 头路径与各自编译依赖。共享库沿用 `motedeck_configure_library`。头文件直接使用的类型按需公开对应项目库，Windows 和 Qt 实现依赖保持私有。无底层库反向依赖组装层。保留主仓在先的 007、008 A 目标及检查、依赖和部署规则。未交付的后续目标不写入当前工程。

- 正式四程序沿用原目标、`WIN32`、`main`、运行库、优化、输出路径和 PDB。直接加入相应 OBJECT 对象和正式工厂实现。原有直接链接保留，显式私有链接 `motedeck_process`、`motedeck_common`。仅 Widget 链接 `motedeck_ui` 和 Widgets。服务端保持 Qt Core，Service 保留 services 和 buttons。确保 Qt 5 WinMain 仍进入最终链接。公共组装库不得包含 Widget 源文件。
- 每个正式程序和对应的常规隔离测试程序链接**同一份已编译的入口对象、角色实现、组装库、005 和 006**。只有角色依赖的工厂定义不同。正式工厂源仅在正式可执行目标，测试工厂仅在测试可执行目标，禁止靠宏分叉入口，禁止把夹具编入正式静态库。两个目标的对象清单和实际链接行作为证据。另设第 6 节限定的保护观察构建，不替代这份同版验证。测试输出须与 `bin/`、`symbols/` 物理分开，见第 6 节。
- 不引入第三方库。沿用 VS 2022 x64 v143、CMake 3.24.2、C++17、Qt 5.13.2 和 005、006 已选系统库。进程与事件句柄使用 Windows SDK Kernel32，复用现有身份和访问控制适配。Qt Core 只承担应用循环与消息桥。无新增 Qt Network、Qt Concurrent、外部守护工具、脚本运行时或语音模块。测试沿用 GoogleTest v1.14.0 和 CTest。进程期保护复用 005 的 Qt Core 与 MSVC Debug 动态 CRT，Release 无调试依赖。请求新标记在 006 和 005 的既有有界槽中各增加 16 字节内容，无新的通道或独立索引。009 仅临时构造完整请求引用，复核对象对齐与队列上限。对象及静态链接增加程序代码量，预计无新增分发 DLL 或许可项。每次比较同工具链、配置、语言的前一已验证版本，记录四个 Release EXE 的字节数、差值、实际导入和新增系统依赖。符号、测试目标另列。整包和干净机留 [001 T08](../001-client-conventions/tasks.md)。

### 入口与依赖

下列接口位于应用层 `motedeck::app`，按交付次序增补。只实现本项实际调用的方法。英文标识符、注释、具名回调，固定枚举返回结果，RAII 持有资源。禁止把业务数据塞入事件名或错误消息。

| 契约 | 调用边界 |
| --- | --- |
| A · 入口外层 | 前后各一个具名的进程作用域边界，正式链接实现只返回固定初始状态、归并退出结果。测试链接实现只在第 6 节观察构建中于保护生效前布置已知前任，在恢复后核验。不得从 Qt 或 CRT 的消息路径调用这些边界。 |
| A · `makeEntryDependencies(ProcessRole)` | 由角色入口链接且仅有一个定义。提供 005 的 `LogPlatform` 工厂和本地生命周期所有者。B 增加 006 端点工厂及启动上下文，C 增加接收各方的业务端口。角色由入口常量确定，不能从参数、路径、环境或对端取得。正式工厂使用 `windows::makeLogPlatform()` 和 006 固定命名工厂。 |
| A · `QtMessageGuard` | 005 提供。入口主线程以最外层局部对象持有，先于应用构造、晚于应用恢复，不可复制或移动。既不转给工厂，也不由 `EntryHost` 销毁。 |
| A · `EntryHost` | 在保护和应用作用域内持有日志、桥、运行环境、管理线程和本轮结果。按角色接收初始化与释放函数。主线程 `start` 只允许一次，`requestShutdown` 可重复，`takeResult` 在完成后取 `EntryResult`。主线程拥有 Qt 对象，管理线程拥有资源回收，二者不交叉销毁。 |
| A · `EntryResult` | 分列启动、业务清理、通信排空及日志状态。启动和清理各区分成功、失败、未确认和不适用。通信区分未打开、已排空和等待中。日志保留 005 的不可用、完整、不完整或仍在等待。`EntryHost` 只在退出准备完成后交出各阶段结果。主线程在其外追加保护恢复结果，才确定进程退出码。 |
| B、C · `RoleRuntime` | 每进程一份，绑定固定角色。接收本地 `attach`、`query`、`stopReception`、`shutdown` 等具名意图，只有相应角色能调用。通过 `onReady`、`onMessage`、`onRequestFinished`、`onInputInvalidated`、`onClosed` 与独立的 `onDiagnostic` 使用 006。只向本地所有者返回值和终态，不泄露管道、原始发送接口、日志路径或可变业务对象。 |

**无授权运行上下文。** 生产入口每次都走上述真实初始化、角色对象与退出流程。当前没有 T04c、T05 提供的启动决策。正式所有者报告 `Idle`，角色初始化完成后下一次事件循环调度发起本地关闭，替换 004 直接调用 `quit` 的计时器。此路径不尝试占用名称或碰其他实例，不读入合成实体或默认绑定。本角色日志按 005 正常写入。后续调用者用同一入口的本地所有者交付 `Attach` 和经核验的启动证据，明确请求结束才关闭。一个已请求接入但缺少必要证据的上下文应返回失败，不能转成正常空闲。没有从任意命令行、环境或外部文件选择测试模式、注入句柄或切换角色的生产接口。

### 启动和线程归属

1. 先保留 004 角色名和本进程号的检查，失败直接 `EXIT_FAILURE`。检查只用原生值。主线程在任何 Qt 应用、类别初始化、资源和工作线程前无参构造 005 的 `QtMessageGuard() noexcept`，立即检查 `installed()`。它在 Debug 先注册窄、宽 `_CRT_ERROR` 保护，再保存原 Qt 处理器并安装静默处理器。Release 只做 Qt 保护。任何一步失败由 005 回退已取得的注册。入口不再建应用、线程、写者或桥，直接非零退出，不打印原文或虚报启动。正式工厂和其他模块不得另装、替换或探测处理器。两种构建均不改致命消息的退出语义，Debug 对同进程其他 `_CRT_ERROR` 也会屏蔽原文。

   保护有效时 Widget 构造唯一 `QApplication`，其余各自构造唯一 `QCoreApplication`，按角色设应用名。先启动管理线程，仅由其创建、启停和销毁 `ProcessLog` 及桥。通过链接工厂产生后端（正式实现为 `windows::makeLogPlatform()`），交给 `diagnostics::ProcessLog(role, std::move(platform))`。对唯一写者调用一次 `start()`，默认详细关闭，向接收端提交 `process.start/begin`，不等待写盘。管理线程用同一 `EventSink` 构造 `QtLogBridge`，检查 `installed()` 后通知主线程。`StartResult::Started` 只说明可接收，桥和日志提交均使用 `ProcessLog::sink()`。`Unavailable` 时仍用该空接收端安装桥。若未能创建写者对象则使用默认 `EventSink{}`。`InvalidRole` 属启动失败。写者能否写盘不能证明过滤已生效。
2. **过滤确认是启动条件。** 只有本次桥确认安装且未锁存停止才继续。构造失败、未安装、确认缺失或迟到时不进入资源、窗口和业务，不开端点、不记就绪。管理线程构造桥并单次发布结果，异常转为失败。主线程以单调时钟从提交安装起给 5 秒确认预算，先到的失败或超时锁定退出，仍须保留在途管理任务直到完成和回收。若接收端可用，直接提交 `process.start/failed` 和 `unavailable`，不使用 Qt 打印。按第 5 节释放已获取的资源，保留静默保护直至 Qt 销毁，非零退出。提前主动停止独立按取消结算。进程内只尝试绑定一次，即使失败或解除也不重绑。处理器内不执行测试回调、格式化、分配、Qt 调用或打印，不在日志实现内使用 Qt 日志宏。`QtMessageGuard` 第一次尝试须早于应用对象，`QtLogBridge` 仅在同一进程的保护有效、应用存在且已装静默处理器时首次绑定。

   过滤确认后执行角色初始化。保留 Service 的 `kRemoteProfileId` 与 14 个非空普通键检查。Widget 在 GUI 线程创建隐藏的 `MainWindow`，不显示、不加临时文案。A 在桥确认后调用一次具名角色初始化，完成通知回主线程。此时仅保留 004 的角色检查和建窗，不引用 008 B 的头或目标。后续 X 在原初始化位置插入异步资源会话。若 008 C 已通过对应入口接线审查，Widget 在就绪后应用样式再建窗。资源诊断留 T04c，不重复装桥。设置 Widget 的最后窗口关闭不自行退出。启用运行环境后记 `process.ready/ok`，只表示本地可处理意图。初始化失败记录对应 `start` 或 `ready/failed`，转入同一清理，不记就绪成功。
3. Qt 主线程仅处理窗口、短生命周期通知和应用退出。B、C 用一个独立角色调度线程串行维护本地状态，消费 006 的有界邮箱及本地意图。每个端点沿用其通信线程，日志由独立写线程处理。另一个管理线程负责 `waitClosed`、线程回收、桥解绑、日志关闭等可能等待的事项。创建管理者应先于其他可等待资源。管理者启动失败时尚未启动日志或通信，结束应用作用域并按第 5 节恢复保护，非零退出，不在 GUI 上补做等待。
4. 主线程以一次性状态位登记停止，先于启动到达也要保留。角色调度器看到停止位后不得再发新业务，仍继续传递必要的停止、撤销和结算。正常应用退出通过第 5 节完成。主线程不等待 I/O、互斥、队列空位、通信完成或日志刷盘。

## 2. B · 实例与角色端点 · AC-03、AC-04、AC-09

### 可信来源

`LocalInstance` 由系统取得本进程实际 PID、进程创建 FILETIME、用户、登录 SID、会话、普通权限及固定角色映像。已知对端用 `KnownPeer` 持有只查询与同步的进程句柄及从该句柄核实的实例。持有者保留至对应端点完全排空，接收实例还须留到清理及撤销结算。共享只读引用不转移关闭责任。所有检查在工作线程执行。Windows 适配用创建返回的进程句柄或所有者保留的原实例句柄，核对活性、PID 与创建时间。禁止提权、按名称搜索、单凭父 PID、命令行或消息声明补证据。

每次 `attach` 先核对角色和 `ipc::channelEndpoints`。已知句柄使用 `GetProcessId` 和 `GetProcessTimes` 的创建时间高低字合成 `ipc::ProcessInstance{pid, createdAt}`，以零等待检查进程活性。只向 `EndpointSpec{role, channel, side, expectedPeer, bindings}` 交付该值。006 自行从管道取证和复核，不能把进程句柄数值当作实例。下表规定证据的来源。无已知实例时，只能在表内允许发现的一端，由 006 从本地管道句柄取得证据并核验后固定。所有端点仍要做 006 的本机 ACL、映像目录与文件标识、令牌、会话、活性、管道 PID 和本地连接代次复核。Watchdog 不监测或拉起 Widget。

| 通道 | 创建端所知 | 连接端所知 | 首个业务及依赖 |
| --- | --- | --- | --- |
| Management | Watchdog 接受经 006 验证的 Widget | Widget 可发现固定 Watchdog，已有启动证据须精确匹配 | Widget 在本地就绪后 `QueryService` |
| ServiceHealth | Watchdog 按实际启动句柄锁定 Service | Service 使用启动方交付的 Watchdog 句柄 | B 建立健康连接并为 Service、Watchdog 各注入一份空的 `ReceiverBindings`。C 沿用这两份实例，接入登记、撤销和进度值 |
| Settings | Service 接受经 006 验证的 Widget | Widget 可发现固定 Service，若已有实例须匹配 | 本轮 Widget 收到存在答复后请求 `GetStatus`，该答复本身无身份授权能力 |
| ReceiverControl | Service 按所启动 Receiver 的句柄、同代登记和预留构造 | Receiver 使用启动方传入的 Service 句柄 | C 登记确认后才创建，Service 用专用绑定入口 |
| ReceiverHealth | Watchdog 只从本进程 006 已核实登记取得许可和预期实例 | Receiver 在有效控制绑定后按 006 核实固定 Watchdog | C 仅 Receiver 发进度，无反向业务请求 |

已知父实例跨进程交付的接口只接受由启动所有者按固定槽传入本进程的只查询与同步句柄。在对端打开前与本地角色和系统映像核对，不接收任意整数冒充句柄，不沿用其他登录会话的凭据。测试如何交付见第 6 节。正式启动器如何建立这些句柄留 T04c、T05。重建时如何核实旧实例和意图留 T10。任何要求已知证据的入口缺证即拒绝。

正式端点调用 `ipc::makeWindowsIpc(role, channel, side)`。失败不启动会话。使用返回的 `WindowsIpc` 中的 `transport`、`clock`、`ids`，先保存并核对 `transport->localInstance()`，再移交传输所有权。保留时钟与编号源的共享引用供本代使用。以 `EndpointSpec`、上述三项、共享唤醒对象及常驻的 `ChannelEvents&` 构造 `ChannelSession`，使用默认 `ChannelLimits`。命名空间由正式工厂固定，现有管道名中 `v1` 与线上 `kWireVersion=2` 分属不同约定，不改名。涉及 IPC 的实现文件和头与 Qt 窗口代码分开，避免 Qt 的 `slots` 宏影响 `Progress::slots`。不用全工程开关改动既有 Qt 代码。

### 角色线程和回调

1. 每个 `EndpointOwner` 独占一个 `ChannelSession`、回调接收器和一次打开的上下文，键为角色内通道槽位与本地打开代次。每条通道最多一个占用中的槽。回调携带原代次，业务值还需核对接收代次、登记版本和凭据。旧回调只在原上下文结算自己的在途责任，禁止按通道名查找现任对象。重复打开返回 `Busy`，未完全回收前不得复用。连接中失败不投递候选业务。
2. 采用 006 的单消费者邮箱、独立失效位、完成槽、就绪与关闭通知，不二次复制帧。每个端点实现独立的 `DispatchWake`，`scheduleDispatch()` 只置本端点待调度位并唤醒角色线程，不内联分派。角色线程原子取走待调度位并登记执行中，轮转调用 `dispatchPending()`（每次至多 64 个通知），每次调用前后检查停止与失效。处理期间新唤醒留给下轮，退出后清执行中并复查。取走标记和登记执行中之间不得让 `quiescent()` 短暂为真。仅本端无已投递、无执行中且无进入中的唤醒时该方法才返回真，不以其他端点是否空闲为条件。只为本地意图增加固定槽，每种意图最多一项未消费，查询按两类分开。重复停止或退出合并，其他满槽返回 `Busy`。本地清理完成另占本代独立位置，不能被普通请求挤掉。GUI 只接收合并后的值通知，接收者销毁先断开并使本地版本失效。
3. `open`、`request`、`reply`、`publish` 返回 006 的受理结果。仅 `Queued` 的请求保存句柄并等待一次完成，普通业务立即拒绝时不等回调、不保留意图。第 4 节仅对已经承担的清理责任保留一次待办，`Busy` 不代表通信层已经受理。已受理请求按句柄和端点代次结算 `Replied`（含实际值）、`NotSent` 或 `Unknown`。入站请求仅以本次原句柄答复。遵守 006 每方向 16 个请求、每队列 64 条及 65536 字节的双限和控制专留容量。握手四步完成前不发业务，连接和应答超时用 006 的 5 秒预算。不用定时睡眠判定已就绪，不自行重发。
4. `onRequestFinished(RequestHandle, RequestOutcome, optional<Message>)` 以所属端点、`connection`、`serial`、`incoming` 和 `internal` 归属原操作。`Replied(false)` 和 `Replied(true)` 是文中简写，须取实际 `Replied` 且校验正确的应答变体和字段。不能把 `Unknown` 和 `NotSent` 视为否定值。`onMessage(ReceivedMessage)` 仅上交两类查询与已受理的单向值。入站查询保存原 `request`，只在原会话用 `reply`，不得从消息推断本地句柄。`CapacityReceipt` 只能移动，在拒绝、已消费、撤下或关闭时归还一次。两类只读请求按下表取值，答复前复查请求所属端点和状态来源的当前版本。状态不明、版本失效或答复提交失败时只通知本地未确认，不用旧值、默认布尔值或新增字段。入站句柄依 006 到期或随连接关闭结算。
5. 查询通道独立关闭。任一健康连接失效按 006 撤下相关许可和迟到进度。仅 ReceiverHealth 失效时保留登记。ServiceHealth 失效时 Watchdog 暂停原登记，Service 禁止新绑定，正在绑定的按第 4 节停止。已放行的控制流不因单独健康失联自动取消。仅把情况报告本地所有者，本项不执行重登记、重启、探测或自动恢复。

### 状态来源与单次查询

| 来源 | 核实与返回 |
| --- | --- |
| Watchdog 的 `ServicePresence` | 启动所有者提供当前实例证据与版本。已核实、仍存活的句柄为 `Present`，当前所有者已核实没有活动实例或已确认原实例退出且无接替时为 `Absent`。其余为 `Unknown`。只有前两种分别答 `servicePresent=true / false`。单凭缺失句柄、查询失败、启动中或单次握手失败均不证明不存在。 |
| Service 的 `ReceptionStateSource` | 本地业务所有者发布带版本的只读值，已确认运行中的接收为 `Receiving`，明确未启动或已停收为 `Stopped`，未能核实为 `Unknown`。只有前两种分别答 `receiving=true / false`。握手、心跳、登记、绑定和帧数量不提供该值。正式来源接 T05 业务，B 中合成来源独立于接收端，不写产品状态。 |

Widget 一次只受理一轮查询，重复请求返回 `Busy`。受理时分配本地递增且不回绕的轮次，清空上轮的存在与接收值。先以本轮 Management 端点和请求句柄提交 `QueryService`。仅匹配的 `Replied(false)` 结束为“已确认不存在，接收不适用”，不打开或请求 Settings。仅匹配的 `Replied(true)` 可以打开或复用当前 Settings 连接并提交 `GetStatus`。该请求成功后携带实得布尔值完成本轮。每步若未受理、超时、`NotSent`、`Unknown` 或失联，本轮只完成一次未确认并指明失败步骤。不得凭查询自行拉起、重试或改变接收状态。

Management 代次失效时清空两项，Settings 代次失效时仅清空接收值。若仍在查询，相关失效先完结本轮。原 IPC 句柄仍各自结算，迟到值不得产生第二次业务完成。发布和 GUI 消费前分别核对轮次、涉及的端点代次与结果有效位。上一轮的成功通知即使仍在 GUI 队列，也不能覆盖本轮或恢复已过期状态。T04c 决定后续展示。

## 3. B、C · 诊断适配与隐私 · AC-02、AC-05

每次打开前建立一个 `IpcLogAdapter`，固定本地角色、端点和打开代次，持有 005 可复制的 `EventSink`。其生命周期覆盖最后一项 006 通知。生产者只调用 `trySubmit`，不等待文件、格式化或重试业务。适配只用 006 的封闭 `onDiagnostic` 事件和本地生命周期信息，不接收业务负载，不从 `onMessage` 重造请求号。

| 事实 | 005 事件及唯一来源 |
| --- | --- |
| 打开和断开 | 端点受理打开记 `ipc.connect/begin`。`Connect/Succeeded` 记 `ipc.connect/ok` 并开段。`Connect/Failed` 记 `ipc.connect/failed`，不分段，无断开事件。未受理 `open` 时由调用者记一次打开失败，无通知承诺。就绪后的 `Disconnect/Succeeded` 仅对应主动关闭且正常排空，记 `ipc.disconnect/stopped`。`Disconnect/Failed` 一律记 `failed`，包括对端先关、传输异常或排空错误。不得因计划退出覆盖实际失败。`onReady`、`onClosed` 均不重复记。 |
| 请求与回复 | 仅使用 006 对实际发出和校验受理的请求、回复所给的 `Diagnostic::correlation`，完整映射见下。发起端与受理端各一次 `ipc.request/ok`，发送和接收回复的端点各一次 `ipc.reply/ok`。写入完成不证明对端读到。`Queued`、`NotSent`、`Unknown` 和应用回调不补成功记录。合法否定答复仍可关联，业务失败另记。 |
| 单次编号不可用 | 只接受 006 的 `onDiagnostic(connection, diagnostic)` 中的 `(CorrelationUnavailable, Failed, TraceUnavailable)`，即 `DiagnosticEvent`、`DiagnosticResult`、`DiagnosticReason` 的对应枚举，`correlation` 为空。映射为 005 的 `EventKind::CorrelationUnavailable` 即 `diagnostics.correlation`、`result=failed`、`reason=unavailable`，不含任何扩展、错误码或头字段。它表示诊断失败，不是业务拒绝或断管。 |
| 拒绝或异常 | `ipc.reject/rejected`，只带受限原因、适用的真实错误码。握手、拒绝、状态变更和单向事件都无关联组。关闭原因不明记 `unknown`，不猜测故障进程。 |
| 快照、进度及清理 | Service 真正消费有效快照记 `input.receive/ok`，遵守 005 限流。本地失效清空记 `input.cancel/cancelled`，清理结果记 `process.cleanup` 与对应 `stage`。不生成映射、派发、系统释放或恢复成功事件。有效快照和进度的详细统计由第 4 节各自的最终消费者单独提交。`Disconnect` 的 `writtenFrames`、`acceptedFrames` 包含查询、控制、进度等业务帧，仅作 006 传输核对，不映射为任何详细计数。 |

**详细统计的口径。** B 只有查询，不能生成 `detail.frames` 或 `detail.heartbeats`。C 的消费者只向本角色的同一 005 接收端提交无负载增量，不经 IPC 诊断或第二条异步队列转交。每次消费当场调用一次 `EventSink::trySubmit`，仅含下表的 `EventKind`、`Result::Ok` 和 `count=1`。禁止附带关联组、身份、用途、时间样本、探测号、任务槽或原始内容。

| 角色与触发点 | 005 事件 | 排除项 |
| --- | --- | --- |
| Service 出队复核通过并实际消费一份 `UsageSnapshot` | `Frames`，即 `detail.frames` | Receiver 发布、入队、被撤下或过期、拒收、控制消息、查询和进度均不计。有效空帧和多键帧均各计一次。 |
| Watchdog 复核并实际接收一份 `ServiceProgress` 或 `ReceiverProgress` | `Heartbeats`，即 `detail.heartbeats` | 发送端、无效或过期许可、探测完成数量和单独任务槽均不计。无进度时不产生计数。 |

沿用 005 的详细开关与写者。以消费点提交时 `trySubmit` 对实际开关的读取为准。关闭时返回 `Suppressed`，不留待补的增量。开启时正常发布为 `Accepted`，只由 005 写者按种类汇总，已接纳的增量可在关闭详细模式后才落盘。不得在入口累积、跨开关追补、断开时反推，不能因提交失败重试消费。生产默认关闭，配置接线由后续任务负责。B6、C4 仅在隔离程序内由管理线程按测试所有者的具名意图调用既有 `ProcessLog::setDetailed`，按第 6 节用本轮测试事件确认设置完成后才放行下一份合成进度或快照。无生产开关、配置访问或新增协议。

**关联。** 每进程共用一个不回绕的非零 64 位递增分配器。每个 `EndpointOwner` 仅在收到原代 `Connect/Succeeded` 时分配一次 `span`，早于第一条合法业务诊断。失效可比 `onReady` 先分派，业务通知也可能比对应日志早到，均不决定诊断段。封闭后旧接收器不再向新段提交。缺少可靠上下文、编号耗尽或关联字段无效时省略不合法的记录，记本地受限诊断失败，不补号、不回绕、不改变业务。不得让后续请求先于本端就绪事件进入日志。

**从请求到日志。** 以下职责按 [006 第 4、6 节](../006-local-ipc/plan.md) 和 [005 第 2 节](../005-process-logging/plan.md) 分配。正式组装层不读写原始帧，不分配或补填请求号及诊断编号。

1. 006 的 v2 仅对业务请求及答复在 40 字节基础头后加 16 字节扩展，正文从偏移 56 开始，`payloadSize` 仅计正文，最多 1008 字节。握手和单向事件仍从 40 开始，无扩展。总帧上限 1064 字节，保留更小的分类上限。以消息类别确定头长。四角色同版，拒绝 v1，不在入口回退。
2. 新请求首次写前由 006 单独随机取 `traceId`，至多四次，拒绝失败、全零和本进程在用冲突。它是非秘密的一次性诊断值，不从其他标识或内容派生，不用于授权、路由、判重或授予重试。合法否定、自动及手动答复、同一请求的协议内重试均原样沿用。009 不主动重试。重连同号、新号停收复核都是新请求，重新取值。
3. 只有 006 通过原有校验、确认发送或受理后交付的 `ValidatedRequest{channel, initiator, requestId, traceId}` 能构造 005 的 `RequestRef{channel, initiator, requestId, span, traceId}`。显式按名称将 `ipc::Channel` 的 Settings、Management、ServiceHealth、ReceiverControl、ReceiverHealth 映射至 `diagnostics::ChannelTag`，后两项在两边枚举顺序相反，禁止整数强转。`ipc::SubmitResult` 和 `diagnostics::SubmitResult` 也必须分开处理。按 005 方向表核对角色和非零 `requestId`，答复沿用原发起者。Widget 发起两个查询，Service 发起登记、撤销、绑定和停止。ReceiverHealth 无引用。`traceId` 是非全零 `std::array<std::uint8_t,16>`，按下标原样拷贝，由 005 按原字节序每字节输出两位小写十六进制，共 32 位。五字段同时出现或全无。本端 `span` 不上管道，不要求对端相同。本项无父子转发，不发 `handoff`。
4. 四次取值均不可用或无占位时，006 使用 16 字节全零标记。只在线上原样回显。双方只在各自本应记请求时各报一次上表的降级事件，即发起端整帧写成功、答复端受理时。未写不补记，答复阶段不再报一次。006 在普通诊断槽满时用前置数和尾数保留每次通知，009 逐次转交，不自行合并、重建条数或把一次失败改为多次。本次请求及回复均无 `ipc.request`、`ipc.reply` 和任何关联引用，不把零号传给 005，不影响业务答复、失效、清理、撤销、超时和退出。
5. 任何答复须由 006 逐字节核对扩展。有效值不同、有效与全零互换均属错误回显。已通过的方向序号正常推进，原请求保持原期限，不结算、不记成功、不授权或确认清理。接收端只接无关联的拒绝诊断。期限内后续同请求且全部匹配的应答可结算一次，否则照原规则超时或关闭。

**配对判据。** 005 按 `(role, runId, span)` 和本地 `seq` 分段，先按 `(channel, initiator, requestId)` 要求双方各唯一一段，再逐段要求方向正确、各有一条请求及随后一条答复。四条记录的 `traceId` 完全相同且无冲突才可确认。不同连接各残留一端时，三元组相同仍需核对该编号。即使编号不同也不拆分同一候选键的多段去拼配。缺项、旧版无编号、已知损失、重复、同号多段、顺序不明、同一编号指向不同候选或冲突段均不能确认。禁止按墙钟、跨端段号或最近记录拼接。该判断只服务于诊断，无法排除不可观察的随机碰撞或同账户伪造。

**两端分别保序。** T02 以 006 受审契约和实际代码确认同一端点的诊断按本地就绪、合法请求、对应回复、最终封闭的因果顺序串行通知。发起方必须先收到真实发送事实，再收到该号回复的诊断。答复方必须先收到合法受理的诊断，再收到相应答复发送的诊断。实际回复读取可能早于本地写完成回调。此时 006 只在该在写项内暂存早到的回复诊断，业务照常结算。匹配写完成且整帧成功时先发请求诊断、再发回复诊断。无法证实发送或请求诊断无法交给 009 时，不发该端孤立的成功回复诊断。此约束按各自请求生效，允许无关请求交错，不要求跨进程时钟一致。业务及清理不能等日志。

009 在每次有序诊断回调内直接提交一次，返回后再处理下一条。由 005 按发布顺序赋 `seq`，两端分别核验 `seq(request) < seq(reply)`。不从提交返回值、入队、超时或未确认补出发送事实，不在读盘后重排。`Accepted` 是发布，`Suppressed` 只适用于关闭的详细统计。`Dropped / Rejected / Closed` 记本地损失，不补发。005 不保证掉写后配对完整，缺行仍按未确认处理。

**失败映射。** 006 `DiagnosticReason` 中 `Identity / Protocol / Timeout / Transport / Capacity / Clock / Binding / Closed` 依次映射为 005 的 `identity / format / timeout / interrupted / capacity / invalid / unconfirmed / cancelled`。失败或拒绝只有非零 `systemError` 才设 `errorCode`。成功 `None` 不附原因。`TraceUnavailable` 仅走上表降级。无法辨别的失败用 `unknown`，不从 `Protocol` 猜测更具体原因。入口自身确定的未就绪、忙和结果不明分别用 `unavailable / busy / unconfirmed`。仅警告与错误带原因。未知枚举不透传。详细关闭、写者不可用、提交丢弃、降级及恢复均不额外输出。禁止身份、进程号、真实设备信息、路径、实体、会话或连接号、原始输入、消息头和正文、采集计数、按键或动作、配置、凭证、草稿、恢复材料、录音、识别文本、Qt 原文及异常串，包括其摘要或变相编码。

## 4. C · 接收、进度与停止 · AC-04 至 AC-09

### 所有者与数据流

沿用 B 的两份 `ReceiverBindings`，再为 Receiver 创建一份。每个后台进程只持有一份，注入本角色涉及的所有后台端点。通过 006 提供的操作和不可变版本快照协调。三份对象只经认证消息同步。应用层只保存本代上下文、请求句柄、清理事实和交付结果，不维护第二份可放行的会话表。`acceptRegistration`、`acceptRevocation`、`acceptBinding`、`healthPermit`、`allowBound` 等均为 006 私有操作，不在入口或测试中调用。不得引用恢复内部头、持有 `ReceiverRecoveryOwner` 或替 002 T10 授权迁移。

| 步骤 | 调用者与输入 | 继续的必要条件及输出 |
| --- | --- | --- |
| 1. 预留和登记 | Service 所有者交付已选档案、64 个小写十六进制字符的实体键、已核实的 Receiver 实例、快照消费者及清理端口。`reserve(*ids, entity, service, receiver)` 成功后保存 `reserved()` 的原始 `shared_ptr<const BindingView>` 至本轮结束，再经本代 ServiceHealth 调 `registerReceiver()`。 | 无遗留未确认、所有端口齐全、档案精确匹配时才预留。Watchdog 端 006 自动复核本次 Service 和 Receiver 活句柄，登记后才给 `Registered(true)`。不向 Watchdog 交付实体键。 |
| 2. 绑定 | Service 收到已校验的 `Registered(true)` 后复取同代 `registered()`，确认许可才创建 ReceiverControl，就绪后复核一次并调用 `bindStream()`。Receiver 的 006 实现从受信 Service 控制握手取得代次并核对绑定，自动应答。 | Receiver 仅在成功答复写完且 `InputLease` 放行后才能发布。Service 仅在收到匹配 `Bound(true)` 且凭据有效后接收。绑定确认不触发设备访问或改变设备状态。 |
| 3. 健康 | Watchdog 按有效 `registered()` 取得已登记的 Receiver 实例，作为 `expectedPeer` 创建 ReceiverHealth。Receiver 仅在已绑定且允许输入后打开连接端。两端均调各自新建的 `ChannelSession::open()`，006 自动核对健康许可。 | Watchdog 在进度最终消费前复核实例、登记版本、代次、本次连接。不得等待进度来确认控制绑定，控制数据不以心跳到达为前提。 |
| 4. 交付 | `SnapshotSource` 仅在原控制凭据放行时交出完整已解码快照，经 `publish` 到 Service。后者通过 `SnapshotConsumer::tryAccept` 移交快照值、只读凭据和 006 容量凭据。 | 有界消费者返回 `Accepted / Full / Closed`。接受后拥有凭据到实际消费或撤销。未接受、当前有效输入生产或发布失败时立即对原 `InputLease` 调 `invalidate`。尚未放行的试投和正常停止后的撤销不记作丢帧。 |
| 5. 停收 | 只有 Service 发起 `requestStop`。双方失效回调传给各自 `CleanupOwner::begin`，参数为原代次和原凭据。完成回传 `Clean / Unconfirmed`。 | 以原端点和原代次分别核对，按下文流程撤销并归还。停止、销毁、故障若相遇仍只触发一次本代本地清理。 |

**没有业务回调的状态变化。** 登记、撤销、绑定和停止由 006 处理并回复，不能指望 `onMessage` 通知。角色调度器在每次分派后检查下列本代条件。Watchdog 在 ServiceHealth 活动且尚需观察登记期间、Receiver 在本地控制就绪且等待放行期间，另以可被新意图或关闭唤醒的 10 毫秒单调时钟限时等待复查。每角色只保留一个到期点，不建新线程、不空转，不将时间经过当作许可。健康通道每个有效登记只尝试打开一次，已关不自行重连。

- Watchdog 只从 `registered()` 取得有效、`instancesAlive()` 为真、`registrationConnection()` 匹配原 ServiceHealth 的登记。Receiver 只在同代 `registered()` 有效且实例、`controlConnection()`、`session()` 及控制 `lease->permitsInput()` 同时相符时开始健康连接和接收准备。未放行、已停、凭据封锁或清理中均不启动。单纯看到 Receiver 端已有绑定视图尚不足以证明答复写完。
- 打开控制、绑定、打开健康端点、作废登记和清理都可能换版。每步重新取得本进程的当下视图，不要求各端版本号相同，也不要求初始预留视图仍有效。初始视图只作首次登记失败时的本地撤除凭据。进度消费使用 `ReceivedMessage::progressPermit` 的原视图，按所属连接分别核对登记或健康版本、实例及存活，不能用另一通道的版本替代。服务端实际交付和发布快照只看当前控制代次及有效的放行凭据，避免把单独的健康失联当成控制中断。
- 许可作废先赢时，006 取消仍未就绪的控制候选。若已就绪而未放行，包括 `onReady` 仍在邮箱、尚未调用 `bindStream()` 的空档，006 主动占停止槽，按实际提交点分别结算在途绑定。009 锁存本代停止、禁止新绑定并接管自动停止。若 `Bound(true)` 已核验且凭据放行先赢，则仅作废相应健康许可，继续原控制流，不重新登记或放行。未核实的暂停或恢复责任不交给新连接。

**进度。** `ProgressSource` 交付所属任务循环已经完成的有界槽值，Service 三槽来自控制、按键、动作，Receiver 两槽来自接收、控制。通过本角色健康端点 `publish(ServiceProgress{...})` 或 `publish(ReceiverProgress{...})` 交付 006 的 192 字节进度体、真实进程 PID、创建时间、登记代次与汇总后的 QPC。在用任务使用有效 `WorkPhase`，无待办时时刻与期限为零，不适用槽全零。本端无来源不构造进度，通信线程、计时器和 Watchdog 都不能代答。Watchdog 在消费点复核原连接和进度许可后更新所属实例和当前版本的只读事实，同时按第 3 节为本份合法进度提交一次心跳增量，不判定存活质量或重启。第一阶段夹具使用五个独立的合成任务循环分别完成一次探测，保留来源及原值。实际探测调度和分类处理留 T10。

**时效。** Receiver 在合成采集入口取同机 QPC，保留原计数、策略版本、用途集合、逐键结果与按下版本。提交 `UsageSnapshot` 时填本代 `receiverSessionId`，方向序号由 006 在实际写前分配，接收方从已校验的头获取。006 校验写入和业务入队。Service 消费者出队时再检查原凭据、代次、单向顺序，以及 `checkInputTime(capturedAt, previousCapture, now, limitTicks)`。前次值仅来自同代已消费帧，初次无前值，初始限额为一秒的原始频率计数。上限包含等号，允许未来 1 tick，相同计数可用。计时失败、倒退、超前更多或超龄均作废当前流。当前值在最终受理时再次查原凭据，以该判断作为消费与停止的先后界限。Service 只在最终消费成功时按第 3 节提交一次快照增量，`tryAccept` 的入队成功不计数。已进入的消费须在清理完成前退出。失效后撤下未消费值，不为静默长按补松开。T06 和 T08c 后续在实际出队及分发点继续复核，本步不做集合差分或系统动作。

### 停止早于登记或控制就绪

Service 受理停收或进程退出时，先在本代串行上下文锁存不可撤回的停止位，禁止新工作和新消费。所有接续点都复核它，包括登记请求、打开控制端点、处理就绪、提交绑定和接收迟到结果。停止时的原登记句柄、原端点和未结束工作由该代继续持有。不能因尚未收到回调推定没有在途任务。

| 停止时的实际情况 | 处理与责任 |
| --- | --- |
| 尚未提交登记、提交未受理 | 不再提交，不等不存在的回复。核实本地清理后按下文释放首次未受理的预留，不发撤销。 |
| `RegisterReceiver` 已受理 | 保留并排空原请求，等其**唯一终态**。完成回调返回、原槽归还且在写项已回收后才可按下列分支发撤销。原连接失效仍按 006 结算。不得另发登记或在同一连接先发撤销再等旧登记。 |
| 登记 `NotSent` 或 `Replied(false)` | 分别记录未发或明确拒绝。仅对首次登记按下文本地释放原预留，不发撤销、不改变其他登记。 |
| 停止后收到有效 `Registered(true)`，或登记已确认但尚未打开控制 | 只按原实例、版本和代次撤销这份未绑定登记，不创建控制端点、不启动绑定。 |
| 登记 `Unknown` | 按可能已登记保留责任。未发过绑定且原 ServiceHealth 仍可信可用时申请一次同代撤销。只以匹配的撤销成功解除，失联或撤销失败进入未核实关闭。迟到登记回复不授权、不改变已结算终态。 |
| 正在打开控制端点 | Service 直接调 `requestStop()`，在 006 内与握手就绪使用同一个串行裁决点。取消先赢返回 `OpeningCancelled`，阻止将来就绪，关闭候选，无请求句柄，本端无输入失效、无停止帧。等待候选关闭并按未发绑定撤销。若本地就绪先赢，即使 `onReady` 尚未分派，也使用同代 `requestStop` 专留槽，走下节的完整控制停收，不提交绑定。 |

仅首次登记未受理、`NotSent` 或 `Replied(false)` 可在完成槽归还、本地工作已清理且等待许可的 Receiver 已核实结束或从未启动后，调 `ReceiverBindings::releaseUnregistered` 传入原始预留视图。`Released` 才结束本轮。`Busy` 等原操作结算后按最新事实重判。`Invalid`、`NotPermitted` 或清理未核实则保留责任，禁止新预留。已登记和结果不明均不可走此路径。不能只凭进程退出推断已清理。已登记或登记不明时，在本代本地任务核实为 `Clean` 后调一次 `confirmLocalCleanup(session)`，仍需核对远端结果及撤销。未建控制时先核实本地没有接收工作及等待许可的 Receiver 已结束。不能用它解除未登记预留。

**登记与撤销的等待。** Watchdog 的 006 通信线程按原 ServiceHealth 输入顺序核实并处理登记、撤销，按各自原期限自动回答，不转交入口二次提交。Service 的 `onRequestFinished` 只保存终态，业务接续在本次 `dispatchPending` 返回后进行。006 的原登记或撤销占位须同时满足终态已定、完成槽已归还、实际在写项已完成或取消回收。早到的合法答复仅满足第一项，回调返回不证明第三项。009 不接触内部占位，也不以诊断行证明其归还。

1. 本地撤除或撤销所需前提成立后，若 `releaseUnregistered` 或 `unregisterReceiver()` 返回 `Busy`，仍无本次受理、无句柄及发送。仅对原操作保留一个等待位置，使用上述调度器每 10 毫秒及相关通知后复查。首次遇忙起固定 5 秒单调预算，不重置。每次重查须仍为原凭据或原实例、代次及原 ServiceHealth 对应的 `pendingRevocation()`。资格消失、明确拒绝或期限已到即按未确认处置。若原请求已经 `Queued`，绝不再提交，答复期限完全由 006 管理。
2. 本地撤除只认 `Released`。受理的撤销只认同代 `Unregistered(true)`，此时立即发起控制关闭。真实成功结果单独保留。还需确认本地已清理、控制已排空以及 `pendingRevocation()` 为空，才说明 006 已归还本轮责任。只在原上下文检查，禁止用试探新预留来检测旧占位。若仅余原占位，沿用 10 毫秒复查，从其他条件齐备起固定 5 秒。届满报告回收未确认，保持封锁，继续持有原对象并排空，不重发撤销、不掩盖远端已确认事实。已启动的任务永远以实际回收为释放条件。

握手两端分别按本地真实状态决定是否已有 `InputLease`。对端可能已就绪而本端尚未就绪。对端因断开封锁其已有凭据、发一次失效并清理。未就绪一端不产生输入失效。已经失效的端点沿用原清理，迟到的 `onReady` 只结算通知。以 `requestStop()` 的原子裁决为准，不能以 `NotReady` 加单独关闭替代。测试启动方在未建控制连接时仍要取消等待许可的 Receiver，核实其结束，不许子进程一直等待。

### 已就绪控制流的停止和撤销

1. Service 调用 006 专用 `requestStop` 封锁原凭据，不用普通请求或直接 `invalidate` 代替有确认的停止。Receiver 收到有效停止立即封锁。失效优先于普通投递，两个端点各自仅从第一次失效开始一次本地清理。清空 Service 未消费值、归还容量，Receiver 停源并等源回调归零。已就绪未绑定也须由所有者核实为空。
2. 未写的绑定结算 `NotSent`，绑定写已提交而结果未定时结算 `Unknown`。明确拒绝、超时及登记许可丢失照 006 原规则处理。006 自动停止时，入口按 `onInputInvalidated` 及 `onRequestFinished` 中的原连接、`internal=true` 和序号收回该内部操作，不假定有主动提交返回值。已封锁或正在等内部完成时，迟到的 `onReady` 不再提交绑定或停止。`Busy` 合并原等待，`AlreadyConfirmed` 仅认可该代 Receiver 清理。迟到的 `Bound` 不能重开。合规在途帧验序后丢弃。
3. Receiver 收到正常停止并失效后只以同代实际结果调用 `reportCleanup(*lease, clean)`，失联和异常关闭仍清理但不得据此伪造停止确认。按 006 在收到停止 4 秒仍未确认时回 `clean=false`。首次答复后不得自行重启接收或抢先断开。Service 分别等待 `Stopped(true)` 与本地 `Clean`。Service 本地清理从锁存本次已就绪停收起给 5 秒单调时钟预算，提前失败按实际结果立即处理。该预算只决定能否报告成功，不能用来放弃未退出的工作。请求的写入、应答预算沿用 006。
4. 两项成功才经原 ServiceHealth 调 `unregisterReceiver()` 提交一次 `UnregisterReceiver`。未建控制或候选取消且未发绑定时按上一节处理，不虚构 `Stopped`。Watchdog 端 006 仅对匹配登记执行撤销、作废对应许可并自动回复。原许可失效后撤下未消费进度，ReceiverHealth 发起关闭。两通道排空与答复没有额外先后承诺。Service 收到匹配的 `Unregistered(true)` 后关闭 ReceiverControl。撤销、本地清理、控制关闭及原占位归还都确认后本轮成功，才允许下一轮预留。不适用的步骤明确记不适用。启动方另核实 Receiver 进程句柄。停止接收保留 Settings、Management 和仍有效的 ServiceHealth。

### 未确认结果与关闭

`StopResult` 以本代一次停收操作为单位，分列 Receiver 确认、本地清理、登记撤销和通道回收状态。操作成功或未确认只向本地调用者结算一次，保留实际原因和未完成项。先报告未确认时可列“正在排空”，后续排空更新资源状态，不补发成功结果。重复停收不等于显式复核。

| 首次未确认的事实 | 立即处置及后续边界 |
| --- | --- |
| Receiver 的 `Stopped(false)` 或停止答复超时 `Unknown`，原控制仍可用 | 通知远端清理未确认，本代保持封锁，继续本地清理，不撤销。只在本地已清理、原完成槽已归还、原连接仍有效、未要求退出时，允许所有者**另行显式**提交一个新号停止查询。原操作不再等待，不自动重发。Receiver 可按原凭据更新复核事实，只回复已有结果，不再调用清理。新查询成功才按正常流程撤销。决定结束核实、原控制失联或进程退出时立即关闭并保留待核实状态。停止本身未发出或控制异常关闭则直接走未核实关闭，不假设已停。 |
| 已有 `Stopped(true)`、本地 `Clean`，但撤销拒绝、明确未受理、忙等待到期、未发出、超时或失联 | 保留两项成功及撤销未确认的事实。立即通知撤销失败，**即使控制管道仍通也发起关闭**，不再发停止查询或撤销重试。Watchdog 只依据实际登记处理，不能因答复丢失假定登记仍在或已撤销。 |
| Service 本地 `Unconfirmed` 或本地预算到期 | 即刻报告本地清理未确认，禁止发送撤销或重查停止，立即启动控制关闭，不再等待远端成功。若原停止尚在途则按 006 结算，已确认的 Receiver 结果如实保留，远端成功不能代替本地核实。 |
| 断管、当前流损坏或消费失败 | 立即封锁并按 006 异常关闭，不等对端应答。Receiver 主动停源，Service 取消消费。各自清理一次，不能从管道关闭推断业务成功。 |

后续发生强制关闭条件时优先关闭，不能因首个结果已发而跳过。所有未核实关闭均拒绝下一轮预留与自动重启，按第 5 节排空控制端点。Receiver 关闭对应 ReceiverHealth，Watchdog 作废该健康连接，不能借健康断开擅自清除未核实的登记。仅在本代受控内存保留实例和版本、代次、已收到的事实、失败阶段和待核实项。活动任务仍持有必要的原凭据、回调、容量及句柄，直到真实完成和回收。若本地清理晚到，只归还原责任，不重复清理、不推翻先前终态、不自动解除封锁。物理资源可释放后不留悬挂句柄。后续由 002 T10 核实，009 不写恢复文件或把内部记录送入日志。

## 5. A–C、X · 从停止到销毁 · AC-01、AC-02、AC-08、AC-09、AC-11

1. `EntryHost` 按初始化、可用、停止中、排空、已结束单向转换。局部停收不触发进程退出。进程退出首先锁存停止意图、撤销新工作并记一次 `process.stop/begin`。有接收的 Service 先走第 4 节，保持必要的应答、撤销和清理路径。Receiver 不抢在停止答复前退出。Widget 只关自己的连接，Watchdog 不因 Widget 断开告警。此处处理已由所有者决定的关闭，不执行产品退出裁决。
2. 角色线程逐端点发一次 `close`，撤回普通投递，继续 `dispatchPending` 到每个受理请求结算、失效及最后一次 `onClosed`。接收器、原凭据和对应代次持续存活。管理线程对已开始关闭的连接执行 `waitClosed`，不占用角色线程。一次 5 秒超时只报告仍在等待，保留对象并继续同轮等待。只有 `Complete` 后且所有端点、合并唤醒、消费者和清理通知都已排空，才停止调度线程并回收线程、绑定、端点、实例引用。未创建的阶段直接跳过。
3. 业务与通信回调不能再进入后，通知主线程销毁窗口和所属 Qt 对象，再释放已装资源，向管理者确认。X 按第 7 节收回异步翻译任务，忽略过期的就绪通知。原资源未完成前不得建窗或记本地就绪。每个清理阶段记一次 `process.cleanup` 与 `stage=ipc / cleanup / shutdown` 的适用值，成功 `ok`，失败 `failed` 并附原因。最后记一次 `process.exit/stopped` 或 `failed`，该事件只表示业务和本地清理结果。
4. 管理线程按 005 销毁本次拥有的 Qt 桥。由桥完成封口、恢复桥安装前的静默处理器、等在途引用归零，三项都完成再按 005 对 `ProcessLog::close` 每次等待 1 秒。`Timeout` 继续等待同一轮，不重复提交末条。`FlushResult::Complete`、`Incomplete`、不可用写者的 `Closed` 各自如实记入结果，已启动写者意外 `Closed` 不能记成完整。关闭到终态再由管理线程销毁写者，严禁再向已关接收端记日志。不可分离线程、强杀或提前释放。失败退出和早停复用同一路径。
5. 主线程用具名 Qt 定时回调检查管理线程终结信号，确认其 Windows 线程句柄已终止后才回收线程对象，再退出事件循环、销毁应用。若外部提前触发 `aboutToQuit` 或 `exec` 返回，锁存同一停止，待主 `exec()` 返回后用限定收尾的 `QEventLoop` 调度本地完成通知，直到获得最终结果。不能在原退出槽中同步循环。不得在 GUI、通信线程或回调里做同步等待。正常空闲和已完成业务按 Qt 正常结果退出，必需启动失败、清理失败或未确认返回非零。日志单独降级不改变业务退出码，测试另查日志结果。主线程在 `EntryHost`、全部 Qt 工作及应用对象销毁后显式检查 `QtMessageGuard::restore()`。005 恢复最初 Qt 处理器并逆序撤销本次 CRT 注册，重复恢复幂等，析构仅兜底。恢复失败为清理失败，最终非零退出，不修改已关闭的写者或经 Qt 输出错误。没有成功构造应用的路径也先释放已取得的对象再恢复已安装的保护。所有提前返回同序。调用者须将外部异常终止与正常退出分别记证。

## 6. A–C · 隔离进程、证据及验证 · AC-01 至 AC-10

**构建隔离。** 仅在既有 `BUILD_TESTING` 分支为四个入口增加 `motedeck_process_<role>` 测试映像。继承正式编译与链接参数，用 `OUTPUT_NAME` 令每个文件同名于 004 的相应 EXE，目录固定为 `tests/$<CONFIG>/process/`，PDB 另放该测试树。测试入口的链接工厂只提供本地所有者、受限过程依赖和观察者，不定义另一套 `main` 或协议。[008 A](../008-ui-resources/plan.md) 已部署至 `bin/$<CONFIG>/translations` 和 `tests/$<CONFIG>/translations`，独立 A 不在子目录加载译本。X 增加两处隔离程序旁的同源部署。共用文件串行合入，A 不提前依赖 008 B。

以 `motedeck_process_tests` 作为唯一新增 GoogleTest 父程序，输出到 `tests/$<CONFIG>/`，依赖四个测试映像。私有链接 `GTest::gtest_main`、所需项目库、Qt Core 与 Kernel32。使用现有 `motedeck_configure_target`，按 004 的 `gtest_discover_tests` 指定 `DISCOVERY_MODE PRE_TEST`、`TEST_PREFIX process.`、`DISCOVERY_TIMEOUT 30` 和独立的 `PROPERTIES TIMEOUT 60`。原 `motedeck_add_test` 固定 30 秒，保留其他分组原值。将下述四个独立观察映像也加入父程序构建依赖。发现时不打开管道、写日志或启动子进程。常规隔离映像只从该父程序所在目录下的固定 `process/` 启动。下述独立保护观察用例只使用同级的 `process-guard/`，不参与联机测试。禁止退回 `bin/`。测试子进程环境只为 Widget 配置离屏平台，确认使用本次 Qt 对应插件。

**运行隔离。**

1. 父程序每个用例新建唯一临时目录、随机测试命名空间、仅本轮使用的事件和结果槽。测试专用目标复用 `tests/diagnostics/fixtures.cpp` 中的 `diagnostics::test::Sandbox` 生成隔离目录、锁前缀和登录组，以只读启动描述传同一根和前缀。子进程管理线程调 `platformForFixture(base, prefix)`，用 `LogPlatform` 包装器只截获 `tryDebugOutput` 和受控核对值，其他方法转交原平台。不得走现有 `runRoleFixture` 的独立主流程或使用其命令行。日志复用 005 隔离平台，使用实际 Windows 文件、测试前缀的写者与维护锁和隔离的登录组。B、C 仅给测试目标加入 `tests/ipc/windows_pipe_factory.cpp` 与 `windows_resource_observation.cpp`、Kernel32、Advapi32 和 Bcrypt。父程序用 `ipc::test::randomTestPipeNamespace()` 取本轮前缀，同一连接两端调 `makeWindowsIntegrationEndpoint(prefix, role, channel, side)`，仅传同一前缀，登录 SID 与固定通道名由 006 追加。该变体沿用四个同目录角色映像及生产身份、权限和消息边界。禁止改用单映像 `makeWindowsTestPair`，不可把可指定名称的工厂链入正式目标。
2. 父程序用 Windows 作业对象管理**本轮**进程，启用最后句柄关闭时结束本轮进程，作业句柄不向子进程传递。直属子进程先挂起创建，成功加入本轮作业再恢复。测试工厂仅从专用启动描述读取本次所需的继承句柄值。描述由测试启动方通过 `STARTUPINFOEX` 的句柄继承清单和测试进程专用参数中的只读映射句柄传递，测试工厂在 Qt 初始化后按固定版本、角色、长度及槽位表校验。保护观察构建在最外层边界用原生 API 提前核对本轮同样的固定描述，只取角色、观察用例和计数结果槽，以便验证未创建应用的早退路径，不启动 Qt 或线程。禁止在参数中传实体、消息、原始帧或日志内容。后代不得脱离本轮作业。启动使用固定绝对映像、隐藏窗口和显式继承清单。只传必需的只读启动资料、固定容量测试结果槽、同步事件及下述标准流专用句柄，启动 Service、Receiver 时另传启动方对应的只查询与同步的真实进程句柄。各自核对句柄类型、活性及访问结果。旧的继承副本立即关闭。任何隔离条件未满足则本轮失败并只按所持句柄回收，不扩大权限或接触同名进程。
3. A 用无接入上下文逐一运行四个隔离映像。B 的无 Service 独立用例只启动 Watchdog 和 Widget。Watchdog 的测试所有者在本轮全新、无后台服务的隔离上下文核实从未拉起或接管过 Service，向本地状态源交付确切缺席事实，不创建 ServiceHealth。其他 B、C 用例由父程序启动 Watchdog，Watchdog 的测试所有者启动 Service 并保留其真实句柄。先建立 ServiceHealth，再由父程序启动 Widget。C 首轮查询完成后，仅 Service 的测试所有者启动 Receiver 并保留句柄。Receiver 在被允许开始连接前等待本地启动通知，Service 发出该通知前必须已取得登记确认并提交控制端点创建，避免在等待登记时耗尽连接预算。所有者执行启动，`RoleRuntime` 无拉起代码。
4. 测试驱动用事件安排何时允许启动、查询、产生合成帧、停止和退出，不直接置就绪、登记、绑定、清理、撤销或退出成功。进程间业务值和确认只走五条管道。父程序为每个被观察角色单独保留只供核对的有界结果区，角色只写自己所属的阶段、计数、判定、退出结果及五帧的原始合成采集计数。直接启动方另在自己的结果区提交其所启动子进程的标准流判定及计数，单独按目标角色分槽。父程序在阶段完成后读取比较，禁止其他角色读取、反馈到业务或写入文件。真实身份和句柄只在本机检查，结果只报匹配与否。合成用途、结果与版本在源、消费者各自独立定义期待值。

   B、C 用测试传输的只读观察和 005 隔离平台确认原值到日志的传递。角色内各以固定 32 个槽比较受控场景的预期业务消息类型、顺序、16 字节扩展及对应日志字段，超限判观察失败。只在用例已知合法交互后核对成功记录，拒绝样本不得由观察器补出日志。比较完成即清空，仅回传判定和计数。业务路径无读槽权限。正常用 006 生产编号源，B5 和 D2 仅在隔离工厂中替换 006 的编号源，不从进程参数或驱动事件指定线上值。父程序在进程退出且写权归还后，使用 `diagnostics::LogReader` 与独立 `Sandbox::platform()` 对相应隔离日志副本调 `faultReport(RoleSet)`，逐组核对 `FaultReport::requests` 中的 `confirmed`、`segments` 和 `records`。阳性要求 `ReadStatus::Ready` 且快照完整、可采信。独立期望表核对结论，不能用测试自写匹配器代替。
5. B、C 在所有前置请求已结算后才要求退出。C 先确认正常停收、撤销和接收连接回收，启动方核对 Receiver 退出，然后继续 Widget 查询。之后 Widget 退出，Service 退出，Watchdog 最后退出。应用状态由本地所有者触发，不能以测试事件冒充协议应答。合法对端关闭仍按实际原因诊断，只有在对应业务全部结算且无未决清理时可按预定本地退出处理。意外断开不得补成功记录。
6. 每例总预算 40 秒，另预留 10 秒回收，均低于 CTest 外层超时。事件决定先后，超时只作失败上限。先通知受控退出，仍无法完成时只结束本轮作业并判失败。禁止用按名结束、后台遗留或整目录清空来制造通过。核对作业内无存活实例、各角色关闭计数、线程及句柄归还、同名测试端点和写者可重新取得、文件可独占重开。只清理本次已核实的隔离资料。

### 输出捕获和可观察性

1. 每个直接启动方负责自己创建的子进程，包括 Watchdog 启动的 Service 和 Service 启动的 Receiver。每个子进程的 stdout、stderr 各建一条匿名单向管道，读端不可继承，启动时按 `STARTF_USESTDHANDLES` 指定两条写端和只读的空输入句柄。这三个句柄是显式继承清单内仅供测试的例外。不得把本进程原来的标准流传给后代。创建后启动方立即关闭自己的写端和临时输入副本。不要依赖 WIN32 子系统默认控制台。
2. 每个读端由独立的测试读线程从子进程启动前排到 EOF，按本轮、固定角色、流区分。测试子进程以各角色、流和写入路径专有的非敏感固定标记分别通过系统标准句柄写入、通过对应 C 运行库流写入并刷新。保护观察映像在外层进入时就完成标准流探针，提前失败也能验证。若 GUI 运行库未绑定，测试工厂在首次使用前用本角色对应写端的副本完成绑定，不能接回控制台或父进程日志。主流程与测试观察分离，父测试驱动只接收受限结果，禁止透传子进程字节。启动方核对两种路径的标记、各自成功写入计数、完整字节和 EOF。不允许借用另一端的探针作为证据。
3. 每流上限 64 KiB，独立计数并在内存核对字节，包括跨读取边界的 UTF-8 和 UTF-16LE 标记。只允许预置的正向标记，额外输出判失败。越限后仍读并丢弃至 EOF，不把内容转发给 GoogleTest。读写失败、缺标记、归属不明、超限、截断或收尾预算内未到 EOF 均记捕获失败。先收回子进程并排空，再回收读线程。超时按本轮作业收尾，取消剩余读取、收齐完成并判失败。仅回传角色、流、受限计数与判定，不落盘、不回显原始字节。
4. 常规隔离映像使用正式 005，核验应用开始前已安装保护、单次绑定、脱敏事件和最终恢复结果。为独立核对静默命中，另在 `BUILD_TESTING` 中为四个角色各生成一个 `motedeck_guard_<role>` 观察映像，同名输出到 `tests/$<CONFIG>/process-guard/`。沿用同一入口 OBJECT、组装库和测试工厂，只附加 005 同源的测试专用 Qt 保护编译变体及外层观察实现。以 `$<TARGET_OBJECTS:motedeck_diagnostics_guard_observer>` 直接复用 005 测试 OBJECT。仅编译观察实现时私有定义 `MOTEDECK_TEST_QT_GUARD_OBSERVATION`，从 `common/diagnostics/qt_log_guard_observation.h` 调 `motedeck::diagnostics::test::silentQtMessageCount() noexcept`。不要再编译一份保护对象或让原生产静态库重复抽取该实现。用编译、链接清单和符号核对每个映像只有一组定义，无正式及常规程序引入观察符号。读数仅来自 005 静默处理器直接累加的固定原子计数器。禁止更换静默处理器、注入可执行探针、从处理器回调测试代码、读取或复制消息。三个阶段只读同一进程内原子计数的差值，不要求跨进程重置。
5. 观察映像在外层进入时预置一个只做原子计数的已知 Qt 前任，保存更早的指针。此时只作处理器登记，无应用、类别初始化或消息发送。保护期内只有 005 管理 Qt 和 CRT 注册。应用构造后、桥内、桥解除后各单独发送一次受控警告，探针前后读取静默计数，差值须为 1、0、1。桥内核对固定脱敏事件。应用和全部 Qt 工作结束且 `restore()` 成功后，外层退出时恢复夹具最初保存的指针，核对退回的前任正是已知函数，保护期间前任零命中。保护或桥失败路径不能依赖活动桥作证。D1 分别在外层或管理线程的具名测试适配中把实际成功结果收紧为失败，验证入口拒绝与清理，不允许把失败改为成功。另用缺桥和延迟结果检验启动锁存。真实注册、回退及绑定失败的库级证据回查 005，模拟结果不得记为真实系统调用失败。Debug 核对共享的 CRT 和窄、宽两种注册的成对收回，直接致命及环境提升的真实退出、系统调试字符串、CRT 后继对照复核 005 同版本 B3 证据。009 仅核验入口持有次序及其可观察结果，不在本项另造致命日志或默认打印器。
6. 测试平台的 `tryDebugOutput` 使用按角色独立的内存接收端，逐行核对 005 规范、角色与敏感标记，单条最多 2048 字节，每角色每例累计检查上限 4 MiB。超限、截断或不可解析均判失败，不保留原文。先用独立合规样本检查观察器，再将真实降级尝试单独计数。无降级时只能记未触发。D1 需出现实际调用及预期受限事件。不能从此推定 Windows 调试器已收到内容。子进程的阶段结果仅传受限计数和判定。GoogleTest 仅输出受控名称、枚举和计数，禁用自动展开敏感实参。

**证据界限。** 确认正式四个程序的目标、链接、符号和工厂无测试路径。运行证据注明是同入口对象、独立隔离映像、真实 Windows 管道和进程身份、真实 005 日志与合成业务。不得把测试映像声明为发布文件，不能为测试访问现用生产管道、日志或用户配置。生产启动器、正式命名空间下的用户路径、托盘、真实进度与硬件联调分别由后续所属任务实测。每项先跑[清单](tasks.md)中已经交付的双配置子集和全量回归，第二阶段仅在隔离副本中注入失联、失序、滞留和降级。不得用实测前的代码审查结论替代运行结果。

## 7. X · 008 B 与 009 A 的共用入口 · AC-01、AC-02、AC-10、AC-11

### 合入位置与构建

主工作树先保留 007、008 A，再交付 009 A。008 B 在独立副本可用 004 入口完成 B04。两个入口版本不能直接覆盖。X01 先由 [008](../008-ui-resources/tasks.md) 和 009 各自的独立方案审查人对同一批文档及接口分别审查。X02 在双方通过且 008 B04、009 T05 完成后，以实际主仓为基底组装一份隔离候选，X03 代码审查、X04 独立验收后才把联合版本合入主仓。X01–X04 在两份清单指同一次交付，分别记录证据，避免互相等待另一方先完成 X。009 B、C 可在 X 前后交付，后合入者必须基于已交付的完整前序重跑受影响检查。

1. 沿用 008 的 `motedeck_translations` STATIC、`AUTOMOC`、语言定义、B3 生成表及其构建依赖和既有 Qt Core 依赖。只给 `motedeck_entry_widget`、`motedeck_entry_service` 及两角色的正式、常规隔离、观察目标增加对应编译及链接依赖。将适配实现放在 `src/app/process/`，由这两个角色共用一个独立应用层静态目标 `motedeck_process_translations`，只依赖 008 的公开接口和已有 Qt Core，管理者通过具名工作接口执行。避免把资源类型放入四角色共用库。保留原 008 UI 和资源测试。Receiver、Watchdog 不链接该库。
2. 中文沿用 `motedeck_stage_translations` 及其预检。只在 `tests/CMakeLists.txt` 给 X 增加一个测试专用部署目标，依赖上述目标，按配置将 `tests/$<CONFIG>/translations/` 两份已核对的 `motedeck_zh_CN.qm`、`qt_zh_CN.qm` 用 `copy_if_different` 和 `compare_files` 分别部署到 `process/translations/` 和 `process-guard/translations/`。四个涉及的子目标均依赖这一份部署，不并行重复写、不重复生成。英文不创建部署或译本目录。正式目标及中英文产物检查保留 008 A 的约定。
3. 在 `widget_main.cpp`、`service_main.cpp` 保留第 1 节入口对象、事件循环和完整退出路径。Widget 仍用 `QApplication` 入口，Service 用 `runEntry` 的 Core 应用创建函数及本角色资源实现，在原 `initialize()` 中保留 `validServiceProfile`。两者都经过 `runApplication` 和 `EntryHost`。不采用 008 B 独立副本中直接 `quit`、`exit` 或第二套主循环。`motedeck_process` 只增下述通用准备与工作槽接口。适配库仅引用这些抽象头，无需让公共库引用资源实现或 Qt Widgets。Receiver 和 Watchdog 沿用同步检查。
4. Widget、Service 各自在 `motedeck_entry_<role>` 的角色实现中调用链接时唯一的 `makeTranslationDependencies(Audience)`，仅这两角色各映像显式链接其工厂。正式定义放 `src/app/process/` 的单独源文件，提供 008 的 `makeCatalogSource()`、`makeCatalogLoader()`、`makeTranslatorRegistry()`，正常代理交付和直接转送就绪，观察者可空。测试定义只在 `tests/process/`，见本节末。角色创建对应 `Audience::Widget` 或 `Audience::Service` 的单个 `TranslationSession`。应用线程持有会话、转送器和可选 `ResourceObserver`，先销毁会话再释放观察者。每个准备对象和管理任务独占各自依赖，不在管理线程触碰 Qt 资源会话、窗口或应用观察者。真实翻译与样式事件留 008 I01，不扩展 005。

### 接在原角色初始化之前

以 T03 的 `entry.h` 和 `entry_host.cpp` 为接口对照，X02 开始时核对实际 T05 版。下列补充只在 X 交付，不要求 A 预置空接口。

| 通用接点 | 调用与状态 |
| --- | --- |
| `RoleResources::beginPreparation(StartupSlot&)` | 应用线程仅在本轮桥按时生效、未停止后调用一次，调用前置位角色已尝试和正在调用。默认直接返回 `Ready`，不使用槽。接入翻译的角色先连接具生命周期上下文的具名 `ready()` 槽，后调用 `start()`，成功返回 `Pending`。构造抛出、启动拒绝为 `Failed`，已取得的部分仍归原释放路径。 |
| `RoleResources::preparation() const noexcept` | 应用线程读本次准备结果 `Pending / Ready / Failed`。转送器只在原会话、`outcome().state == Ready`、未取消时锁存一次就绪，不在信号栈内初始化、销毁或发进程就绪。下一次宿主 `poll` 复核原状态。 |
| `StartupSlot::submit` 与 `StartupWork::run() noexcept` | 应用线程一次提交独占的非 Qt 工作，管理线程执行一次，返回交付成功或失败。宿主预留单槽，类型、请求、promise 均封装在适配库的工作对象内。公共头不含译本、索引、窗口类型。 |
| `RoleResources::cancelPreparation() noexcept` | 仅在角色初始化前的停止或启动失败时，由应用线程立即撤下本轮接收者并停止会话。默认空操作。已初始化或正在创建消费者时按第 5 节先回收使用者，再停止会话。 |
| `RoleResources::initialize() / release()` | 沿用 A 既有同步检查和清理结果。`initialize` 前须满足下述准入条件。`release` 覆盖已尝试准备但从未调用 `initialize` 的路径，窗口和其他消费者先销毁，已停止会话也要归还占用。已锁存的交付失败不能被 `release` 成功覆盖。 |

`checkStartup` 一旦按第 1 节确认桥通过，即从等待桥转到准备中，之后不再检查桥截止时间或重新开始准备。`Startup::Pending` 可跨多次主线程调度。待定期间 `poll` 同时读取准备结果和本轮工作槽终态，任何一项失败立即走失败分支，不等待另一项成功。仅当准备就绪且槽为未提交或已成功回收、未锁存停止时，才调用原 `initializeRole` 一次。准备调用已返回且之后不会再提交是判断未提交的前提。重入时不重复开始、初始化或释放。完成建窗或 Service 检查后再核对停止位，成功才报告 `RoleInitialized`、发布 `Startup::Ready`、允许 `owner.context()` 及业务接入或安排空闲退出。不得在 `Pending` 时接入上下文、开管或宣告本地就绪。资源就绪回调不驱动管理线程回收。

008 C 接线另审。通过后 `WidgetArguments` 在保护后、应用构造前准备，在应用析构后释放。样式位于准备通过与建窗之间，C 尚未合入时无对应符号依赖。

### 单次移交和两种异常

1. 在应用线程，适配的 `CatalogLoader::launch(requested, source)` 先创建 `std::promise<CatalogLoadResults>` 和它唯一的代理 future。把请求掩码、请求项、源、原 loader、交付对象和 promise 移入工作。只在尚未停止且槽为 `Empty` 时，以 release 发布 `Queued` 并通知 `wake_`，此时才算受理。所有可能失败的准备均在发布前完成。之后只返回代理 future，不等待、不撤销、不重投。提交前创建失败、无槽等不启动原 loader，按 008 的无效 future 或启动异常处理。英文构建不调用 loader。
2. 槽由宿主保留至管理线程结束，单个应用线程发布，单个管理线程取走，`Empty → Queued → Running → Delivered / DeliveryFailed`，不重用。`manage` 不能只在 `Startup::Pending` 时等待启动终态。每次循环先 acquire 读取启动状态，再查槽。若已受理，无论是否同时看到 `Cancelled` 或 `RoleFailed`，都先取走工作并执行一次，完成后重新检查。启动仍待定且无工作时才等 `wake_`。提交、停止和启动终态均发唤醒。信号可合并，醒后重查状态。应用线程锁存停止后禁止再提交，在发布任何启动终态之前完成在途提交或确认没有提交。管理线程见终态后再查槽，确认没有待取或执行中的任务才转入第 5 节。不得持有调度锁等待或在工作完成前等待应用线程释放。
3. 只有管理线程调用原 `launch`，即使受理后才取消也要启动一次。无效或 `deferred` 的 future 不 `get`，也不执行延迟函数。真正异步的 future 由该线程 `get` 一次，成功、异常都收完原任务。对正常返回的 `CatalogLoadResults` 整体按值移动，保留 `CheckedCatalog` 字节、`ApplicationKeyIndex` 和逐项错误，禁止重开文件或重建索引。失效、抛出时按下表处理，只填原请求掩码中的项，不给 Service 伪造标准译本。应用线程只持代理 future。
4. 管理线程将结果移入代理 `set_value`。成功即交付。若交付抛出，先在管理端锁存本轮清理失败，再释放未满足的 promise 使代理以 `broken_promise` 可终结，不补发结果。两条路径都要先解除工作持有的 promise 和真实 future，再以 release 发布唯一的回收终态 `Delivered` 或 `DeliveryFailed`。这次发布就是回收通知，不要求 Qt 回调才能完成。主线程通过 `poll` 或第 5 节的收尾调度 acquire 取得并锁存，包含已经取消的轮次。状态不可被晚到就绪覆盖，管理线程也不会再次提交工作。

| 情形 | 语言层与工作槽 | 未提前停止时的入口裁决 |
| --- | --- | --- |
| 英文，或提交前受阻 | 英文零请求。中文未提交由 008 异步给出 `WorkerStart`。槽仍空，无回收通知。 | 等会话就绪即可继续，按英文源文或英文回退核对。 |
| 已受理但启动抛出、future 无效或延迟执行 | 所有请求项 `WorkerStart`，无真实 `get`。正常兑现，`Delivered`。 | 会话就绪后可继续。 |
| 异步 `get` 抛出 | 各请求项 `ReadException`，以普通分项结果正常兑现，`Delivered`。 | 可英文就绪，不能据此报清理失败。 |
| 正常结果或单项读取失败 | 完整转交，`Delivered`。按 008 确定标准缺失、应用失败撤销标准、部分有效或正常中文。 | 仅在会话就绪及交付成功均到后继续。 |
| 代理交付失败 | `DeliveryFailed`。008 可能先将代理异常转成 `ReadException` 并发资源 `ready`，也可能先取消而不发。资源已终结不重报。 | 立即锁存 `RoleFailed` 并停机。禁止建窗、Service 检查、`RoleInitialized`、`process.ready/ok`、上下文受理和业务，清理失败。 |

以应用线程先行锁存的启动终态为准。未发生其它故障且应用退出码为 0 时，正常准入的 `EntryResult` 为 `startup=Succeeded`、`cleanup=Succeeded`、退出 0。初始化前先停为 `Cancelled`，即 `startup=NotApplicable`、`process.start/stopped`，清理成功退出 0。若先收到交付失败，启动为 `Failed`，记 `process.ready/failed`。若应用先停，即使管理线程已锁存交付失败但通知尚未送达，保留 `NotApplicable`。两种交付失败的最终清理均为 `Failed`，现有 005 记录 `process.cleanup/failed`、`stage=cleanup`、`reason=unavailable` 和 `process.exit/failed`，按 `EntryResult::exitCode()` 退出 `EXIT_FAILURE`（MSVC 为 1）。不得从资源观察者的 `ReadException` 判断交付是否失败。

### 停止、回收及重入

1. `requestShutdown` 在应用线程首次锁存停止就封闭初始化和新请求。仍在准备中的角色在本次停止处理内取消转送并调用 `TranslationSession::stop()`，不能等 `get`、回收通知或 `releaseRequested_`。即使尚在 `start` 调用内也先封闭提交，不让本轮再开始任务。`stop` 取消定时轮询和未提交终态，不回收真实工作。同步安装重入时 008 在 `completing_` 期间只记录停止请求，安装调用返回后按其约定撤销。宿主跟踪正在准备、通知、安装或初始化的调用。在途和重入期间不销毁会话、不再次初始化。已开始使用语言时先按第 5 节停业务、销毁窗口及文本消费者，再停止会话。
2. 管理线程取走并结清已经受理的任务，发出回收终态后才可要求资源释放。主线程停后仍检查槽，已看到 `releaseRequested_` 也须先确认未提交或已收到本轮回收结果，代理 future 可终结。等本轮调用均已退出、停止及撤销完成后，在后续调度中执行一次 `releaseRole`，在应用线程析构会话、归还单实例占用，合并交付失败与释放结果再发布 `released_`。管理线程接到确认才拆桥、关日志和退出。不能用会话析构等待后台任务，不能靠日志事件、固定延时或窗口销毁推断回收。
3. 主循环仍运行时，在原循环完成以上交接，确认管理线程结束后才请求退出。外部已结束主循环时，第 5 节的收尾路径继续处理同一轮通知，交接处先检查已锁存状态。重复外部退出不得阻断回收或造成空转。均不在 `aboutToQuit` 槽等待或嵌套运行收尾循环，不以主循环先返回作为资源释放前置。应用和进程期保护最后释放。

### 隔离工厂和观察

- 生产与测试共用同一入口 OBJECT、`motedeck_process_translations`、`EntryHost` 和 008 库。测试的 `makeTranslationDependencies(Audience)` 实现按第 6 节已校验的固定用例和事件句柄选择依赖。只允许在这个实现中更换或包装源、loader、注册器、代理交付器和就绪转送器，提供进程内存观察者。无测试参数或条件编译分支进入正式入口、公共库或资源库。不得跨进程传递 C++ 对象、译文字节或额外的译本路径。保留生产无参目录工厂。
- 提交前的受控失败在创建 promise 时触发。受理后的停顿设在管理线程调用原 `launch` 之前或真实异步源的 `read` 内。隔离注册器在真实 `install` 内同步请求停止，核对注册与撤销。代理交付器的正式动作是创建普通 promise、`set_value`。隔离版本可在真实 `get` 返回后、满足 promise 之前抛出。两者的异常均由同一适配处理。生产就绪转送器立即交给本轮应用接收者，隔离版可暂存转送，取消后即使放行也不可再送。隔离管理工作在销毁 promise 后、返回 `run` 前可暂缓通知。只允许工作端按第 6 节预算有界等待，超时算失败，应用线程不阻塞。不改动 008 定时器或构造假的回收确认。
- 隔离侧的观察器分别记录实际 `launch`、`get` 的进入及返回或异常、交付和 promise 释放顺序、槽终态发布及消费、会话 `ready` 和转送、角色检查与释放。工作侧的具名阶段观察和应用侧的 `ResourceObserver` 分开。`EntryOwner::observe` 增加通用阶段，仅核对宿主实际取槽、发布和消费结果、初始化调用及是否受理上下文。读取适配在调用真实 `launch/get` 的同一线程、紧邻调用两侧通知工作观察者。隔离注册器包装真实注册与撤销。观察器不改变结果，不从 Qt 消息处理器调用。原子阶段次序、线程归属判定和次数经第 6 节有界结果区返回。`StartupSlot` 另向准备对象提供限本轮应用线程调用的 `requestShutdown` 接点，直接进入宿主同名方法。仅在准备期绑定给隔离工厂的具名停止接收器，覆盖 `start` 返回后首次轮询前、安装内重入和事件触发的主动停止。释放会话后撤销绑定，不把宿主引用交给工作线程。外部退出用真实 Qt 路径。隔离断言取本次 `EntryResult`、系统进程退出码及 005 已关闭的日志，禁止用阶段标记代替实际结果。
- `SharedStartup` 使用 008 原生产加载器和 17 个正式应用词，仅做无注释命中和不存在注释的回退。`LoaderOutcomes` 的消歧正例只在隔离 Service 工厂提供 008 V2-R K 同型异步 loader。仅该测试实现私有包含 `fixture_catalog_keys.h`。复用 008 的 `motedeck_fixture_catalog_keys`、`motedeck_catalog_fixtures` 及 `motedeck_deployed_pair_expectations`，为实际使用者补目标依赖和私有头路径，不复制生成规则。按当前配置从 `tests/$<CONFIG>/key-fixtures/` 取固定应用 QM。每份经 `inspectCatalog` 后都用 `full.ts` 生成的完整 `applicationLogicalKeys` 表与该受验快照调用 `ApplicationKeyIndex::build`，保留歧义的 `BadEntry`。整份结果经同一工作槽与代理移入原 008 会话，在真实注册器安装后查询。隔离测试的独立期待源为 `tests/resources/catalog_expectations.tsv` 及 `tests/resources/keys/expectations.tsv` 的现有 UTF-8 构建副本。由隔离进程本地比对，仅返回受限判定。夹具与期待表不得进入生产词表或部署目录。

## 8. B · T07 首审后的六项修订 · AC-12 至 AC-17

以下补充第 2、3、5、6 节在 B 的处理，不涉及其他业务。B-R1 与 B-R3 分别依赖 [006](../006-local-ipc/tasks.md) 的 R1 和 R2 独立增量。B-R2 依赖另行审查的 006 R3，不能扩用 R1。提供方原有 `onReady`、`onRequestFinished`、`onClosed`、`waitClosed` 及 v2 均不变。三项新接口须按各自已验收的实际交付再核对，不能借用其他通道的输入许可或用诊断顺序替代。B-R4、B-R5、B-R6 可在原 006 上分别验证。

### B-R1 · 查询发布和 GUI 消费 · AC-12

**失效依据。** 006 的 `dispatchPending` 可以在本端已关闭后先交付已排队的 `Replied`，再分派断开诊断和 `onClosed`。这个 IPC 终态只结算原句柄。按 006 R1，`EndpointOwner` 在 Management、Settings 的 `open() == Queued` 后、首次分派前，由角色线程取得并保存 `ChannelSession::queryConnection() const noexcept` 的 `std::shared_ptr<const ipc::QueryConnection>`。`channel()` 和非零 `generation()` 必须与本端点及每个相关回调一致。相同代次始终使用同一视图。未按约给出视图或代次冲突时停止该端点的业务，原会话仍回收。`state()` 的 `Opening` 仅允许等待原就绪，`Active` 且已收到该端 `onReady` 才可能准入，`Retired` 永久作废。`active()` 是可供 GUI 直接读取的本地无锁判据，不证明远端还在运行。GUI 不调用 Session、Windows 句柄方法或所有者的状态源。

**角色线程。** 在每次调度前后及对应回调内检查视图和原实例。角色线程一经获得本代视图就把它与打开标识绑定，回调前不以视图本身宣告就绪。`onReady` 不能复活已作废端点。提交请求、接受对应 `Replied`、推进到下一步、最终发布前均复核第 2 节条件、相关视图及停止位。Management 在整轮有效，Settings 仅在已开始本轮第二步时相关。打开 Settings 或发送 `GetStatus` 前最后再核实 Management。相关视图失效时立即执行下表，不能等待 `onClosed` 才作废。只在尚未结束的轮次发一次 `RuntimeOwner::queryCompleted`，后到的 IPC 回调仍按句柄结算，不再完成业务。观察到原代次失效后不可再用它解释下一个同名端点。

| 本轮最先命中的条件 | 活动轮次 | 完成后的视图 |
| --- | --- | --- |
| 进程停止、角色停止或接收者已撤下 | 停止推进，已受理轮只报本地未确认一次，清空两值 | 停止交付并撤销原值，不回调已释放的接收者 |
| Management 失效 | 未确认于 Management，清两值，不再开 Settings | 清两值 |
| Management 有效、相关 Settings 失效 | 未确认于 Settings，清接收值，保留本轮已核实的存在值 | 同样撤下接收值，不能将未知当作 `false` |
| 仅旧 Settings 失效，本轮尚未开始第二步或已表示不存在 | 不终止当前 Management 操作 | 不改变本轮已核实的缺席事实 |

终态以后仅撤下已过期值，不重发业务完成。已提交给 006 的句柄即使已不属于活跃查询，也必须独立结算一次。两项同时失效按表中在先一项处理。旧回调、上一轮结果和错代视图不改当前轮。若作用在该轮的失效先于最后核对，则不能发布成功。最后核对已通过才算本次准入，之后失效只撤下相应结果。

**线程交接。** 保留 `QueryView` 的业务值和轮次，内部交付附本次使用的通道、代次及两份只读视图引用，未涉及或未能打开的一端无引用，不能据此保留依赖它的有效值。引用不向业务或窗口暴露。单独的 `queryView_` 数字不能证明跨端点有效性。用一个无回绕的原子控制字同时保存已受理轮次和 `QueryWork`，保留 `QueryView::MaxRound`。成功受理时用一次比较交换推进轮次、进入 `Requested` 并使旧值失效。`Busy`、无上下文或越界拒绝不建立新轮。`Requested / Starting` 期间无上轮值可读。超过最大轮次拒绝新操作，已完成的末轮仍按原视图复核。

- 固定三槽、单一角色线程写、单一 GUI 线程读。各自独占一个槽，第三槽的索引和待取位组成一个原子值。写端只填自有槽，填完以 acquire/release 交换发布、取回原中间槽。读端仅在有待取值时以同样的交换交出上一读槽，接管最新槽并清待取位。读槽在交还前只读，允许合并未消费的中间通知。不得使用无保护的共享可变结构、借用裸端点、阻塞锁或无界重试。写端负责更新槽内共享引用。销毁前先断开 GUI 消费者、结束写线程，再释放各槽。
- `EntryHost::poll` 在应用线程通过原 `observeQuery` 接点交付。每轮调度也复查仍保留的读槽，即使没有新通知。先读控制字，取值后核对通道、原代次和有效位，再复读控制字、停止及释放状态，最后才比较去重值并交付。控制字变化或轮次不符时只撤旧值、下轮重取。任一失效按上表过滤，不能把旧两个布尔值连同新轮次发出。当前轮即使没有新业务完成，已显示值失效也需产生一次撤下通知。最后一次有效性核对是本次消费界限，随后失效在下一次调度撤下。停止和销毁先撤下接收者及缓存，不再向窗口发通知。该路径不等待业务线程或操作系统调用。

**隔离调度。** 复用第 6 节的链接工厂。为查询端点把 `DispatchWake` 的领取和归还放在同一具名调度对象上。默认实现沿用原 `begin / end` 及静止判定。隔离工厂可提供同接口包装器，暂缓领取但不能吞掉待处理位或伪报静止。GUI 的值通知消费者亦由本地所有者提供。正常由 `EntryHost::poll` 每轮尝试交付，隔离接收者可暂缓取值或在接管某一读槽后将实际消费延至后续调度，保留该槽寿命，不换入后续值。放行时仍走原宿主的最终复核与 `observeQuery`，未取的新一项留到下次调度。暂缓不等于销毁。所有等待由测试驱动按事件控制，角色、GUI 与通信回调不阻塞。测试对象不得修改视图、直接传入期望答案、绕过真实通道或进入生产映像。

### B-R2 · 重复接入和缺席证据 · AC-13

**意图和证据。** 首次启动仍由角色线程为本轮保留第 1 号初始意图，首次接入前先核对两种停止位。允许启动时仅为该意图调用一次 `RuntimeOwner::attachEvidence()`，保留第 6 节由 Watchdog 所有者启动 Service 的边界。初次操作未结算时后续调用返回忙。重复调用改为进程内 `RoleRuntime::attach(AttachEvidence evidence)`，由调用方移交当次取得的不可变实例引用和缺席声明。返回值由 `RuntimeAdmission` 和 `std::uint64_t` 意图号组成。受理为 `Queued` 及唯一、非零、不回绕的本地意图号。立即拒绝返回相应原因和零号，不发终态。不得在稍后消费重复意图时再读取所有者的可变证据或重新拉起 Service。

- 单个固定槽以原子状态区分初始、空闲、写入、待取、执行、已封口。只有取得空闲槽的发布者可写入。停止返回 `NotReady`，编号耗尽或不适用的角色返回 `Invalid`，槽已占用返回忙。发布者在槽中放入意图号、按值移动的证据和目标健康端的本地打开标识。此标识由角色线程在健康端打开受理时发布，直到健康端回收后才清零，后续占用不复用旧标识。零只代表当前没有占用。额外的只读原子标识不让调用方触及端点指针。接受新开与复用不能互换，取出时槽位与目标已不符即拒绝，不能对接替者操作。
- 发布前重查两种停止位，已停则放弃未受理意图、封口并唤醒角色线程。末次检查通过即承担结算责任，之后只作不抛出的发布和唤醒。角色线程以 acquire 取得已发布意图，执行至结算前不复用槽。初始意图与每个已受理意图经 `RuntimeOwner::attachFinished` 在角色线程按号交付一次终态，参数为意图号和结果枚举，区分成功、证据不符、忙、已失效、停止或打开失败。首个意图因停止取消只按停止收回，其余首次失败走原运行环境失败和回收。重复意图被拒不替换原证据、不宣布新可用、不关闭独立有效端点。
- 停止后不再受理，空闲槽就地封口。遇正在写入的槽，不抢占、不读取半份证据，保留运行环境并继续处理原回收，收到发布者通知后再检查。已排队或已取出但尚未决定的意图按停止结算，即使尚未取到首次证据也不启动新实例。已先决定的只交付原结果，不再通知第二次。发起打开与报告可用前仍复核两种停止位，已受理的端点保留原排空责任。只在第 5 节管理者仍持有运行环境的期间调用。应用线程在确认释放前结束本轮发布，角色线程自身发起的调用在返回调度前结束。独立驱动同样须在销毁前收回其全部调用方。发布者已退出交接、受理意图已结算且角色工作已排空才允许释放运行环境。

**复用的最后核对。** Service 收到当前 Watchdog 的 `KnownPeer`，Watchdog 收到当前 Service 的 `KnownPeer`。第 2 节的验身在每次重复接入时仍须执行。检查本轮句柄的方向、固定角色、活性与 `ProcessInstance`，与原端持有的活句柄和 006 验过的 `PeerProof` 逐项比对。比较系统实例，不要求 C++ 指针相同。缺失、错角色、身份不明、矛盾的 `noService` 或不同实例均明确拒绝。此处及下述步骤只在非 GUI 的角色线程、原端点仍存活时执行。

1. 确认原本地打开标识仍占用同一槽，已有本端 `onReady` 的非零代次，未收到关闭、未要求回收，也未交回槽位。仍在打开或回收时拒为忙。只凭这些条件不能认定健康连接仍有效。即使进程均存活，006 也可能已判关闭，`onClosed` 仍在邮箱。
2. 按 006 R3 持有原端点的强引用，在不持有端点表锁、管理回收锁、传输锁、唤醒锁或原会话锁的条件下，在原 `ChannelSession` 调用 `bool serviceHealthActive(ConnectionGeneration generation) const noexcept`。仅在原会话状态锁内确认通道是 ServiceHealth、代次非零且一致、此时仍为 `Life::Ready` 才为真。结果为假即本次不能复用，不新开其他端点，按已失效结算，已有端点仍按原生命周期收回。不得从 `ready_`、句柄、诊断、登记视图或其他通道的查询凭据推断。不能把调用移到 GUI 或通过它取得今后一直有效的授权。
3. 只复用时，在所有本地核对后紧邻接入成功裁决调用该方法。若还需为本次接入打开 Management 或 Settings，先检查一次再准备目标端点。完成工厂创建、核验后，由唯一的角色线程在端点表锁下确认目标空槽并独占本次打开，随即释放表锁。管理线程只读已发布端点，不分配或撤销槽。角色线程不让出本次调度，按原实例与代次再核对一次健康端。两处均在最后一次健康状态读取后只复查停止位，随即决定，不穿插用户回调或另一次等待。两类停止先于准入时按停止处理。只有此复用分支将表锁区分为取槽和发布两段。最后复核至调用目标 `open` 期间不再取锁。未受理立即释放候选，已受理即使随后停止也必须在表锁下发布到原槽、唤醒管理线程并纳入原排空，发布前角色线程不得结束。成功准入界限为最后一次确认健康端就绪且随后停止检查通过。此后发生健康断开按第 2 节处理，不倒改已受理结果、不重复打开或结算。首次健康连接建立和无原端的显式新接入仍走第 2 节的初始流程，不要求尚未握手的候选已就绪。

- Watchdog 仅在无占用健康端、无冲突实例，当前本地所有者连续两次确认相同非零版本的 `Absent` 时才允许 `noService`。全新隔离环境允许无实例。曾核实存在时保存原 Service 的只读实例及已验证句柄，直到退出事实已核实且对应端点回收，或经重新核实接替或本轮销毁。源返回带实例的 `Absent` 必须是该原 Service 的角色、PID、创建时间，原句柄和给定句柄均确认为退出，且同版所有者确认无接替。无实例的缺席也不可掩盖未证实退出的原实例。对任意别的已退出进程、来源更替、活性未知或状态矛盾，一律不答缺席，按第 2 节未确认处理。答复前重新核对上述事实和版本，不因健康链路断开自行离线、重启或代答。

### B-R3 · 等待进度与本地排空 · AC-14

`waitClosed` 的 `Complete` 表明持有的通知、容量、线程和传输已收回。006 的 `finishDiagnosticsLocked` 优先保留已有断因。仅凭 `Disconnect/Failed` 或 `Complete` 都不能判本地排空是否成功。维持第 3 节连接诊断和原关闭首因，按第 5 节另行结算本地清理。

1. 管理线程在 `RoleRuntime::reclaim` 中对原端点调用 `waitClosed`，不持有端点表锁。每次 5 秒 `Timeout` 均向本地 `RuntimeOwner` 的非阻塞具名进度通知交付本端通道、打开代次和 `CommunicationResult::Waiting`，不带业务值。按管理线程可独立取用的本地打开标识归属，不读取角色线程仍可改写的回调字段。只对仍在等待的原槽更新进度，不能置 `reclaimed_`、销毁、释放槽位、重发关闭、发布最终 `EntryResult` 或将等待写成清理成功或失败。继续轮询所有需回收的端点并等待原轮，不重建会话。
2. 每个已受理端点首次 `Complete` 后，在销毁该 `ChannelSession` 之前，由管理线程获取 006 R2 的 `localDrainResult() const noexcept`，返回 `std::optional<ipc::LocalDrainResult>`。`LocalDrainStatus::Succeeded` 且 `systemError == 0` 为本地成功。`Failed` 保留实际非零排空错误。`NotRun` 仅适用未启动工作线程的直接关闭，在 B 已受理端点上与缺值、字段不一致同属未确认，不能记成功。未受理端点不虚构排空。先保存本端结果、通知本地已回收的状态及本地成败，再交还槽位。同代只收一次，错误不妨碍继续收回其余端点。
3. 管理线程保留整次运行的合并结果，含业务期间已提前收回的旧代。任一真实失败优先，其次未确认，最后才是全部成功。真实失败取管理线程最先观察的非零本地错误码。后续健康断开、正常关闭、资源释放成功或其他角色的结果均不能冲掉。若在运行中确认本地排空失败或未确认，立刻报告本地所有者并请求按原路径停机，等待本身不触发失败。`EntryHost` 持有运行环境直至回调退出，管理线程汇合后才作最终判定。
4. 没有受理端点时仍为 `NotOpened`，不报排空成功。运行环境启动本身失败的既有独立报告保持不变。全部物理回收后 `communication=Drained`，该字段只说明无待回收项。每进程仅一次 `process.cleanup`、`stage=ipc`，在 `process.exit` 之前。排空正常为 `ok`，即使普通对端先关导致 `ipc.disconnect/failed`，也不把该断因当作本地失败。实际排空失败记 `failed`、`reason=io` 及原 `errorCode`。未确认则记 `failed`、`reason=unconfirmed`，不猜码。其他资源继续按其真实结果记录 `stage=cleanup`。后两种情况合并到 `EntryResult.cleanup` 的 `Failed` 或 `Unconfirmed`，其余本地故障按同样优先级保留，`process.exit/failed` 并返回 `EXIT_FAILURE`。正常无其他故障且 Qt 退出码为零时退出 0。沿用 005 受限事件、错误码和日志丢失语义，不改变诊断目录。

### B-R4 · 停止与打开、查询的先后 · AC-15

**同一次读取裁决。** BR4-I 的 `stopped_ || processStopping_` 先读到角色未停，在进程位仍为假时，夹在两次读取之间的角色停止不会被第二次读取看见。不能用调换顺序、重复检查其中一位或事后把决定移到首次取样来满足末次核对。

- 在 `src/app/process/` 定义仅供入口与运行环境使用的 `RuntimeStopState`，由 `EntryHost` 按轮持有，先于管理线程建立，晚于所有引用和线程释放。独立驱动持有本轮自己的同型对象。`RoleRuntime` 借用其引用，取消两份独立的判定来源。采用一份初值为零、无锁的 `std::atomic<std::uint32_t>`，进程位与角色位互异。锁存各用一次顺序一致的 `fetch_or`，只增不清。`snapshot()` 一次顺序一致的 `load` 返回完整值。`stopping()` 只从该次快照判任一位非零。以该原子上锁存和末次读取的先后顺序裁决，禁止把两次采样拼成一次准入。
- `EntryHost::requestShutdown` 仅当返回的旧值中**进程位**未置位时执行首次退出路径。先有角色停止也不能漏掉取消准备、唤醒管理者和应用收尾。A、X 的启动、资源和进程退出判断仍只按进程位。`RoleRuntime::stop` 只置角色位并唤醒原调度器。角色停止不主动设置进程位，进程停止也不要求先等管理者调用 `stop`。重复停止保持幂等，保留原唤醒、调度和第 5 节的排空顺序。
- `RoleRuntime::open` 在开始前及完成工厂、身份、目标槽与必要同步后分别核对。后一处为本次开管的准入点，紧邻 `ChannelSession::open`。通常在端点表锁内。合入 B-R2 后，按其健康复用分支先取得目标空槽并解锁，再查原代次的 `serviceHealthActive`，最后仍读一次上述原子字。读取通过到调用前不再取锁、等待、查工厂或调用观察者。任一停止在先则返回 `Closing`，释放候选，不发布端点或就绪，不等待未受理回调。读取通过后才停止时，已由 006 受理的端点仍入原槽，未握手也必须关一次、排空一次。`Opened` 只证明确实受理，不能替代可用通知。
- `takeAttach` 在启动工作、调用行为、提交可用和调用 `runtimeAvailable` 前分别复查，`onReady` 在通知本地和转行为前各复查。停止先到不发新可用、不把单纯停止记成启动故障。查询开始、推进至 Settings、提交普通请求或答复、发布进展和消费到 GUI 前也各在本操作最后一步查同一状态。前一步放行不授权下一步。原 IPC 终态、失效、关闭、撤销和清理仍须交付，不能拿普通业务的停止条件跳过回收。

**已受理的 Widget 查询。** `query()` 只为有效 Widget、未停止且空闲的本地槽受理一次，`Queued` 表示欠该轮一个本地终态。排队前的最后一次完整读取应紧邻空闲槽的比较交换。先停而未受理返回 `NotReady`，没有终态。若该次读取通过后才停止，且发布者抢先把空闲槽改为 `Requested`，仍欠本地终态。若封口先把空闲槽改为 `Stopped`，发布者即拒绝，不回写。停机与排队交错时，角色线程通过同一工作槽把空闲封为 `Stopped` 或取得已受理项，不能只在循环顶部判断停止并跳过队列。

1. `RoleRuntime::run` 将 `Requested` 改为 `Starting` 只代表接管责任。紧邻调用 `beginQuery` 前再读完整停止状态。若先停则仅走具名的取消路径，不调用 `beginQuery`，不置业务活跃、不发布进行中、不触发 Management 或 Settings 的请求、打开或拒绝诊断。取消时不需要已有 IPC 请求句柄。即使在停机收尾时才发现排队项，也先接管并按此路径结算，再封口、排空和宣告结束。
2. 由角色线程在本地取消分支向 `RuntimeOwner::queryCompleted` 恰交一次原轮结果。`step=Management`、`finished=true`、两项业务值均为空，工作槽转 `Stopped`。取消不是成功或否定答复。仅复用原有本地完成通知，不向界面发送停止后的值。BR4 单独交付时，沿用单个未完成槽，受理时最近已结算轮次加一即该项的固定轮次，首次为 1。领取后从本轮前的稳定轮次确定它，不能回绕、重取号或使用上一轮业务值。合入 B-R1 后直接取其受理控制字已分配的轮次。不得在 `beginQuery` 和取消分支各推进一次。
3. 角色清理仍调用 `behavior_->stopping`。清理时只撤下旧值。已取消项与已经完成的轮次不得被闲置分支、旧 `closed` 或迟来回复再次发布或结算。已经开始但尚未完成的轮次按当前步骤清值并只完成一次未确认，随后交回原 IPC 句柄各自的终态。`EntryHost::poll` 在接收者存活、未释放且最终停止检查通过时才可调用 `observeQuery`。B-R1 负责合版的端点代次、读槽及失效撤回。单独 BR4 不引入 006 的新接口。

**隔离观察与合版。** 保留真实入口和角色分工。以下是 VB4 专用测试描述，明确补足 B-R5 场景表。基础槽、版本、角色、前缀和只读校验按第 6 节及合入后的 B-R5 执行。未列的通道槽一律为零。新增描述值或字段时递增隔离版本，不改生产接口。

| VB4 输入 | 映像及通道专用槽 |
| --- | --- |
| 首端先停或开管先受理 | 只有 Watchdog，独立命名空间，无通道专用句柄。 |
| 健康端后停 | Watchdog 只持 `ServiceStop`、`serviceResult` 及实际向 Service 转交的事件。对应的 Service 专用观察场景沿用常规 Service 的 `ServiceReady`、`Pulse`、`PulseDone` 和 `watchdogPeer`。`ServiceStop` 仍转为其基础停止槽。 |
| 排队查询 | Watchdog 沿用 `Absent` 的业务来源和槽表，只有 `WatchdogReady`。以独立的取消或对照场景标识区别应观察的请求数。专用 Widget 只持 `watchdogPeer`，不继承查询、脉冲或 Service 摘要槽，测试驱动在该进程内提交意图。 |

- 测试依赖由现有 `tests/process/` 链接工厂提供。沿用独立 `RoleRuntime` 探针，运行于隔离映像的管理侧，使用独立停止状态、原角色线程和真实 006 Windows 工厂。外层空闲宿主与探针生命周期分开，不能把空闲宿主的 `NotOpened` 当作探针排空证据。只能在测试侧阻隔工厂或探针自有的驱动步骤，不阻塞 GUI、通信线程或在 006 回调内等待。外部事件有明确截止，失败也必须解除阻隔、归还资源。每个时序独占第 6 节预算，合版遵守 B-R6。
- 外层 Widget 以 `MOTEDECK_FIXTURE_WIDGET` 下已有入口对象的 `makeWidgetQuery` 向隔离观察器提供真实行为。测试侧装饰器只计数并原样转交调用，不把 Widget 工厂链接到后台角色，不在生产库增加测试分支。观察入口只给常规隔离 Widget 提供工厂，未启用的角色和保护观察映像不运行探针。该场景的常规事件轮询不消费不存在的槽。真实 Management 已就绪后，由角色线程在同一次本地通知中提交一次查询，见到 `Queued` 后按指定顺序给探针的状态字锁存停止，随后才交回角色调度。此处只模拟锁存时序，不跨线程调用宿主或管理者接口。未停对照走同一条真实查询路径。父端等探针所在 Widget 结束，再停 Watchdog。独立探针不借用已关闭的外层写者，用转交行为、原传输与实际完成回执核查。仍有正常写者的对端保留原逐帧与日志核对，取消场景预期零业务帧，对照场景预期一问一答。
- 工作线程的证据来自既有 `ResourceObservation`。其 `workerStarts` 在真实 Windows 传输首次 `open` 时记录。对要求已开的端点，用传输层的首次实际打开回执和已受理通知共同确定时点，再放行停止。尤其不能让尚未进入原生打开的工作线程被提前取消后，再跳过计数核对。每个已启动角色从自身结果区核对期望的端点数、实际打开数和工作线程归还。按 VB4 分开判断合法零项与观察缺失。只回传受限判定、次序和计数。
- B-R2 的意图编号与实例复核、B-R3 的等待与本地清理判定、B-R5 的独立权限检查和 B-R6 的共用截止仍由各自增量交付。合版只复用本节的停止读取和受理边界，按各项真实变更复核交点。沿用 C++17、现有入口对象、Windows 事件及测试目标，不改 CMake、006、业务协议或发布依赖。按 M 核对体积、入口和测试目标。

### B-R5 · 隔离启动描述 · AC-16

仅改 `tests/process/` 的固定描述、父端启动器和子端校验，描述版本随布局变化递增。保留第 6 节的最小继承、A 的目录、前缀和停止事件检查及 X 的隔离。首版 `IsolatedChannels::State` 只检查 `GetHandleInformation` 和部分句柄不重复。现在由发送端按表裁剪，接收端在启动日志、创建端点或拉起后代前独立重算，任一不符拒绝整份描述。不能依赖启动方已经过滤过。

| 常规隔离映像 | 必需事件槽，未列均为零 | 其他通道专用句柄 |
| --- | --- | --- |
| Widget | `WidgetArmed`、`Query`、`QueryDone`。非 `Absent` 再加 `Pulse`、`PulseDone`。 | 仅 `watchdogPeer` |
| Service | `ServiceReady`、`Pulse`、`PulseDone`。`Business` 再加 `StateChange`、`StateChanged`。禁止 `Absent` 启动 Service。 | 仅 `watchdogPeer`。父端的 `ServiceStop` 转为本映像的基础 `stopEvent`，不重复出现在通道槽。 |
| Watchdog | `WatchdogReady`。非 `Absent` 另含 `ServiceStop`、`ServiceExited` 及按本场景向 Service 转交的全部事件。 | 仅非 `Absent` 有 `serviceResult`，只转交 Service。 |
| 非通道用例、Receiver 或保护观察映像 | `None`，无通道事件或管道前缀 | 不接受任何通道专用句柄 |

- `Normal / Rejected / TraceFirst / TraceSecond / Detailed` 采用表内非 `Absent`、非 `Business` 分支。新增单轮隔离用例按 `Normal` 固定集合，多轮按 `Business` 固定集合，用例内的额外调度只用进程内同步。原有进程级停止、根、启动映射、结果映射、标准流和各通道槽不得重复使用句柄值。拒绝额外字段、无终止或尾部有数据的管道前缀，沿用本轮独立测试命名空间。

**在首次使用或转交前只读核验。** `tests/process` 为两种启动器及各子映像共用一个受限句柄检查器，逐一检查实际接收的原句柄。先查完整集合、基础映射及句柄值唯一性，再查对象、权限和初态，最后才转移所有权、就绪或转交。全部通过前不得设置 `descriptorVerified`。无法确认时拒绝整份描述，重复或非法句柄不重复收回。保留启动映射与结果映射的原始槽值供比对。

- 隔离检查器将解析及取值放在独立的只读适配层，测试可对同一校验器提供错误返回并统计事件操作，子映像始终用真实适配。仅在测试程序使用系统已加载的 `ntdll.dll`，通过 `GetModuleHandleW` 及 `GetProcAddress` 解析 [NtQueryObject](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntqueryobject) 和 [NtQueryEvent](https://ntdoc.m417z.com/ntqueryevent)。前者使用 `ObjectBasicInformation` 读取 `PUBLIC_OBJECT_BASIC_INFORMATION::GrantedAccess`。后者为原生接口，按 [EventBasicInformation](https://ntdoc.m417z.com/event_basic_information) 在本工程 x64 用固定 8 字节缓冲接收 32 位事件类型和 32 位状态，校验布局、成功状态和实际返回长度。模块、函数、访问权、返回状态或长度无法核实均拒绝并将环境缺失单列，不回退到探测式置位、复位或等待。无新增第三方头、运行库或分发 DLL，正式入口和公共库不含这些查询。原生接口可能随系统变更，仅测试层承担兼容性检查。
- 基础 `stopEvent`、各通道槽和 Watchdog 转交的事件副本，均仅授予 `SYNCHRONIZE`、`EVENT_MODIFY_STATE` 和查询所需的 `EVENT_QUERY_STATE`（`0x0001`），检查原始授权掩码精确相等。逐一用 `NtQueryEvent` 的信息类 0 取当前类型和状态。仅接受[手动复位类型](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-keinitializeevent) `NotificationEvent`，拒绝 `SynchronizationEvent`、未知类型和非事件。基础停止槽和转交前的 `ServiceStop` 初始为已置位，其余事件全为未置位。不得用初始有无信号代替类型检查。Watchdog 验收 `ServiceStop` 后保持已置位，转为 Service 的基础停止槽，Service 对实际收到的副本再次独立核验。
- 原 `watchdogPeer` 必须是有效的真实进程句柄。子端读取**继承的原句柄**的 `GrantedAccess`，只接受 [PROCESS_QUERY_LIMITED_INFORMATION 与 SYNCHRONIZE](https://learn.microsoft.com/en-us/windows/win32/procthread/process-security-and-access-rights) 两位的按位或，缺少或额外权限均拒绝。再以 `GetProcessId` 核对进程类型及非零、非自身 ID。核验前不缩权复制，不以成功等待、读取 PID 或复制成功证明原权限上限。正确角色、活性和实例仍在工作线程按第 2 节核实。`serviceResult` 只按固定大小和可写映射检查及转交，不消费或覆盖子进程业务结果。
- 在整份描述核验期间，不对任何受验事件作等待、置位或复位。核验通过后，只有实际停止槽的接收者才对本映像的 `stopEvent` 复位一次并复查未置位，作为正式启用动作。`WidgetArmed` 仅在本映像完成校验和启用后置位，父程序等它后才下发查询。保留 Watchdog、Service 的原就绪顺序，父端在相应子端启用前不发业务或正式停止。提前启动失败按本轮作业收回，核对失败映像未开写者、无后代，不能将校验动作当作 `Query`、`Pulse`、`Ready`、停止或已接管的证据。


### B-R6 · 多轮用例共用预算 · AC-17

父测试入口按第 6 节使用一次单调时钟记录开始时间 `t0`。所有 `runChannels`、子进程启动、事件、进程退出、捕获 EOF、作业检查和各轮之间的验证都从同一截止时间计算剩余量。工作上限 `t0 + 40 s`。正常轮次的流与作业回收也在工作时间内完成，不能先取用失败回收余量再继续下一轮。B5 两轮仍分别隔离，不重置起点。后续轮开始前及每步等待前复查，过期立即失败，不再启动下一轮。

失败时立即进入唯一收尾，截止为 `min(t0 + 50 s, 首次进入失败收尾时刻 + 10 s)`，不得在释放流、切换子进程或作业等待时刷新。正常退出宽限仍取剩余预算与原短上限的较小值，保留第 6 节的本轮作业兜底和失败判定。时间不足时不以无符号下溢生成长等待。记录各轮开始、剩余量、停止、作业归零与捕获终态，不能靠提高外部 60 秒超时或单看实际很快通过证明正确。

**依赖及体积。** 使用既有 C++17 原子操作、固定槽、Windows 事件、Qt 主线程调度、005、006 和现有测试目标。正式增量只涉及原角色、查询视图、ServiceHealth 本代核对和排空证据。B-R5、B-R6 仅影响测试。按 M 对照 T06 同条件 Release，记录两种语言的四个正式映像、依赖、视图与槽大小、累计持有引用数量和新增测试目标开销。无新增生产 DLL 或新协议。
