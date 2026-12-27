# 005 · 四进程诊断实施方案

对应[需求与 AC](spec.md)和[任务清单](tasks.md)，遵循 [001](../001-client-conventions/plan.md) 与 [002](../002-client-architecture/plan.md)。以下为设计契约。路径相对 `apps/windows/motedeck-cpp/`，类型在 `motedeck::diagnostics` 下，Windows 工厂在 `motedeck::windows` 下。使用英文源码、具名回调和 RAII。

## 1. 构建、接口与所有权 · AC-01、AC-05、AC-09

沿用 [004 目标约定](../004-build-skeleton/plan.md)，不改变根工程、入口和现有测试。在 `src/CMakeLists.txt` 增加显式静态库 `motedeck_common`，公开链接 `motedeck_core`、私有链接 `Qt5::Core`。生产公开头只含标准库和 core 值类型。Windows 实现编入 `motedeck_windows`，其工厂返回公共接口，私有链接 common 和所需系统库。common 不反向使用 Windows、IPC、配置、窗口或业务模块。T02c 负责四入口显式链接和组装。日志库不得自行连接或拉起其他进程。

| 文件或接口 | 输入、返回与职责 |
| --- | --- |
| `src/common/diagnostics/event.h` | 引用 `core/process_role.h` 的 `ProcessRole`、`processRoleName`，非法角色无文件名。定义封闭的 `EventKind`、`Result`、`Reason`、`Stage`、`ChannelTag`、`RequestRef`、`FaultFacts` 和值对象 `Event`。不接受任意键值、文本、指针或原始字节。 |
| `process_log.h` | `ProcessLog` 独占后端和写线程。构造传入固定角色及 `std::unique_ptr<LogPlatform>`，`start()` 每实例一次，返回 `Started / InvalidRole / Unavailable`。Started 只表示可收事件。目录在工作线程打开。无可用实例时保留可调用的空接收端，不能让业务启动失败。 |
| `event_sink.h` | `EventSink::trySubmit(const Event&) noexcept` 为唯一业务写入口，返回 `Accepted / Suppressed / Dropped / Rejected / Closed`。Accepted 为值已发布，写线程可按规则汇总。Suppressed 仅指详细开关关闭时的可选统计。Dropped 表示容量不足，Rejected 表示字段非法，Closed 表示未接收或已封口。调用者不重试业务或等待落盘。可用记录替身。 |
| `process_log.h` | `setDetailed(bool) noexcept` 只更新内存开关。公开的 `flush(timeout)` 与 `close(timeout)` 在管理工作线程执行，只返回 `Complete / Incomplete / Timeout / Closed`。同一次运行发生写入丢失即保留 Incomplete。关闭重复调用幂等，超时可继续等待。 |
| `flush_coordinator.h` | 诊断模块内部约定 `FlushCoordinator`、`LocalFlushCoordinator` 与第 4.2 节的值类型。沿用已交付的显式构造 `LocalFlushCoordinator(const ProcessLog&) noexcept`，组装层用 `std::make_shared<LocalFlushCoordinator>(writer)` 建立绑定，向 `LogReader` 注入协调器。本地适配器通过受限工厂取得写者控制块的弱引用，不保存调用者的裸引用。业务接收端不提供运行号、代次或收据读写接口。 |
| `log_platform.h`、`src/platform/windows/diagnostics/` | `makeLogPlatform()` 注入时钟、随机编号、会话与写者检查、受控文件句柄、调试输出和 ZIP 发布。接口按枚举角色和 `Current / Backup` 寻址，外部只能指定 ZIP 目标。仅测试实现可替换根目录、会话视图、时钟、写入结果和调试接收器。 |
| `qt_log_bridge.h` | `QtMessageGuard` 在创建 Qt 应用前启用，`QtLogBridge(EventSink)` 在应用对象创建后最多成功绑定一次。两者均不可复制、不可移动，`installed() const noexcept` 分别给出确定的安装结果。保护对象另有幂等的 `bool restore() noexcept`，只在应用销毁后调用，析构兜底撤销未释放的保护。按第 2 节使用 `QLoggingCategory`、`qInstallMessageHandler` 和 MSVC Debug 报告保护。 |
| `log_snapshot.h`、`log_export.h` | `LogReader` 持有独立只读后端。`location()` 返回当前组目录与 `Ready / Missing / Unavailable`，不创建目录。`faultReport(RoleSet)` 和 `exportZip(ExportRequest)` 只在工作线程调用。结果通过值传回，目标路径仅由发起方保留用于原 UI。 |

**创建和失败。** [009 A](../009-process-integration/plan.md) 以 `QtMessageGuard` 覆盖整个 Qt 应用寿命，确认保护已安装后才创建应用。其余资源由先启动的管理工作线程持有。只有该线程创建、启停并销毁写者、桥和读取器。管理线程无法创建时不启动写者或业务线程。每进程一个写者，只写本角色。资源和业务加载前确认进程期保护和本次桥安装，两者缺一时维持静默、清理、非零退出。

- `windows::makeLogPlatform() noexcept` 返回独立 `std::unique_ptr<LogPlatform>`。环境或后端构造失败、分配失败均返回空，临时资源由 RAII 回收。`ProcessLog(role, platform) noexcept` 接受空后端。对合法角色，平台、控制块、队列、非零运行号或线程分配失败时 `start()` 返回 Unavailable，未启用的接收端提交返 Closed，公开 flush 和 close 均返 Closed。管理者自身分配失败也按此路径使用默认 `EventSink{}`。不得误报 Started，不把写盘失败当作过滤失败。非法角色为 InvalidRole，不进入业务。重复 start 返回 Unavailable，不改变已启动的写者。
- 空接收端也可确认桥已安装，随后业务可继续。只读平台另建，失败时 location 为 Unavailable，合法未取消的报告查询为 ReadFailed。导出须先按第 4.3 节判目标和预检，只有预检已成功且源不可用的合法未取消请求才为 ReadFailed。创建协调器失败按缺省协调器处理。构造与启动异常均在管理边界转换成封闭结果，不交出半初始化对象。已启动线程后发生异常仍按第 3 节关闭。
- 先停回调和新任务，取消并回收导出，记录窗口、托盘、业务清理和退出结果，解除 Qt 桥，排空且回收写者，最后销毁 Qt 应用并恢复原处理器。写者关闭状态不能改变停收、输入释放或退出意图。

## 2. 事件与隐私 · AC-01 至 AC-03

### 固定格式与关联

当前及备份均为无 BOM UTF-8 JSON Lines，每条由 `QJsonDocument::Compact` 的单层对象和一个 LF 组成，合计最多 2048 字节。不截取半条。用同一个事件描述表约束写入、报告、导出和调试输出。下表以外的字段一律不接收。标识符和结果使用稳定英文常量，不翻译。

| 字段 | 来源及约束 |
| --- | --- |
| `v, time, role, runId, seq` | 版本 1，采集时 UTC 毫秒 `yyyy-MM-ddTHH:mm:ss.zzzZ`，004 的角色名称，每次角色进程启动新建的随机非零 64 位临时编号，单进程写者按输出顺序从 1 递增的 64 位序号。重开文件及轮转不重置。 |
| `module, event, level, result` | 按下表选择模块和事件。`begin, ok, cancelled, stopped, recovered` 为 info，`skipped, rejected, degraded, retry` 为 warning，`failed` 为 error。Qt 固定映射另见下文。连续阶段用相同请求关联。 |
| `reason, errorCode` | 非正常结果必须有稳定原因，适用时再填实际系统或模块的 32 位无符号错误码。原因表为 `invalid, unsupported, identity, stale, timeout, busy, capacity, unavailable, access, io, format, cancelled, interrupted, unconfirmed, unknown`。不能传异常消息或错误描述。 |
| `channel, initiator, requestId, span, traceId` | 前三项为跨进程候选键。`span` 是本端诊断适配器在每次 ready 时分配的进程内递增非零 64 位编号。`traceId` 取经校验的单次请求诊断编号。五项共同构成 `RequestRef`，全部有或全部无。禁止复制连接号、会话号或凭据。 |
| `parentChannel, parentInitiator, parentRequestId, parentSpan, parentTraceId` | 仅用于本地 `ipc.handoff`，须具备完整父组和子组。两个请求均已有合法引用。 |
| `subject, stage, certainty, exitCode, uptimeMs, lastHeartbeat, retryDelayMs, attempt` | 故障事实组的前三项必需，分别为目标角色、阶段、`confirmed / suspected`。实际退出码 32 位，运行毫秒 64 位，最后一次已确认心跳用 UTC。重试间隔毫秒及次数均 32 位。无法获知的事实省略，不把未知写成 0。 |
| `count, source` | count 为正 32 位无符号饱和计数。source 只能取事件目录中的固定事件名或 `invalid`。用途见下表。 |
| `originRun, originSeq, originTime` | 仅第 4 节的轮转保留记录可用，三项取该角色首次输出该条记录时的运行号、序号、UTC 时间。禁止从业务传入。 |
| `groupIndex, repeats, omitted, pinned, countIncomplete` | 仅写者生成。第 4.1 节保留块的每行有组号 1–3，组首另有两个无符号 32 位饱和计数和两个布尔值，分别表示重复数、截断数、当前停止固定项和计数不完整。组内顺序按原输出先后。 |
| `anchorRun, anchorSeq, repeats, omitted, countIncomplete` | 仅限第 4.1 节的 `diagnostics.fault_counts`。前两项为组内首条 recovery 原始运行和序号，非零 64 位。后三项同组首。不得含 groupIndex、pinned、来源记录、请求或普通 count。 |

所有 64 位值以无前导零的十进制字符串保存，避免 Qt 5 JSON 数值精度损失。时间须严格解析后回写一致。32 位无符号值只允许整数。拒绝负数、溢出、错型、未声明枚举、未允许的字段组合和超长记录。校验失败只累加拒绝数。禁止调用方把设备值转换成编号或计数。

### 跨角色关联

T02c 在 [006 的 onDiagnostic](../006-local-ipc/plan.md) 外按本地连接上下文绑定 span，连接结束时封闭，迟到通知不得借新 span。仅身份和消息已校验的业务请求与答复可携带引用。沿用非零 `std::uint64_t` 请求号，答复及同请求的重试不换号。握手、单向进度与快照、拒绝消息只报本地事件和原因，不复制任何头字段。不得为它们补号。以下箭头表示请求方向，答复反向，创建端不必是发起方。

| 通道 | 请求方向及允许类型 |
| --- | --- |
| Settings | Widget → Service，GetStatus |
| Settings · 仅后续 [013 配置扩展](../013-settings-protocol/plan.md) | Widget → Service，ConfigBegin、ConfigRead、ConfigReadEnd、ConfigWrite、ConfigCheck、ConfigApply、ConfigResult、ConfigAbort。配对应答和生效条件见第 6 节。 |
| Management | Widget → Watchdog，QueryService |
| ServiceHealth | Service → Watchdog，RegisterReceiver、UnregisterReceiver |
| ReceiverControl | Service → Receiver，BindStream、StopStream |
| ReceiverHealth | 无请求，只允许无关联组的单向进度 |

`ipc.request` 由发起方发送和接收方受理时各记一条，`ipc.reply` 由答复方发送和发起方收到时各记一条。仅当本角色在表中、发起方方向正确且编号非零才接收。父子交接要求本角色是父请求接收方、子请求发起方。关联组不得用于其他角色代报。拓展消息时同步修改方向表。

**联动提案，待 006、009 同步审查。** [001 AC-07](../001-client-conventions/spec.md) 和 [009 AC-05](../009-process-integration/spec.md) 要求正常生产请求可配对。现有三元组在重连后可以复用，保留文件又可能只剩连接 A 的发起方及 B 的应答方。仅凭本地 span、序号、四条完整行和稳定快照无法区分这两种情况，须另有受信的同一次交互证据。

- 006 在原有通道上为每个新业务请求独立生成非全零的 16 字节随机 `traceId`，同请求重试及应答原样沿用。它与请求号共同校验，无鉴权、业务寻址或重试资格，不从负载、设备、账户、连接、握手或会话派生。握手、单向事件及拒绝诊断不带它。与 [006](../006-local-ipc/plan.md) 对齐的 v2 提案仅在上述请求与回复的 40 字节基础头后带 16 字节扩展，JSON 长度至多 1008 字节，总帧仍至多 1064 字节。006 负责线上格式、错误回显与版本拒绝。错误回显不能确认应答或延长原期限。不得从旧帧、测试运行器或时间自行补号。005 只接收已通过原校验及新编号核对的业务诊断。任何旧版不含该字段的关联行均不能自动确认，旧版未关联的合法行仍可读。
- 006 在 4 次取值均不可用、全零或与当前在途编号冲突时，用全零扩展标记本次无诊断编号，答复仍须精确回显。它不是合法的日志编号。两端都保留原业务、终态和清理语义，不产生这次请求的 ipc.request、ipc.reply、handoff 或其他关联引用。在原应记 ipc.request 的时点分别把一次 `onDiagnostic(CorrelationUnavailable, Failed, TraceUnavailable)` 映射为 `diagnostics.correlation`。该行只说明诊断关联不可用，无通道、请求、段或其他标识，不得导致业务重试或错误的成功配对。
- 005 与 T02c 在标准库边界使用 `std::array<std::uint8_t,16>`，输出按原字节顺序每字节两位小写十六进制，共 32 位。拒绝全零、缺项及非规范形式。两端原样保存，不在其他事件中单独复用。与随机 runId 一样，以合规生成器独立取值为前提，不能提供抗同账户伪造或不可观测的随机碰撞保证。发现同一编号指向不同候选键或不同本地段时，相关组全部未确认。
- 本地先按 `(role, runId, span)` 分段并按 seq 排序。保留块中的上下文不参与。先按原三元组检查唯一性，再核对同一次请求的编号。每个候选键只允许发起方、接收方各唯一一段。每段恰有一个请求和一个随后答复，角色、方向、次序严格正确，四行及关联引用的 traceId 必须全部一致。父子交接须在同一交接角色和运行内分别精确引用两个已确认请求段，且两编号不同。任一条件不满足、重复、重连或重启同号多段、缺失端点、已知丢失或序号不可信时保留各段并标未确认。禁止用跨端 span 相等、墙钟、相邻行、跨通道序号或最近候选拼接。日志关联不参与鉴权、重试或业务决策。

上述字段与接线以三份规格一致且均通过独立复审为实施前置。005 用纯值夹具检查，不引入 IPC 依赖，不改生产入口或实现协议。

### 事件目录与字段组合

所有事件必须提供基本字段。下表列出可选项和例外。warning、error 必须有 reason，可附实际 errorCode，其余等级省略两项。仅允许表内的扩展字段。除下文内部记录外，阶段固定为 `startup, config, resources, ipc, device, input, cleanup, shutdown, storage` 之一，取实际发生阶段。基础操作以模块与事件说明阶段，process.cleanup 与 recovery 显式填 stage。

| 模块 | 事件、结果及附加字段 |
| --- | --- |
| `process` | `start, ready, stop, exit, cleanup`。生命周期用 begin、ok、stopped、failed。cleanup 可记 cancelled、degraded，必须带 stage。 |
| `config, resources` | 前者 `load, commit, verify, rollback`，后者 `translation, common_style, light_style, dark_style`。结果限 begin、ok、skipped、failed、degraded、recovered。仅配置提交路径可带合法请求组。 |
| `ipc` | `connect, disconnect` 用 begin、ok、failed、stopped，`reject` 用 rejected，均无关联组。`request, reply, handoff` 用 ok，须有合法关联组。父组只允许 handoff。 |
| `device, input` | 前者 `select, connect, switch, disconnect, reconnect`，后者 `receive, map, dispatch, cancel, release`。操作可用 begin、ok、cancelled、stopped、skipped、failed、degraded、recovered。仅经已校验请求触发的设备操作可带合法组。 |
| `recovery` | `fault, retry, resume, halt` 分别为 failed、retry、recovered、failed。均须有 subject、stage、certainty。可附已知 exitCode、uptimeMs、lastHeartbeat。retry 必须附 attempt 和 retryDelayMs，halt 必须附实际 attempt。仅合法请求触发时可带关联组。 |
| `diagnostics` | `storage` 必有 stage=storage，degraded 表示写入故障，recovered 时可附未确认保存条数 count。`correlation` 只用 failed/unavailable，禁止任何扩展字段和错误码。`export` 只用 ok、cancelled、failed、degraded。内部 `suppressed, dropped, rejected` 分别为 skipped/capacity、degraded/capacity、rejected/invalid，必须带 source 和 count。 |
| `diagnostics.qt` | Debug、Info 仅详细开启时汇为 ok 和 count。Warning 记 degraded/unknown，Critical、Fatal 记 failed/unknown，后两类不附 count。不复制 Qt 参数。 |
| `detail` | `frames, mappings, heartbeats` 仅在详细模式用 ok 和 count。分别取本端已校验快照数、映射处理次数、合法心跳数，不能把原始字段当计数。 |
| `diagnostics.retained` | 仅写者生成的轮转保留块结束标记，结果 ok，count 对应该块实际行数。零行不写标记。 |
| `diagnostics.fault_counts` | 仅写者生成的分组绝对计数，结果 ok，只允许上表所列五项内部字段。不得当成新故障、普通统计或上下文。 |

基础事件两种构建始终可用，不依赖可能被 Release 禁用的调试宏。详细开关默认关，沿用 [config.py](../../apps/windows/motedeck/src/motedeck/config.py) 的 `diagnostic_trace_enabled`，上层在取得已提交设置后调用，关闭后停止新统计。原有配置提交和跨进程同步留给配置与集成任务。新增事件或字段需在所属功能的规格中同步说明允许来源、字段组合与隐私用例。

### 过滤边界

- **从入口限制。** 不提供自由格式日志。禁止蓝牙地址、设备或容器标识、HID 或文件路径、账号、令牌、会话凭据、原始消息或输入报告、键名与键值、动作参数、前台标题、映射文本、草稿、配置及事务内容、恢复记录、录音与识别文本。不得换成摘要、部分原文、可逆编码或文件名。诊断失败不走标准输出、标准错误或其他文件。
- **Qt 消息。** 设固定 `motedeck.diagnostics` 类别，所有类别的具名处理器只按上述 `QtMsgType` 映射，不复制类别、正文、文件、函数、行号或上下文。业务一律走事件接口。确需 Qt 自身日志宏时，产品代码只能使用经审查的固定英文常量，无插值、格式参数、拼接或动态上下文。禁止将敏感内容直接交给 Qt 诊断。测试中的合成输入只允许在隔离夹具内产生。
- **读取二次过滤。** 对每个完整行限长后解析，校验版本、字段、所属角色和取值，再从允许的类型重建并规范序列化。要求与输入逐字节一致，拒绝重复键、额外字段、伪造自由文本、尾随内容和断行。报告、清单及 ZIP 禁止直接复制源行、异常或路径。跳过的记录只计数并标为部分结果。

### Qt 生命周期、致命报告与重入

[Qt 5.13.2 的 qlogging.cpp](https://raw.githubusercontent.com/qt/qtbase/v5.13.2/src/corelib/global/qlogging.cpp) 第 1684–1712、1728–1783 行显示，处理器指针可在进入回调前取出，重入时可能直接写 stderr。MSVC Debug 下，普通处理器返回后致命路径仍会向 CRT 传入原始消息与源位置。环境提升的 Warning、Critical 也能走此路径。按下列顺序封闭三个出口。

1. **应用前保护。** 入口主线程在任何 Qt 应用构造、类别初始化和工作线程前用无参构造 `QtMessageGuard() noexcept` 创建一次进程期保护。在与 Qt5Cored 共用动态调试 CRT 的 MSVC Debug 构建，先用 [`_CrtSetReportHook2` 和 `_CrtSetReportHookW2`](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/crtsetreporthook2-crtsetreporthookw2?view=msvc-170) 注册窄、宽两个静态具名钩子。成功后安装具名静默 Qt 处理器并保存原指针。Release 只装静默处理器，不引入调试 CRT。保护不可并存。安装任一项失败则撤回已取得的注册，报告失败并在创建 Qt 应用前结束。禁用其他组件换装这些处理器。没有共享同一调试 CRT 的证据时该配置不得通过验收。
2. **CRT 处理。** 保护期间对 `_CRT_ERROR` 进程范围生效，包括同时产生的其他同类报告。钩子不检查或拷贝正文和来源，按[报告钩子约定](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/crtsetreporthook?view=msvc-170) 写 `*returnValue = -1` 并返回 TRUE，阻止后继报告、调试输出或对话框。其余类型返回 FALSE。该值避开 Qt 的忽略和调试中断分支，仍由 Qt 终止。不得改变致命环境开关、模拟恢复、等待刷新或依赖致命消息落盘。此保护有意屏蔽同类 CRT 错误原文，其他断言和警告不受此钩子拦截。
3. **活动桥。** Qt 应用建立后，管理线程以同一接收端绑定桥。进程寿命内静态注册槽从未绑定到活动再到永久封闭，所有者串行操作，只有保护有效且原静默处理器仍在时才确认安装。安装失败保持静默，已暴露过桥函数即不可重试。第二个桥或解绑后重绑一律 `installed()==false`，不能改写现有处理器或槽。解绑先封闭桥接收门，再恢复静默处理器，等已进入者归零后清除指针。旧调用即使停在 Qt 取函数指针与进入接收门之间，恢复时也只见永久封闭的门。静态门和具名函数活到进程结束。全部 Qt 工作和应用析构完成后主线程才恢复最初 Qt 处理器，逆序撤销本次 CRT 注册，检查撤销结果。恢复失败标为清理失败，不打印上下文。
4. **禁止重入。** 静默处理器直接返回。活动处理器只准登记在途计数、映射枚举、通过固定接收端发布值或计数、退出登记。时钟和队列通知也只能走无消息、无等待、无异常的路径。处理器及其可达路径禁止 Qt 调用、通用回调、字符串转换、格式化、打印和分配。线程局部重入位只防直接重入，不能拦住 Qt 先写 stderr。整个诊断实现禁止调用 Qt 日志宏，不在处理器里调用测试探针。测试版如需核对静默处理器命中次数，只能以编译期隔离的固定原子计数器直接累加，不接收正文或可执行回调。正常 JSON、时间转换在处理器之外进行。

## 3. 从提交到释放 · AC-04 至 AC-06

### 回调、写线程与屏障

对照[旧版队列与关闭检查](../../apps/windows/motedeck/tests/test_logging_efficiency.py)。每个进程一个写者。按以下步骤处理。

1. **先登记再访问。** 调用方持有可复制的接收端句柄，共享控制块至少活到最后一个调用者释放句柄。原子字共用封口位和在途数，调用先以一次原子加登记并检查旧值。已封口立即减回并返回 Closed，不读业务对象。先进入者在发布记录或更新计数后才减回。封口用原子置位，不能仅靠读取一次布尔值。Qt 桥在处理器最外层登记，解除绑定时先停接收并等它清零，随后才封闭日志接收端。
2. **有容量时互不等待。** `LogPlatform` 提供固定槽位和原子发布接口。Windows 后端采用[对齐的无阻塞 SList](https://learn.microsoft.com/en-us/windows/win32/sync/interlocked-singly-linked-lists)。预分配普通池 2016 项和保留池 32 项，另有一个控制标记。失败、故障确认、清理、停机、重试及恢复优先使用普通池，普通池耗尽时才取保留池。成功取槽即按值复制并压入共用待处理链，通知写者。写者原子摘链、反转，按发布顺序处理并归还原池。普通记录不能取保留池，允许使用的池均无可用槽才算容量丢弃。不能因另一写者或生产者持有互斥而丢记录，不能在回调中等待、动态分配负载、格式化、写盘或调试输出。后端的故障报告状态更新在写线程，T10 自身另保留停止责任。
3. **分类计数。** 发布前非法事件、无可用槽分别原子累计 rejected、dropped，按固定事件枚举索引，未知项只计 invalid。详细关闭忽略增量，不记损失。写者对已接收的成功收帧、映射、分发、Qt 警告及重复故障按单调时钟每 1 秒一窗，每窗保留前 8 条并汇总其余数量。分组键为模块、事件、结果、原因、目标角色、阶段及确认状态，值缺省用独立空项。首个故障、首次确认、现有签名表内未匹配的错误码、状态转换、重试、关闭、释放和恢复不得被前一组限流，带请求的关联链也不合并。故障归组先于限流。仅命中第 4.1 节保留签名的 fault 算重复。同一键前 8 条可见的重复和随后被限流的重复都计入对应故障组。`diagnostics.suppressed` 按事件计数，只统计未逐条输出的数量，不参与分组重复数相加。明细和 Qt Debug、Info 每窗每类汇总，累加实际输入次数，提前屏障只输出尚未报告的增量。容量计数、正常限流与写入损失分开饱和累加。汇总由写者直接编码，不再入队。
4. **刷新水位。** 管理线程串行提交独立的带代次屏障标记到同一待处理链。以标记入链为界，覆盖所有已发布项和此前完成的原子计数更新。未发布的在途事件可归入下个屏障。写者按顺序处理至标记，用原子交换取走各类别累计值，按第 4.1 节先输出未报汇总和有变化的分组计数，再刷新后答复。任何必要记录未保存不能回 Complete。交换可覆盖少量更晚完成的计数，后续不得重复。限流窗内提前汇总只清已报告数，不重置本窗额度。正常每 64 条或 250 毫秒先到者刷新，故障、轮转、屏障和关闭强制刷新。超时不取消在途屏障，标记及结果由日志持有。新刷新在同一超时预算内等旧屏障释放后另发新代次，不能把旧回复当新水位确认。
5. **关闭与再等待。** 管理者先停业务回调，记录清理与退出结果，解除 Qt 桥，再封口。关闭与屏障提交在管理侧串行化，封口后 flush 返回 Closed。写者等所有已进入的生产者完成，再排空队列、取走末尾计数、刷新、关闭句柄并释放互斥。无后续事件也须结算。正常关闭由管理者 join 后返回 Complete。发生过丢弃、拒绝、降级、写入或刷新失败时，本次运行后续屏障及最终关闭均为 Incomplete，正常限流除外。默认等待 1 秒，关闭超时仅返回 Timeout，管理者保留桥、队列、线程、缓冲与句柄并请求取消在途 I/O。重调 close 继续等待同一轮，完成后重复调用返回缓存的最终结果，不重做清理。接收门与超时状态由对象持有，禁止借用等待者的栈、分离线程、强杀或在回调和 GUI 线程等待。业务释放先于诊断等待。
6. **最终所有者。** `ProcessLog` 在管理工作线程上创建和析构。调用方持有管理任务和它拥有的日志，窗口与回调只留可失效的接收端。Timeout 表示还有工作，不得释放最后一个所有者、提前析构或让 GUI 接手。由同一管理者再次调用有限时长 close，确认线程退出并 join 后才允许析构。未启动或启动失败的 Closed 不需 join。析构不反复 close、不隐式承担无限等待。管理者异常退出路径使用同一清理状态机，所有者在停止条件满足前不能离开作用域。共享控制块不能让最后一个晚到回调负责回收后台线程。取消请求必须不等待底层操作完成，无法取消时保持待关闭并异步等候。

### 文件边界和保留

1. **当前组。** 普通权限从 `FOLDERID_LocalAppData` 取得当前用户根，子路径固定为 `MoteDeck\logs\cpp\s-<Windows 会话号>-<登录时间>`，两个数均为规范十进制。会话号用 `ProcessIdToSessionId`，本机[WTSQuerySessionInformationW](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsquerysessioninformationw) 查询 `WTSSessionInfo`。核对缓冲长度、会话号和 [WTSINFOW.LogonTime.QuadPart](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/ns-wtsapi32-wtsinfow) 为正，原整数直接作为登录时间，不使用连接时间和本机当前时间。释放 WTS 缓冲。无权限、系统服务不可用、用户或组无法确认时不选其他目录，写者降级，读取返回不可用。目录名不进入输出。高权限接收进程须另行设计，不用用户可控目录。
2. **写权。** 仅允许 `Widget.log`、`Service.log`、`Receiver.log`、`Watchdog.log` 和各自的 `.log.1`。不建锁文件。使用当前用户与系统专用的跨会话 Windows 命名互斥，键由用户、组和角色组成，另设同用户维护互斥。写者线程以零等待获取本角色写权，持有至关闭，重复实例不得写入。接管已放弃的互斥后重查登录、目录、文件和未完成轮转。任一检查不明均降级。维护锁争用仅跳过本轮维护，写者互斥不可用于进程鉴权。
3. **注销与复用。** 启动时持维护互斥，仅考察当前用户下严格匹配的直属组。按下表先对候选组核查一次，再按 004 顺序非等待取得该组四个角色的写者互斥，在全部持有时第二次核查。当前登录、目录身份、结束证据种类和对应值须两次相同。争用、互斥遗弃后尚未复核、结果变化或不确定时跳过本组。两轮合格的已结束组按已知文件最近修改时间降序、同一时间按组名升序排列，保留首组。删除更早组前仍须持有全部四把锁并复核目录、文件与证据。若排序后曾释放该组锁，须重做整组核验并确认保留组和排序仍有效。只删除核实过的普通槽位文件，空目录才移除，不递归、不动未知文件。存疑或删除失败留到下次启动重查。
4. **受控路径。** 从本机卷根起逐级以 [CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) 打开，目录用 `FILE_FLAG_BACKUP_SEMANTICS` 和 `FILE_FLAG_OPEN_REPARSE_POINT`，不共享删除并持有父链到操作结束。验证最终规范位置、卷号、文件 ID、类型及所属用户边界。只在已核实的父目录下创建固定子项，创建后重验。文件先无截断打开，不跟随重解析点。拒绝设备、目录型文件、硬链接数不为 1、越界、无法核验及身份变化。读者共享读写和删除，不阻碍轮转，缺少源时不创建。写入、重命名及删除前再次以已持有句柄与当前名核对，按已验证句柄操作，禁止改用事后解析的路径删除。

### 旧登录结束证据 · AC-04

[WTSEnumerateSessionsW](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenumeratesessionsw) 的可见范围受 Query Information 权限影响，返回值、数组和计数没有全机完整性标志。即使两次成功且包含当前会话，缺少某号也不能证明该号已经注销。清理改为核对每个组自身的证据，不要求枚举全机、提升权限或修改访问控制。

每轮以本机 `WTS_CURRENT_SERVER_HANDLE` 调用 [WTSQuerySessionInformationW](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsquerysessioninformationw)，信息类为 `WTSSessionInfo`。先确认当前登录与启动时一致，再明确指定候选旧号。禁止把 0、`WTS_CURRENT_SESSION` 或解析失败的目录当旧号。成功需有足长的 `WTSINFOW`、匹配的 SessionId、非空登录用户和正 LogonTime，用户字段不保存。失败立即保存 `GetLastError()`，再清理缓冲。适配层每轮返回 `Active / Reused(newLogon) / Absent / Unknown`，保留 Reused 中的实际时间用于复核，不得先把两种结束证据合并成布尔值。

| 本轮定向证据 | 处理 |
| --- | --- |
| 当前组，或同号成功且登录时间相同 | Active。包括 [WTSDisconnected](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/ne-wtsapi32-wts_connectstate_class)。 |
| 同号成功且登录时间不同 | Reused。两次须取得同一有效的新登录时间，旧组才具备号已复用的证据。新组仍受保护。 |
| 旧号与当前号不同，且**定向查询**明确返回 [ERROR_CTX_WINSTATION_NOT_FOUND，7022](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--6000-8199-) | 该错误明确表示找不到指定会话。仅在本轮本机枚举也成功、可见当前号且未出现该旧号时记 Absent。枚举只能否决冲突。两次均为 Absent 才具备旧会话已不存在的证据。 |
| 其余情况 | Unknown。包括普通查询失败、访问拒绝、服务不可用、忙、超时、零时间、缓冲异常、枚举与 7022 冲突、只有缺号或无法取得候选证据。不能用通用的文件未找到、无效参数或空用户名代替 7022。 |

只有两次相同的 Reused 或两次 Absent 可以进入已结束组排序。两次结果不同，即便都看似结束也不清理。系统没有保证所有已注销的会话查询都返回 7022。未收到上述明确结果时本次保留，后续启动继续复查。不得以存留天数、空目录、最近写入时间或无写者代替会话证据。

### 轮转及降级

写前按编码后字节数含 LF 检查，若 `size > 524288 - recordBytes`，先刷新当前文件，保持原句柄和写权，以句柄在同目录替换唯一备份，成功后关闭该句柄并新建当前文件。恰好写满允许。替换失败不预删备份、不向满文件追加。已替换但新建失败时保留备份，重试只重开当前文件。外来超限文件不接着写、不移为超限备份，转入降级。短写先尝试恢复至写前长度。无法确认时停止写入，重开检查后仅在本角色独占且已确认原始长度的当前文件中截去最后一个 LF 后的残行，无法安全处理则保持降级。读者只取完整行。禁止因恢复重复移动同一批记录。

目录、打开、写、刷新、轮转或写权失败时关闭本次写句柄，进入降级。写线程用同一白名单生成 `diagnostics.storage` 的阶段、原因和适用错误码及后续记录，直接尝试 [OutputDebugStringW](https://learn.microsoft.com/en-us/windows/win32/api/debugapi/nf-debugapi-outputdebugstringw)。该调用返回 VOID，只累计尝试，不推断送达或失败。可观测的编码错误或替身拒绝在内存另计，不递归、不写其他文件。文件损失按未能确认刷新的记录数计一次，同一条的调试尝试不再累计文件损失。持续失败仅在有新记录时按单调时钟至多每秒尝试一次，不循环等待或重放一般事件。重新取得写权并成功写入后记录 recovered 与未确认保存数，不撤回此前的 Incomplete。

## 4. 故障报告与 ZIP · AC-02、AC-03、AC-07、AC-08

### 4.1 有界故障保留

按[旧版故障保留用例](../../apps/windows/motedeck/tests/test_failure_retention.py)保留首个故障、前因、确认事实及停止结果。T10 的监测方按同一事件表提交经核实的状态。Watchdog 可报告 Service、Receiver，Service 可报告 Receiver。普通 warning 不推断为故障。T10 维护当前已停止重试的目标及脱敏摘要，在登记停止意图时同步更新，不能依赖异步文件写入成功或日志反推出业务决策。即使队列已满或磁盘故障，仍可从存活的监测方查询该摘要，标记持久化未确认。真实业务和查询接线由 002 T10 完成，005 用记录替身验证接口。

1. **归组。** 写者按报告角色、本次运行、subject、stage 维护故障组，先识别重复再限流。以组内第一条 recovery 的原始运行、序号作锚点。首个 fault 建组，带同运行前一条已校验基础事件作为上下文。缺少开端的 retry、resume、halt 也建组，标记缺少前因。到 resume 或 halt 为止，只有与组内仍保留的 fault 的 certainty、reason、errorCode（含缺省）全部相同才累计 repeats。首次出现不计重复。怀疑转确认留两条，后续怀疑不得降级结论。不同原因或错误码的首次确认作为新事实。每个 halt 保留实际最终次数和结果。
2. **容量与固定项。** 每个报告角色至多 3 组，按首次建立顺序淘汰最早未固定组。每一目标在该报告角色下只固定最近尚未解除的 halt 组，至多两个目标。按写者实际处理顺序，新 halt 解除同目标之前的固定并固定本组，明确 resume 解除同目标的旧固定。普通故障、重启或跨阶段分组都不能解锁。一个终态若需新组，先按其语义释放同目标旧固定，再执行淘汰。每组最多 32 条，优先保住上下文、锚点、首个 fault、首个已确认 fault 和最终 halt 或 resume，剩余优先保留不同确认事实及最近重试。重复只增计数，不占事实槽。溢出先删最早可移除的中间记录、重试或非确认项，再删最早可移除的确认项。每删一条 omitted 加一。被删签名不另建无限历史表，之后再次出现按新事实保留，不据缺失签名推算重复。移除 fault 签名后 countIncomplete 锁存为真。整组淘汰时把其已保留条数与 omitted 饱和累加至新组 omitted，表示保留范围截断，不把旧组 repeats 转给新组。计数均按 32 位无符号饱和，超过上限置 countIncomplete。报告独立给出各组 pinned、omitted、repeats、countIncomplete，存在截断、部分计数或证据不全即标报告不完整，不据此把成功写入的刷新收据改判为失败。
3. **不轮转也能读到计数。** 已正常写出的 fault 按相同分组规则重放一次。被限流的重复只更新写者内存。每个组至多一个脏位，限流命中、截断或计数不完整的变化置脏。每个汇总窗结束、普通定时或条数刷新、屏障和关闭时，按建组顺序为每个脏组各写一次 `diagnostics.fault_counts`，至多 3 行。重复本身不触发逐条强制刷新。更换或淘汰脏组前先结算。按原始锚点把当前绝对计数写入同角色文件，只在行及其前置记录实际刷新成功后清脏。组终态不改锚点，锚点和脏计数在组被复用前必须一并结算。只有发生变化才再生成。该内部记录不参与采样、故障归组或触发额外汇总。编码或写入失败沿用第 3 节降级和损失状态。
4. **回读计数。** 普通事件按文件顺序回放。每条分组计数必须对应当前已知唯一同角色、同原始运行与序号的锚点，不得回退、清除已知不完整状态或使 omitted 与已回放的容量变化冲突。合法计数直接替换该组的累计值，相同值不重加。之后逐条故障从该值继续累加。跨组的 suppressed 不摊派给任何组。无效行、残缺计数、锚点缺失或已知写入损失时只报告能证明的下限及不完整。恢复先重建已验证文件前缀，禁止将未确认的计数或故障从旧缓存当作落盘事实重放。只有锚点和事实匹配且能确认之前水位时才可续写同组计数。已知损失由 storage 恢复行及报告保留。断电或外部终止前尚未发布的最后一批不能由文件推断，离线只陈述截至最后可信记录的统计。
5. **同文件续存。** 先冻结轮转前已输出的事实和已受理的分组计数，不含触发轮转的下一条普通记录。将当前文件刷新并转为备份后，新当前文件开头写完整快照，成功刷新后才追加下一条。轮转由计数行触发时，完整块已包含该绝对计数即可结清，不递归输出脏组。每行带首次输出的 originRun、originSeq、originTime，当前行使用新 seq。按组首次建立顺序给出 groupIndex，组首含 repeats、omitted、pinned、countIncomplete，其余行只附组号及来源。最多 96 行加一个 `diagnostics.retained` 标记，含待写记录至多 98 × 2048 字节，仍按单文件上限检查。没有组不写块。块内事件、计数和标记不再次进入故障归组或请求配对。
6. **恢复固定项。** 从备份到当前读取。文件开头连续、组号和数量合法、同角色、元数据一致、结束标记完整的块才能替代此前累计的故障视图。各组最多一条同运行非故障前因，其余为同一运行、目标和阶段的 recovery，按原序排列，以原角色、originRun 和 originSeq 核对来源。组首 pinned 直接表达快照截止时的当前未解除停止，不能从组号、建组时间、不同运行的 seq 或运行号大小重算。只有含最终 halt 的组可固定，同目标至多一个。可比较的同运行后续终态与固定项冲突、或与已知连续历史的固定项冲突时整块无效。合法块按显式固定关系整体恢复，随后新事件按文件顺序更新。例如同一 Receiver 的两个故障按 Device、Startup 先后建组又按 Startup、Device 顺序停止，固定 Device。换运行恢复本块后仍固定 Device，直到有明确恢复或新停止。
7. **残块。** 中断或无效块不得进入视图，标不完整。写者重开先从有效备份及当前重建，新块完整写出并刷新前不得覆盖最后一份有效备份。仅当当前为本角色可证明的中断块且原件可复核时才在持锁复查后重建当前块，来源不明则降级。所有记录仍服从字段白名单和文件上限，不新增常驻文件。

   判断断写必须保留原始字节的行边界。只要任一以 LF 结束的完整行未通过第 2 节或保留块结构校验，即使只有最后一行非法、解码统计恰为一次丢弃且备份有效，也不得截短、覆盖、轮转或追加。标不完整，保留两份原件，按第 3 节降级。不得由压缩后的无效行计数反推是否存在 LF。执行任何截短前必须先完成全部可见完整行、块及备份来源的核验。

   可重建的中断块须有同角色有效备份、连续合法且与备份重建事实一致的保留行前缀、尚未出现完整结束标记，后面只能是文件结束或唯一未以 LF 结束的残尾。核对组号、原始来源、写者运行和连续输出序号，排除额外完整行和来源冲突。合法保留行恰以 LF 结束而下一行尚未写入，与非法行已写完 LF 分开判断。持写权复查两槽身份和范围后才可在当前槽重建，备份留到新块刷新成功。普通尾行的断写只允许按第 3 节恢复到已证明的写前边界。

`FaultReport` 返回组、完整性、读取状态和已校验事实。无故障为空列表，读失败单列。跨角色只按第 2 节唯一关联补充交接，缺失恢复不能推定成功。停止后查询优先展示目前责任方确认的状态，历史项按原来的运行和目标分组。不得把恢复记录原文或共享内存放入报告。

### 4.2 刷新和快照

`RoleSet` 为四种角色的非空子集，设备页默认选四个，无新增选择控件。报告和导出共用只读入口。上层传角色集、共享取消标记及导出目标。每个指定角色分别判断写者和刷新状态。不得拉起离线进程、额外建通道或等待未来故障。

**一次读取一个来源。** `LogPlatform::openSnapshotSource()` 只读取得本次 `SnapshotSource`。它固定当前用户、会话号、登录时间、互斥命名域、规范受管根和组目录。内部 `SourceKey` 含上述归属值及已打开目录的卷和文件身份，按实际值相等比较，不靠路径字符串或每次重新查询后接受新组。根或组确实缺失时保留最近存在父目录身份和明确缺失的相对分量，用于判空。权限不足或未知不得当成缺失。所有身份仅供适配器和协调器在内存比较，不进事件、ZIP、调试输出或远程帧。

- 写线程初次成功取得本组写权和目录时发布不可变来源。供快照使用的成功收据还要求刷新时仍占同一写权且目录身份未变。未绑定或失权时不能凭运行号确认。发生写入故障时可以按第 3 节在原登录组重开，不能让旧票据沿用改变后的目录身份。写者发现登录组变化则停止向新组写入并降级，重新启动前不跨组续写。
- **恢复无需预先刷新。** 来源发布由写线程的开关状态驱动。初次打开或任一重试完成写权、原件、恢复和目录复核后，立即在管理同步边界公布本次实际来源，再恢复正常写入。降级、失权、关闭或无法验证时先撤销活动来源，保留运行身份直至封口。来源取自写线程，不能仅在启动或答复屏障时采样，也不能要求调用方先执行一次公开 flush。启动时降级、后由普通事件触发恢复时，紧接着的报告或导出可直接提交新屏障。既往文件损失仍使同源有效收据为 Incomplete。无来源期间的旧票据不得因此补认。
- 读者持有本次目录句柄至收集结束。写者探查、槽位前查、受控读取、后查、至多一次重读都经同一 `SnapshotSource`，只接受固定身份的来源。读前、读后及重读时重查登录与目录边界只能验证原来源。取回的句柄和 stamp 须指向该组下对应槽位。变化仅限同组普通槽位时才按下文重读。登录号、时间、用户、根、组或固定父链变动以及无法证明仍属本组时，丢弃整个来源和收据，返回 `read_failed`，不得降格为部分导出或换组选读。首次确认缺失的目录在本轮新出现时也按来源变动处理。确实稳定缺失且各角色离线可返回 `no_logs`。
- 为保持公开 flush 只返回四态，由后台身份快照向本地协调器提供以下扩展。写线程与读取器分别取得来源，不能由读取方把自己的键填入收据。临时未能确定源的写者仍视为未确认，不能因 currentWriter 缺项推定离线。

**本地刷新收据。** 诊断内部用以下值对象。它们不进入日志、导出清单、IPC、配置或 UI。计时使用同一单调时钟的绝对截止点。

| 值或方法 | 约定 |
| --- | --- |
| `WriterIdentity{role, runId, source}` | 运行中固定的角色、日志运行号和该写者自行取得的可选 SourceKey。`FlushCoordinator::currentWriter(role)` 返回可选身份，只能取自仍绑定的活动控制块或已核实的实例。已知运行但来源为空时保留该运行并判 unconfirmed，不能生成可采信的刷新凭据。没有身份不表示离线。 |
| `FlushTicket{writer, generation}` | 写者控制块在串行提交第 3 节的屏障时分配并保存。generation 为本次运行单调递增非零 64 位代次，成功发布才有 issued。不得换用上一轮代次或回绕复用。 |
| `FlushReceipt{ticket, status}` | 由写线程完成该标记前全部记录、计数和刷新尝试后产生。ticket 来自实际处理的标记及本写者身份，status 只能是 Complete 或 Incomplete。 |
| `SnapshotFlushContext{deadline, stop, lifetime}` | 每次角色探查独有的内部上下文。deadline 为本轮共用的绝对截止点，stop 为原请求共享的 `CancelFlag`，lifetime 为受所有者和任务共同持有的本次原子状态。每次新建，不复位、不借用调用栈，不与写者屏障代次混用。 |
| `FlushAttempt{status, issued?, receipt?}` | 内部接口 `FlushCoordinator::flushForSnapshot(const WriterIdentity& expectedWriter, const SnapshotFlushContext& context)` 的结果。LocalFlushCoordinator、写者内部提交函数和测试包装器必须沿用原上下文及共享状态。未发布时两项为空，已发布后放弃只保留 issued。Timeout、Closed、丢失或身份不符均不合成收据。 |

公开 `ProcessLog::flush(timeout)` 与本地协调器共享同一份内部屏障提交和等待逻辑，前者仅投影返回四态。协调器每次操作先从弱引用取得临时强引用，向预期写者提交**新的**屏障并取得完整 FlushAttempt，不能从公开四态反推票据。等待和关闭沿用第 3 节的同一串行化与超时语义，失效或封口不新建写者。已超时代次的完成通知只能回收原标记。

**取消与发布次序。** 保持公开 flush、close 的四态和 IPC 不变。公开 flush 不受他人快照取消标记控制。快照路径从探查任务把上述上下文传到真正提交控制标记的位置。

1. lifetime 初始为 0，只有 `Abandoned` 和 `Issued` 两位。读者取消、放弃等待、超时、任务被替代或所有者退出时，先以原子 fetch_or 置 Abandoned，再通知等待方并尝试取消系统 I/O。不得只依赖系统取消。stop 自首次置位起不再复用。快照在获取刷新串行权、等待旧标记退出、等待收据时按共同截止点和至多 10 毫秒一段的等待复查 stop、Abandoned、封口及时间。每次获得锁或被唤醒后再次检查，禁止因旧屏障恰好完成而跳过。
2. 写者控制块串行持有提交权，待旧标记清退后重新核对来源、运行、封口和代次上限。先准备好所有可能失败的票据存储。紧邻实际入链处再次读取共享 stop 与单调时钟，发现取消或 `now >= deadline` 即作废。仅有效时可将 lifetime 从 0 原子比较交换为 Issued，先被置 Abandoned 则失败。该次最终检查与成功占用是不可撤回的提交点，随后仅以不抛异常的固定操作提交下一代并立即调用 `publishBarrier`。中间不能再分配、等待、查询后端或调用测试回调。未成功占用不消耗代次、不改 pending 或前次收据、不发布标记。
3. 提交前取消或到期，内部以 Timeout 和空票据结束。封口按 Closed。提交后再取消、作废或到期，只停止本轮等待并丢弃确认，已入链标记由写者正常处理并释放，不能撤回、清空在途槽或把旧回复交给下一次请求。取消不影响其他调用者和公开屏障。读者将用户取消映射为 Cancelled，单纯到期或失效按下表标未确认或未知，既有错误优先级见第 4.3 节。

读取器在收集前保存 expectedWriter，先与本轮 SnapshotSource 的 SourceKey 比较，再核对 issued 的身份与其一致、代次非零，且 receipt.ticket 与 issued 逐项相同、两处状态一致且收据来自实际持有的同一来源，在收集结束时复查仍是同一写者。缺项、过期、错源、错角色、错运行、错代次、收集时换实例或超出截止时间，一律视为未确认，禁止降格成 offline。只有匹配且按时的实际收据允许判为 complete 或 incomplete。

| 写者判据 | 处理 |
| --- | --- |
| 本地活动写者，或集成层已核实为活动的同角色、同运行实例 | 通过注入的 `FlushCoordinator` 向本次快照开始时的实例请求第 3 节新屏障。收到同一运行、同一水位的 Complete，且收集结束前身份未变，才标 `complete`。 |
| 写者互斥明确不存在或可取得，且无已知存活写者，收集后复查一致 | 视为 `offline`，无需屏障。探查时不创建互斥或源目录，不把正在交接或已放弃的锁当成正常退出。 |
| 未能取得在线实例确认且写权被占、查询失败、交接、运行变化或在线缺少协调器 | 不能确定在线性标 `unknown`，已知在线但没能刷新标 `unconfirmed`，只收集可核验的已有文件。无法刷新不得声称完整。 |
| 屏障 Incomplete、Timeout、Closed、失联或回复实例和代次不符 | 屏障明确 Incomplete 时标 `incomplete`，其余标 `unconfirmed`。本轮记录不完整，即使下一次读取稳定，也不能抹掉已知损失。 |

**共同截止点。** 协调器可缺省，本地使用同一屏障，跨进程仅用已获批准的适配。006 没有远程刷新消息，禁止伪造确认。发起本轮首个写者探查前取一次单调时钟 `deadline=now+1s`。所有角色、当前实例查询、写者互斥检查、等待旧屏障、发布新标记、取得实际收据及收集后的写者复查共用它。重读不重置。只接受截止点前完成并交付的证据。文件读取、目录安全核查和 ZIP 写入本身不承诺一秒完成。若它们消耗了余下时间，不能在截止后发起新探查或补认已失效的证据。文件缺失不能推定活动写者已经刷新。

- 读取器每实例串行服务一次调用，另持至多一个可回收探查工作线程。按 004 角色顺序提交 `writerState`、`currentWriter`、`flushForSnapshot` 和复查，调用可能阻塞的系统或外部接口只在该线程。任务以值持有截止点和角色，以强引用持有不可变来源、独立探查句柄、协调器、取消状态和结果槽。读取文件与探查不复用可变句柄。读取线程以可中断的定时等待检查共享取消标记，只等到同一截止点或取消，过期即废弃该代结果，请求取消在途操作。无法创建探查线程、前一任务未退出或剩余时间不足时不堆积任务，不同步补查。已知在线记 unconfirmed，其余记 unknown。已确认的失败与损失保留。
- 探查任务在每次调用和答复前重查取消与代次，过期不能发布新屏障。迟到的结果只回收，不触及调用栈或后续请求。任务和受保护资源由读取器持有到完成。管理线程收回读取器前停止新调用、取消并等待在途探查实际退出、join。不可取消的底层操作不能把超时等待转移到 GUI 或回调。刷新超时不等于取消导出，仍可读取已核验的本组内容并标部分。
- **异常结算。** SourceKey 内含动态目录和用户数据。探查线程入口、失败回退及通知清理不能在异常保护外复制 WriterIdentity、历史观察值或票据。任务准备、复制、查询、调用协调器及结果交付中的异常均在相应边界捕获。正常结果使用无抛出移动交付。准备第一个结果前即有无需分配的退路，只置空可选身份，按已知在线位或此前已有身份标 unconfirmed，其他标 unknown。只检查历史身份是否存在，不复制其内容，保留既有不完整事实。禁止在 catch 中重复可能抛出的构造，禁止由探查异常终止进程或冒充 offline。所有分支都要使当次任务结束并唤醒等待者，过期结果不写回新任务。未能构造任务时直接采用同一退路。

每槽位只读最后 512 KiB，截断时丢弃开头的不完整行和末尾残行。收集前后复核全部指定槽位的存在性、身份、长度、修改时间，含原本缺少的槽位。发生变动丢弃本轮，整组重读一次。仍变动时仅输出能确认来源的完整行，标记不稳，同一文件身份不重复收录。对行和保留块按第 2 节、4.1 校验及重建。禁止扫描其他目录、旧会话、旧版日志、配置、事务副本、恢复标记、共享内存、草稿、回放和语音材料。

### 4.3 结果优先级和 ZIP 发布

参照[旧版导出](../../apps/windows/motedeck/tests/test_log_export.py)和[异步刷新用例](../../apps/windows/motedeck/tests/test_logging_efficiency.py)。按下列顺序返回首个终止结果。除 exported 均返回 fileCount=0，不提供原始异常或系统路径。

1. 角色集非法返回 `invalid_selection`。目标须为本地绝对 `.zip` 路径，支持 Unicode、空格和大小写扩展名。相对路径、设备、网络路径、数据流、目录、重定向路径或受管日志树内的目标返回 `invalid_destination`，不读源。目标语法和权限边界优先于取消。对合法请求在收集前、每个槽位、每次写成员前、最后发布前检查取消。检查时已取消返回 `cancelled`，已经观察到的错误不被后来取消改写，发布成功后不回滚。

   在判断平台指针、取消标记或源状态之前，先以不依赖平台实例的纯路径检查验证本地绝对盘符、一般路径分量及大小写无关的 ZIP 后缀，沿用 Windows 适配层相同的路径语法。空路径、相对或设备路径、网络路径、空分量、点段、保留名、非法字符和非 ZIP 等确定违规均为 invalid_destination。随后用平台执行受管根、父目录和既有目标的安全预检。平台为空时无法完成该步，按 write_failed、phase=temporary 处理，不能跳过检查直接返回 cancelled 或 read_failed。已确认的安全违规仍按 invalid_destination。预检成功后才查取消与源。上述早退均不创建临时文件、不改动源或目标。
2. 计算 incomplete。任何活动或未知写者未确认刷新、读错、过滤、截断、已知损失、残行、保留块不完整、重复收录风险或二次快照仍不稳均置真。没有任何可用行时，先判 incomplete，真返回 `read_failed`，否则全部缺失或为空返回 `no_logs`。两者均不建临时文件。正常缺少某角色或备份不单独算损失。
3. 至少一条合法记录才建包。合法空文件仍计成员，完全过滤掉的槽位不写入 ZIP。临时创建、写成员、编码、刷新失败返回 `write_failed` 并附 `phase=temporary`。最终目录、临时文件、目标身份复核或替换失败返回 `write_failed` 并附 `phase=publish`。阶段字段仅供内部区分，旧 UI 统一映射原写失败文案。成功才返回 `exported`、实际日志成员数 fileCount 和与清单相同的 incomplete。

采用 ZIP32 STORE，填 CRC-32、长度、本地头、中央目录和结束记录。至多 8 个日志及 1 个 `export-info.json`，无路径、注释和私有扩展。清单不超过 8 KiB。除 `schema_version=1`、`snapshot_attempts`、`snapshot_stable`、`incomplete`、`includes_configuration=false`、`includes_recordings=false` 外仅含 `flush` 和 `files`。flush 逐角色给出表内状态。files 每槽列固定文件名、`included / missing / unreadable / filtered`、导出字节数、丢弃行数、是否截断或变动。只有实际成员可标 included。清单不含运行标识、源路径、目标路径或文件身份。

**目标保护。** 目标验证仅查 FOLDERID_LocalAppData 下受管根及目录边界，独立于 WTS 当前组查询。不能以当前组无法查询为目标无效或临时写失败。受管根边界自身不能建立时不得暂存，明确的路径违规按 invalid_destination，其余无法完成安全预检按 write_failed、phase=temporary。已验证合法目标而源登录不可用时为 read_failed。沿用第 3 节的目录句柄与身份复核。先固定目标父链，按规范路径分量及目录身份同时排除整个 `MoteDeck\logs\cpp` 树和别名，禁止在组内暂存。记录原目标是否存在，存在时必须是普通单链接文件，保留卷号、ID、长度和修改时间。目标父目录不可用或临时创建受阻按临时失败处理。临时文件在同一父目录以独占 `CREATE_NEW` 创建，保留带 DELETE 权限的原句柄，核对身份并只向该句柄写入。刷新后在最终提交点再核对父链、临时文件、原目标的存在性、类型与身份。发生变化或无法确认时不得替换。

**取消提交点。** `ArchiveTarget::publish(CancelFlag)` 返回 `Published / Cancelled / Failed`。取消状态用本次请求共享原子标记，进入发布前检查一次，目录、临时句柄、原目标和所有重命名参数核验完成后，在实际调用系统重命名函数之前再以 acquire 读取一次。核验过程中收到取消且无已确定错误应返回 Cancelled，执行同一清理并由上层返回 cancelled，不得折成写失败。最终读取与系统调用之间不再做路径查询、分配、等待或其他回调。越过这个提交点后只以系统结果为准，成功不回滚。

用原临时句柄按 [FILE_RENAME_INFO](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_rename_info) 一次同卷重命名到已固定目录，原本不存在的目标禁止覆盖，已存在的目标只在最终复核一致后允许替换。不退回直写或跨卷复制。失败或取消时仅按本次临时句柄删除并关闭，清理异常附独立状态，不按临时路径删除后来出现的文件。沿用 006 的可信本机用户边界，不承诺抵御同一账户恶意进程在最终复核与系统替换之间竞态改写，重命名本身不提供目标 ID 条件比较。

设备页的忙状态、重复点击、关闭取消、迟到结果和中英文提示由 002 T04d 用替身对照[旧窗口测试](../../apps/windows/motedeck/tests/test_qt_settings_app.py)，T11 核对真实接线。库不操作控件或打开资源管理器。

## 5. 依赖、兼容与验证边界 · AC-09

沿用 004 的 C++17、Windows x64 SDK、Qt 5.13.2 Core 动态库和测试专用 GoogleTest v1.14.0。Qt Core 用于 JSON、时间及消息桥。Windows 文件、已知目录、会话、访问控制与调试接口用系统库 Kernel32、Shell32、Ole32、Wtsapi32、Advapi32，按实际调用私有链接。无需独立日志框架、Qt 私有 ZIP API、额外压缩库、外部命令或 Python。ZIP STORE 换取依赖和内存可控，导出包可能比旧版压缩包大。导出包不计入程序分发体积。 MSVC Debug 共用现有动态调试 CRT 的报告钩子。检查程序与 Qt5Cored 的实际 CRT 导入，并核对 Release 没有调试 CRT。请求诊断编号使每个引用增加 16 字节二进制内容，按实际结构对齐核对队列和单行上限，不改 2048 字节及文件容量。

**联动顺序。** 005 提供以上保护对象和受控诊断接口，[009 入口](../009-process-integration/tasks.md) 在 A 以保护对象统一拥有原静默职责，保留原三段观察、管理线程安装确认和恢复前任的检查。B、C 在 006 与 005 均独立交付后转交完整请求组，并同步更新帧夹具与隐私检查。T02a 的独立测试使用同一保护对象和合成请求值，不在入口添加测试后门。旧 C++ 测试草案中不带新标记的保留块无法核实固定项，应判不完整并保持原件。仅受影响的内部行按新增必填字段复核，不改旧客户端文件、已批准的控制通道、配置及 ZIP 成员上限。

新增项目库静态链接，无新第三方运行 DLL 或许可项。四入口接线前后按同一工具链、语言及配置分别核对四程序、DLL 新增项及字节差，记录实际变化。符号和测试程序单列，完整发布包和干净机验收留给 001 T08。若引入其他依赖，先更新规格、必要性、替代、许可及预计增量并复审。

`tests/CMakeLists.txt` 仅在原测试分支增加 `motedeck_diagnostics_tests`，私有链接 `GTest::gtest`、common、windows 和 `Qt5::Core` 对应目标。沿用 004 的发现模式、超时、输出目录和运行库，前缀 `diagnostics.`。自定义测试入口只在明确的测试子进程参数下执行单个角色夹具，需要 Qt 的路径均先启用进程期保护再创建 `QCoreApplication`，各独立桥或致命事件使用单独子进程。其余路径交 GoogleTest，发现阶段不碰文件。子进程由本组测试启动和回收，使用唯一临时根目录、测试专用互斥前缀和合成会话，不接触用户日志，不在生产入口加入测试参数。无需实际设备或 UI。正常四角色进程证据、模拟异常、真实入口、界面和实机分别按[清单](tasks.md)留证。

隔离 Qt 隐私子进程在专用 Windows 测试环境用 [WaitForDebugEventEx](https://learn.microsoft.com/en-us/windows/win32/api/debugapi/nf-debugapi-waitfordebugeventex) 观察本次自建子进程的 ANSI、Unicode 调试字符串事件，命令行只传用例种类。由创建线程处理事件直到退出，仅检查该子进程的调试字符串和终止状态，不查看其他进程。子进程标准流独立捕获至 EOF。CRT 仅在 Debug 设置已知的后继观察点及无交互报告模式，分别检查窄、宽报告的阳性对照和受保护时的零转发。测试自身输出只保留脱敏计数，不能依赖手工查看调试窗口。上述观察能力不链接到发行入口。

## 6. 后续增补 · Settings 配置通信 · AC-10 至 AC-12

本节与第 2 节单列的 013 行共同构成后续增量。依据 [013 方案第 2、3、5–7 节](../013-settings-protocol/plan.md)，只在本次联审通过后按其 A–D 分段启用。原 005、[006](../006-local-ipc/plan.md)、[009](../009-process-integration/plan.md) 和 [010](../010-config-transactions/plan.md) 的原始交付、测试基数和验收结论保持独立。

### 6.1 请求方向和可见证据

下表只供实现与检查消息分派。所有请求由 Widget 发起，Service 用原入站句柄答复。原 `GetStatus → Status` 不变，沿用原 Management 及 Settings 状态查询次序。配置协议不增加其他通道、单向事件、父子交接或日志字段。类型码为十六进制，不随日志输出。

| 请求 | 原柄答复 | 可核实的界限 |
| --- | --- | --- |
| 0110 ConfigBegin | 0111 ConfigBegun | 本轮传输应答，不代表已读或已写。 |
| 0112 ConfigRead | 0113 ConfigPart | 每次等待或取片独立成对。 |
| 0114 ConfigReadEnd | 0115 ConfigReadDone | 读完确认，与 010 的可写许可分开。 |
| 0116 ConfigWrite | 0117 ConfigWritten | 每片一次往返，不能记作提交。 |
| 0118 ConfigCheck | 0119 ConfigChecked | 每次查解析进度均是新请求。 |
| 011A ConfigApply | 011B ConfigApplied | 首次和显式重复各有独立传输引用，Queued 只表示本次受理。 |
| 011C ConfigResult | 011D ConfigOutcome | 每次查结果均独立，Pending、Final 和合法否定都不替代 Apply。 |
| 011E ConfigAbort | 011F ConfigAborted | 只涉及未提交传输，不能据此记录事务回滚。 |

1. **只记实际收发。** A 的 006 沿用 v2 的身份、类型、长度、请求归属、回显和时序校验。每一条新请求独立分配请求号及诊断扩展。006 发出方整帧写成功、受理方校验受理时各通知一次请求，答复整帧写成功及发起方匹配 Replied 时各通知一次答复。答复早于写完成时沿用原顺序保证。009 的 `IpcLogAdapter` 只从 `onDiagnostic` 生成 `ipc.request/ok` 和 `ipc.reply/ok`。业务回调、入队、查询缓存及结果通知都不补发这两种事件。
2. **沿用完整引用。** 009 将 006 的有效 `ValidatedRequest` 与该端点本次就绪取得的本地 span 组合，按名称映射为 `RequestRef{Settings, Widget, requestId, span, traceId}`。四条协议记录按第 2 节检查两个唯一有序段及同一非零编号，不能假定两端 span 相等。应用层合法否定（含 Denied）属于协议往返，`ok` 仅表示该次收发成功。协议拒绝仅用无关联 `ipc.reject`。错回显不产生成功答复，后续是否能匹配原请求由 006 在原期限内裁决。未知、短写、已封段、同号多段、编号冲突及实际丢失均不得按时间或票据补链。
3. **编号不可用。** 随机取值耗尽或无可用占位时，006 在线上回显全零扩展，仍按原传输规则使用有效请求号。009 在上述两个请求触发点各转交一次 `CorrelationUnavailable`，005 只记 `diagnostics.correlation/failed` 和 `unavailable`。未到触发点不补记，回复阶段不重复。整次无 `ipc.request`、`ipc.reply` 或关联字段。旧端不支持扩展、协议错误及无号降级分别裁决。无号不撤销授权、不改变业务判重或触发重发。

### 6.2 首次提交与隐私

- C 中 009 的 Service 所有者仅在当前 ConfigApply 的真实回调内，核对由 006 一次领取的 `ApplyEvidence`、本端连接及打开代。对首次新提交，取该证据中已验证的可选关联，与同一端点本地 span 合成完整引用，作为值随 010 首次处理项传递。无号、无法核实来源或未取得完整组时省略。决策只用原始业务证据，不读取诊断队列或等待落盘。禁止按句柄序号、业务缓存、片段、票据、后到回调或其他请求重算引用。005 的字段校验只知道方向和完整性，消息类型与首次资格须在接线处验证。
- 仅该首次处理的 `config.commit/begin` 和结算行可用同一份已固定引用。按 010 第 6 节，已核实提交或无变化为 ok，拒绝、取消、回滚或未确认为 failed，清理异常另报 `config.verify/degraded`。即拒不伪造已处理。新传输的 Replay、Conflict 和重复取结果不再记录首次提交。`config.load`、`config.verify`、`config.rollback` 均不带组。提交行不计入四条协议记录，不能凭它补齐缺失回复。断开后已受理的工作按 010 结算，只能使用原已固定值，旧段不复开、不借新段。D 的 Widget 只根据实际结果、回读和当前编辑事实裁决，不能用日志确认或清稿。
- 沿用第 2 节白名单。协议值仅允许在完整引用的指定列出现。即使首次票据中的 id 数值与合法传输 requestId 相同，也只允许从受信传输引用取值，不能另存业务号、重复关系或票据。禁止输出 peer、连接、句柄、flow、ticket、repeatOf、代次、版本、许可、草稿、分片位置或长度、文本、问题数组、业务结果对象、实体、动作、备注及任何片段、摘要或编码。仅沿用既有封闭原因与适用系统错误码。禁止把片段或业务号改作统计值，禁止给这些往返增加 `detail.frames`、映射或心跳计数。
- 分片请求仍走正常协议诊断，不另记分片内容或整轮索引。保留队列、限流、丢弃、轮转、屏障和导出上限。带引用的协议事件不合并，缺证据时仅报未确认。Service 管理者仅按 010 已确认发布的设置更新本进程详细开关，不从未确认的传输、草稿或其他角色推断。开关关闭不撤销基础诊断。失联时撤下当前资格，已受理业务、通信与编解码按各自所有者排空，日志接收端保留到最后清理通知结束，再按 009 解绑和关闭。禁止等待诊断来决定文件发布、回收或退出。
- 复用 `event.h`、`event_codec.cpp`、`request_correlation.cpp` 的现有类型和判据。本次不要求 005 修改代码、构建、运行库、存储格式或 ZIP 成员。协议分派在 006，真实接线与首次判定在 009、010 及 013。按 [013 M 与 A–D](../013-settings-protocol/tasks.md) 分段核对依赖、体积、隐私及新旧回归。若实物不支持该契约，先更新受影响规格并独立复审。
