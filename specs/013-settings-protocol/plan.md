# 013 · Settings 配置通信方案

对应[需求](spec.md)和[逐项验收](tasks.md)。以下均为拟议接口。受影响的上游规格按第 1 节联动复审后才允许改变公共契约。路径相对 `apps/windows/motedeck-cpp/`。

## 1. 交付顺序与联动

| 交付 | 依赖与模块 | 责任 |
| --- | --- | --- |
| A | 已验 [006](../006-local-ipc/plan.md) 的 `src/ipc/protocol/messages.*`、`codec/`、`channel/` | 按第 2、3 节增加短消息、Settings 连接视图和可领取一次的入站号。IPC 只理解固定的外层语法、原柄和有效性，不持有配置树、跨帧状态或写入策略。 |
| B | A 和已验 [007](../007-config-compatibility/plan.md) 的公开值定义，在 `src/app/settings_protocol/` | 两端共用预先限定的视图、编辑和结果值，精确编解码、受限缓冲、分片与重组。只用值，禁止引入 007 私有树、文件或系统接口。 |
| C | B、[009](../009-process-integration/plan.md) 角色调度及 [010](../010-config-transactions/plan.md) 完整验收，在 `src/app/service_settings/` 和 `src/app/service_config/` | 受信端口与入站原柄绑定。非授权读取、最终确认、重复引用、结算和失效。由 Service 保存并裁决，正式入口保留 Idle。用模拟对端独立验收。 |
| D | C，在 `src/app/widget_settings/`、两端角色所有者及 `tests/process/` | Widget 非阻塞客户接口、结算与重开，配对验证真实端点和隔离文件。无需等页面、托盘、设备或草稿实现。 |

**联动顺序。** 先由原规格责任方在既有验收范围之后单列此次扩展，逐项同步 spec、plan、tasks，并附本目录链接与回归范围。006 增列第 2、3 节，仅新增 Settings 规则、连接视图及入站号。005 第 2 节的 Settings 发起方向表补充这些请求，沿用已有事件及关联结构。009 增列配置意图、关闭排空和受限测试继承。010 第 5、6 节补充读取分步确认、传输失效与提交的同步、保留入站号的重复交付、调用方确认及角色接线。007 公共值按实物复核，接口不变。002 的 T04 首次使用点引用本项作为接线条件，不阻塞原有替身工作。各方既有 T07、T08、T11 等验收仍按原范围完成，绝不反向依赖本扩展。同步版本须与本项一起审查。当前设计不修改其他目录。需要超出上述契约的变更或独立修复须先补对应规格，不能靠改测试期望通过。

## 2. A · v2 上的 Settings 配置子协议 1 · AC-01、AC-05

**不修改旧帧。** 沿用 [006 第 4、5 节](../006-local-ipc/plan.md) 的 40 字节基础头、16 字节请求诊断扩展、最长 1064 字节帧、单帧 5 秒写和应答约束、每方向 16 个在途、每队列 64 条及 65536 字节、原有序号分配及关闭行为。新类型只在 Settings 使用。Widget 为 Connector 发起全部请求，Service 为 Creator 回复。每次包括后续片、进度和业务重复均是独立的新传输请求，分配新的 v2 请求号、序号及诊断扩展。没有单向事件、旧号重投、跨管道拼接和自动重发。GetStatus、Status 的类型、上限和正文仍是原值。初次业务读取前沿用 009 的 Management 查询、确认存在及 Settings 的 GetStatus 成功路径，接收为假也能读取配置。

**外层表示。** 下表编号为十六进制。两列的字段都按所列顺序，均先写 `"v":1`，其余以逗号分隔。固定紧凑 UTF-8 JSON 对象，无 BOM、前后空白或尾随字节。下文 ASCII 枚举均为大小写精确的 JSON 字符串。只允许指明的分支及字段，重复、乱序、未知值拒绝。数字均无符号十进制，零仅作单独数字。flow 为 Widget 在本次 Settings 从 1 递增且不回绕的非零 u64 十进制字符串，单连接内用于匹配一轮数据传输，不作提交号。bytes、offset、next 为 JSON 整数，计内层紧凑文本的 UTF-8 字节。Begin 的 bytes 在 Device、Buttons 时必须为 0，Edit 时为 1 至 134217728。每个新 Begin 使用大于本连接此前已接纳最大值的 flow。其他使用 flow 的消息必须指向原轮。票据 ticket 的固定格式见第 5 节。

| 请求 → 回复 | 请求在 v 后的字段 | 成功回复在 v 后的字段及取值 |
| --- | --- | --- |
| 0110 ConfigBegin → 0111 ConfigBegun | flow, kind, bytes。kind 为 Device、Buttons 或 Edit | flow, state 为 Open。只说明建立传输。 |
| 0112 ConfigRead → 0113 ConfigPart | flow, offset。只读 Device 或 Buttons | flow, state 为 Pending 时到此为止。为 Part 时再写 bytes, offset, text。bytes 为总长，首片固定。 |
| 0114 ConfigReadEnd → 0115 ConfigReadDone | flow。仅在成功解析最后一片后发 | flow, state 为 Granted 或 Viewed。前者有可用基准，后者只读。 |
| 0116 ConfigWrite → 0117 ConfigWritten | flow, offset, text。只传 Edit | flow, state 为 More 或 Parsing，再写 next。末片恰抵总长才用 Parsing。 |
| 0118 ConfigCheck → 0119 ConfigChecked | flow。只在 Edit 末片后发 | flow, state 为 Pending 或 Prepared。后者只说明完整解析，可尝试受理。 |
| 011A ConfigApply → 011B ConfigApplied | flow, repeatOf。首次为 null。重复时为原首次 ticket | flow, state 为 Queued，再写 ticket。只说明 010 已接纳，绝不表示已保存。 |
| 011C ConfigResult → 011D ConfigOutcome | ticket | ticket, state 为 Pending 时到此为止。为 Final 时再写第 5 节的结果字段。 |
| 011E ConfigAbort → 011F ConfigAborted | flow。仅未 Apply 的活跃传输 | flow, state 为 Aborted。作废未提交的本轮，不能撤回业务。 |

任一回复的拒绝分支只含 v、所回显的 flow 或 ticket、`state="Denied"`、reason。reason 为 `Unavailable, Busy, Capacity, QueueCapacity, CacheCapacity, NotReady, Closing, Invalid, Expired, Stale, NoTransfer, NoTicket, InvalidEdit, ProtectedField` 之一。即时拒绝与第 5 节已排队的结果分开，Result 的 Denied 不证明提交失败。原始号、位置和取值逐一核对，合法否定回复同样受 006 关联校验。仅 ConfigApplied 的 Queued 分支须在编解码时额外核对新票据 id 等于本次 v2 回复头的 requestId。已知请求上下文不一致则停止本轮、标未确认并关闭 Settings。已核实业务否定按第 5、6 节处理。

**上限和解析。** 含 text 的 ConfigWrite、ConfigPart 和 ConfigOutcome 各限 1008 字节，其他新增类型各限 384 字节，写前按该型最大帧预留。text 只表示规定方向的某一段内层 JSON 文本。单片解除外层转义后 1–400 字节。外层只允许把双引号、反斜杠各转为两字节形式，其余完整 UTF-8 标量直接传递，拒绝裸 U+0000 至 U+001F、非最短序列、代理码点和越界。片首可能是内层字符串中的 U+FEFF，不得按文件头跳过。外层转义后正文中的片段最长 800 字节，最大 flow 20 位、offset 和 bytes 各 9 位，连字段名和标点仍小于 1008。外层的其他文本不得转义。对全部分支用最大合法取值构帧并验证预算。旧解析器的 ASCII 范围不扩大。

在现有 Message、MessageType、MessageRule、消息访问器和编解码分派逐一登记，新增类型以定长值或封闭变体持有，不引入可能抛出的动态正文拷贝。票据、Final 和受限问题的固定线类型、枚举及语法由 A 按第 5 节一次实现，B 只负责与业务值双向转换。只在 Settings 请求白名单增加上述请求，沿用原柄答复检查，拒绝错配答复、错端、过期及非本次请求。发送前校验结构和范围，解码保持原验证顺序。新子版本、未知类型或坏帧按 006 原拒绝路径，不能落到 Status 或业务解析。旧 v2 对端不认识新请求时可能拒绝、断开或无应答。Widget 只在匹配 ConfigBegun 后继续，失败显示为调用不可用，不协商其他版本、不直读磁盘。旧 Widget 连接新 Service 仍只走原查询。

## 3. A · 身份、业务号与失效 · AC-02、AC-07、AC-10

1. **连接事实。** 在握手最后一次身份复核通过至发布本端 Ready 的同一次状态转换中，为 Settings 两端各建立不可复用的 `SettingsPeer`。由 `ChannelSession::settingsPeer(generation)` 只向本端当前所有者返回不可变共享视图，限当前活动 Settings。含本地打开代、已核实的连接号、双方角色、可失效的本地门。其他通道、未就绪、错误代及已关闭均取空。构造失败不发布就绪。旧视图不持有 Session、线程、管道或进程句柄。与 Receiver 的 InputLease 无关。
2. **一次领取。** 只在本端 Service 的 ConfigApply 回调内，以 `ChannelSession::claimSettingsApply(RequestHandle)` 向 006 取不可自行构造的 `ApplyEvidence`。在会话锁下核对当前就绪、同代、同向、非内部入站句柄、当前正在交付的序号、入站类型及未领取、未答复、未失效和严格早于原到期点。复用交付前的身份复核及入站槽的 wireId、原 traceId。成功置已领取并返回原柄、非零 wireId、Widget 发起、同一 peer 和可选的已验证诊断引用。回调入口前标当前交付，回调退出、到期及关闭清除。失败不给证据，不改变原槽期限。领取不消费原答复权，不放宽旧 wireId 抑制。无需从诊断队列查找，traceId 全零仍交付业务号，绝不读 RequestHandle.serial 代替 wireId。
3. **受理点。** 角色调度器只在当前回调内用一次证据，已解析且已计费的大对象早于此就绪。证据带 006 同一单调时钟和原入站期限，进入 010 短锁后在下述门内复核，达到期限不得接纳。入队后本次本地业务号和句柄标识随 010 结算，不延长、复用或再次答复原 IPC 槽。007 解析、写盘、通知、等待及原柄 reply 均在锁外。传输层对同一请求号或更小号仍零次交付。显式重复使用另一条新 ConfigApply，第 5 节用服务器记录映射原业务号。
4. **失效与发布。** 006 在主动关闭、身份或传输失败进入 `closingLocked`、工作线程异常终止等所有离开 Ready 的路径中，先在 peer 专用短锁内一次置为永久失效，再排空。关闭前未 Ready 不给有效视图。010 在自己的状态锁内再取同一 peer 短锁，按顺序核对读取确认、接纳、选择裁决、`tryFinishNoChange`、`tryBeginPublish` 的适用状态，并在锁内完成对应一次状态转换。006 只按会话锁 → peer，010 只按配置锁 → peer。持有 peer 时不再取其他锁、不分配、不做 I/O、通知或调用外部回调。双方不互取对方主锁。失效先于发布则禁止发布，已获发布权则按 010 完成提交或恢复。不能只在 onClosed 里作废。
5. **排空。** 009 每轮分派前后检测 peer 失效位，关闭唤醒走原调度，首次发现即停收新意图、撤下快照资格、通知 010 detach 并唤醒选择等待者。即便角色回调迟到也不能越过上一步的门。业务完成、未消费的重复及原传输完成各归原对象。持有旧视图时仍须通过 006 真实资源检查。连接失效本身不能结束有效 ReceiverControl。

## 4. B · 内层有界值协议 · AC-03 至 AC-05

### 编解码边界

两端共同使用 `SettingsView`、`EditBatch`、`CommitResult` 和对应具名编解码函数。内层只允许下表列出的紧凑 JSON。按顺序逐字段读取，不借用通用字典、宽松整型转换、文件解析树或浮点序列化。键、枚举使用表列 ASCII，布尔为 true、false。可空字段仍必须出现并以 null 表示缺失，明确列为可选的 ActionData 成员按原有存在性略去。字符串按 UTF-8 标量保留，不归一化，不移除内嵌 NUL 或 U+FEFF。引号及反斜杠加反斜杠，退格、制表、换行、换页和回车用 JSON 对应单字母转义，其余 U+0000–001F 用小写十六进制的六字节转义，其他标量只用未转义 UTF-8。拒绝其他转义、重复名、额外值、非法 UTF-8、错型及尾随内容。字段另有限制时同时检查 007 范围。所有业务文本只用于展示或编辑，不作为协议命令、任意路径、凭据、日志或执行输入。

| 值 | 必填字段顺序和约束 |
| --- | --- |
| 版本和主体 | `revision` 非空时为对象 `generation,counter`。generation 为 010 服务代次按字节序写 32 个小写十六进制字符，非全零。counter 为非零 u64 十进制字符串。profile 恒为 `chromecast-remote`。active 和 expectedActive 为 null 或 64 个小写十六进制字符的完整 007 实体键，不使用名称、容器或地址。 |
| 视图根 | `v,kind,mode,state,profile,active,revision,issues` 后接对应用途字段，v 为 1，kind 为 Device 或 Buttons。mode 为 Full、Preview 或 None。state 为 Starting、Recovering、Ready、Saving、ReadOnly、Closing。issues 为至多 5 个第 5 节的受限问题，按三槽首错、事务首错、恢复或清理错的来源顺序，不附原文。 |
| Device | `available,desktop`。Full 与 Preview 的 available 为 0–128 项唯一可用键的有序数组，非空 active 必须在其中。Preview 无法核实选择时沿用 007 的空数组和 null 活动键，不推断真实登记为空。每一项是已登记记录，不包含扫描结果。desktop 在 Full 时必有，预览未提供时写 null。对象依次为 `launchBridgeOnAppStart,diagnosticTraceEnabled,closeBehavior,brandIconMode,openMexiaAutoConnect`，每项为 `value,source`，source 为 Default 或 Stored。第 1、2、5 项布尔，第 3 项 HideToTray 或 Quit，第 4 项整数 0 或 1。 |
| Buttons | `entity,template,library` 可各为 null。Full 时有且仅有活动实体才给 entity，独立 template 和 library 必有。library 为 `applied,profiles`，applied 为 automatic 或实际存在的规范 UUID。profiles 按原序最多 100 行，每行 `id,name,scope,process,hotkey,mapping`。scope 为 global 或 app。按 007 已验证的规范 UUID、名称、进程和热键表示，分别保留 64、128、64 字符限额。只传本层格。Preview 的行一律标记预览，禁止继承。 |
| 映射和格 | 映射为格数组。按 [14 键顺序](../../apps/windows/motedeck-cpp/src/buttons/ordinary_buttons.cpp)，每键按 single_click、double_click、long_press 排列，最多 42 格。全缺失格唯一表示是省略，接收端只补两项均 Absent/Missing 的空格，不查默认或继承。每格 `button,gesture,actionSource,actionState,action,legacyOnly,noteSource,noteState,note`。乱序、重复、多余空格记录或缺失 Full 必需的默认单击拒绝。 |
| 动作及备注状态 | 来源为 Absent、Default、Stored。动作 Absent 仅配 Missing，Default 仅配实体或模板的单击 Ordinary、Disabled，Stored 可配 Ordinary、Disabled、VoiceReserved、Invalid。仅 Ordinary 有 action。legacyOnly 只允许已投影的旧组合，其他为假。备注 Absent/Missing 或 Stored/Text、Stored/Invalid，仅 Text 有字符串。VoiceReserved 强制 action 和 note 均为 null、备注 Absent/Missing。各层锁定本层，应用缺项继承到语音占位时仍可独立编辑空的应用格，沿用 007。 |
| 编辑根 | `v,kind,profile,expectedActive,revision,operations`，v 为 1，kind 为 Edit。revision 必有。operations 是有序数组，选择或移除独占一批，否则允许空批至 8489 项，即 5 + 101 × 14 × 3 × 2。不可混批、排序、去重、从显示值重算或默认补项。 |
| 操作 | `op` 为 Select 时后接 `key,profile`，Remove 后接 key。SetDesktop 后接 `field,value`，与桌面字段同名同型。SetAction、ClearAction、SetNote、ClearNote 后接 `owner,button,gesture`，owner 为 current 或已有行的规范 UUID。SetAction 再接 `action,injectMode`，SetNote 再接 note 字符串。清除无附加字段。应用备注最多 256 字符。目标存在性、权限、重复目标、锁定和完整批次有效性由 007 prepare 最终检验。 |

**动作。** action 为对象，必有 kind，按 [007 第 4、6 节](../007-config-compatibility/plan.md) 的 ActionData 值依次有可选 `keys,uri,injectMode,device,op,label,target,closeMode,steps,focusMode,focusSignature,focusKeys,focusPoint`。keys、focusKeys 为有序字符串数组。steps 为 1–20 个合法子动作，无递归复合。focusPoint 为两个 0–1 的 JSON 数字，用原十进制词法，不加引号。其余为字符串。用 007 同版非语音种类和步骤白名单，滚轮仅旧视图可读，open_remote_mic 仅为旧“打开设置”值。禁止所有语音种类、mic、未知成员和透传扩展。普通格的 Disabled 用状态表示，新操作显式禁用用 kind 为 disabled 的值。读取保留合法步骤后端，编辑顶层动作内部不准有 injectMode，SetAction 外层 injectMode 为 null 表示未编辑，其他只允许 sendinput、winuhid、interception。保留旧读取与新写入不同限制。通信层核对固定结构、字段类型、普通种类、深度、计数、文本和数字词法，007 独占历史解释、语义合法性、兼容性及保护决策。不能通过向 Widget 链接配置引擎来补校验。

**状态。** Ready 只允许 Full，有版本。Saving 只传 010 当下已发布的完整值和版本，不能凭此写入。ReadOnly 只可给 010 确认的 Full、007 过滤过的 Preview 或 None。Full 可显示确定版本，不能写。Preview 无版本、无模板、无默认、无继承、无语音占位、损坏值或 legacyOnly，保留可用的逐项预览。None 时 active、revision、所有用途字段均为 null。Starting、Recovering、Closing 仅 None。无可确认投影、事务不明时禁止向上次成功值或默认配置回退。传输失败与合法 None 分列。后续若增加视图状态或编辑种类先修订各方契约。

### 缓冲和切片

每端每活动连接只保留一个传输。文本总长 1 至 128 MiB，给 007 最大 64 MiB 实体绑定加 2 MiB 应用库、必要结构和转义留空间。此为新通信限额，不改变文件或 010 容量，不能保证所有可读历史数据都可传输。超限只报告 Capacity，保留原配置及编辑，不截取或拆成多次写。先计数后一次分配，或按实际到达使用有界块。分配前核对上限、加减、乘法、容器容量与剩余字节，不按首包声明直接预留整个接收区。单份传输文本的自持容量含块管理最多 129 MiB，解码后值另按 010 计费方法最多 192 MiB，全部嵌套数组和字符串计入。深度上限 16，根为 1。无更小专有限额的可变数组在分配前按剩余文本、元素最短合法字节数和剩余值容量取最小上限，字符串受剩余总量及专用长度共同限制。失败释放所有临时值。旧视图与新值只转移共享不可变引用，角色线程不深拷贝或析构大型内容。010 在途和缓存各自另按原限额核算，不能把文本计费冒充类型化计费。

按 UTF-8 最长不超过 400 字节的完整标量前缀依次切片，末片除外每片至少 397 字节。连续 offset 从 0 起，先查 offset 等于累计数，再查片长不大于剩余量。验证首片总长、后续一致及非末片最大切分条件，必要时在下一片首标量到达时核对。允许内层转义横跨切点。恰到总长才解析一次并检查终点。一个方向最多一片等待答复，上一片肯定后才发下一片。低层消息转为本轮固定片后即归还 CapacityReceipt，禁止积攒整轮邮箱凭据。仅 B 内部解析器接触文本，两端业务接口只收发具名类型，禁止通用消息转发、任意 JSON 或字节提交接口。

## 5. C · Service 端的所有权与裁决 · AC-02 至 AC-08、AC-10

### 连接与读取

1. `ServiceSettings` 由 009 的 Service 角色所有者在已有调度线程调用。只有已明确启用配置且 010 可用才在 Settings 就绪后按原 peer、代次、连接号执行 `SettingsPort::attach`。只接受已核验的 Widget 连接。旧连接未排空时不接纳新连接。未开启时不分配传输缓冲或启动线程，已有端点收到扩展只回 Unavailable。角色调度器按消息类型分别调用原 GetStatus 处理或本适配器，禁止由配置可用性推导 receiving。
2. 新增 010 内部 `inspect(purpose)` 与 `finishRead(readRef)`。前者在 010 发布锁内只取当前不可变 SettingsSnapshot 引用和本地读取标识，含连接对象、发布对象、状态序次、BaseTag、用途、版本及原实体，不授予写入。状态、投影或基准每次变动均换不可复用的状态标识，包括回到相同值的情形。后者在同锁及 peer 门内核对全部事实一致才成功，只有 Ready 时执行与原 `query` 相同的一次 ReadGrant 登记并返回 Granted。其他合法状态返回 Viewed。失效、变化或重载均作废该轮并回 Stale。原本地 query 继续在同一临界区完成两步。不得先调原 query 再等待网络确认。
3. ConfigBegin 的 Device 或 Buttons 传输先 inspect，保留原只读引用，交专用编解码线程，立即以原柄回复 Open。ConfigRead 按 offset 取该对象已完成编码的下一片，编码未完成仅可在 offset 为零时回 Pending。全部交付前不调用 finishRead。最后一片发出后只接受本轮 ConfigReadEnd 或 Abort。读端只在完整解析成功后才发送 ReadEnd，Service 执行 finishRead 后释放本轮。不把 Ready 许可、BaseTag 或本地引用原文发给对端。即使最后回复丢失，Widget 也只认实际匹配的 Granted，关闭本连接后旧许可作废。
4. 一次只允许一轮文本传输，其他 Begin 回 Busy，不替换已有轮。错误 flow 回 NoTransfer，不动当前轮。当前轮错偏移、错误阶段、超量、过期、取消、解析失败均废弃本轮，按 Invalid、Capacity、Expired、Aborted、InvalidEdit 或 ProtectedField 回复。串入的旧完成不能归还新槽。取消中的工作仍占槽，至后台确认释放才开放。传输中的 `ConfigResult` 和原 GetStatus 有各自位置，不能串改 flow。只要没有已开始的文本传输，事务结算期间也能读取 Saving 快照。

### 上传、业务号与重复

1. Edit 的 Begin 只开一个收件槽。Write 每次验证相位、偏移及剩余量，在角色线程只搬固定片，工作线程按顺序放入有界块。为下一片保留空间后才回 More，末片入队后可回 Parsing。每轮只准一个待处理片，不能及时确认就按原帧期限拒绝或关闭，禁止阻塞角色线程。Check 从固定状态取 Pending 或 Prepared。完整解析、计费和构造不可变 `ChangeSet` 及基准后才发布 Prepared。Begin、Write、Check 均无变更权。Submitted 的数据由 010 所有，Abort、重复 Apply 同一 flow 或再传片不能另起事务。
2. 每个 ConfigApply 用第 3 节证据，与唯一 Prepared 一次匹配并消费。先准备一个固定交付槽和首次索引所需空间，满时 Busy。票据为数组 `[generation,attachment,id]`。generation 是 010 本次服务代次，attachment 是 Service 本次启动内每次成功 attach 递增且不回绕的非零 u64 十进制字符串，id 是本次 **ConfigApply** 的已验证 wireId，格式同 attachment。generation 不是请求自报的旧基准。无有效服务代次时只读，不能接纳。票据只供本连接定位交付，一个票据不能授权。不能按文本 id 查全局索引。
3. 首次 repeatOf 为 null，传入 010 的 requestId 取上述 wireId。原柄、连接和可选诊断关联均取自本次证据。重复的 repeatOf 只允许完整命中本连接已 Queued 的首次票据，包含仍在途的首次。使用该服务端索引保存的原业务号、当前新证据和当前独立入站句柄，把本次重新传完的不可变批次交同一个 010.submit，禁止直接按索引返回首次结果。未知、未受理、其他代、其他连接或指向重复的票据一律 NoTicket，不调用 010。重复不是恢复断线结果的办法。
4. 010 仍先查业务号再按入队时已存在的 ReadGrant、BaseTag、实体、版本和状态判断。禁止附带新查询追认。已受理的同文包括所有字段、存在性、数字原文、步骤及操作顺序，Replay 保留首次业务结果。合法但不同的批次返回 Conflict/IdConflict，不能覆盖首次。非法结构停在解析阶段。首次按 007、010 权限判定。Select、Remove 只携带目标，真实停收、待办编辑及当前候选事实必须由 010 本地所有者另核，仍受其 5 秒选择授权时限。未接 T04f、T05c 时正式所有者不签发，隔离工厂只供应固定事件或事实。
5. 010 即拒 Busy、QueueCapacity、CacheCapacity、NotReady、Closing 或 Invalid 时原样分列，退还本次临时槽，零个业务完成，不登记首次票据。最多 256 个已受理首次票据索引，与 010 缓存同寿命。第 256 项仍可受理，满时新号按 010 CacheCapacity，不能因没有索引空位先给 Busy 或拒绝已知重复。使用预分配索引，与 010 的冻结结果一致。010 的在途、缓存分别维持 192 MiB，各自计费，已有号即使 Saving、ReadOnly 或新号冻结仍按其规定处理。
6. 只有 010.submit 返回 Queued 才锁定索引及本次交付槽并立即回 ConfigApplied/Queued 和本次新票据。先保留完成位置，后调用 010，之后只做无抛状态转换。重复交付也有独立新票据，首次索引不变。010 原上限 8 个在途句柄，适配器另有 8 个固定小型交付槽，从受理前保留到取走结果或断开排空，含已完成但未取的结果。索引只存票据和业务号，不再次持有批次或快照。空位耗尽时阻止新的受理，已有票据仍可查询。接纳后 IPC 回复提交失败不能改写业务结果或再次提交，关闭 Settings，按失效与发布先后结算。

### 查询结算

- 010 仍在配置线程串行处理。回到原角色调度器的 `onFinished` 逐一匹配 peer、代次、原本地柄和业务号，消费 010 的完成槽一次，将小型终态存入对应票据位置。ConfigResult 只读这一交付，进行中立即回 Pending。就绪后第一次查询先一次领取结果，再回 Final。旧票据再查给 NoTicket，不能再发 First。查询原柄不等于 Apply 的原柄。明确的同连接重复请求按上节重新传递并取得独立 Replay 或 Conflict，不再获得确认资格。无人取的票据不驱逐其他交付，上限内保留至连接关闭。
- Final 字段依次为 `delivery,outcome,availability,revision,issues,current`。delivery 为 First、Replay、Conflict。outcome 为 Committed、NoChange、Rejected、Cancelled、RolledBack、Unknown。availability 为第 4 节 state 集合，表示**当时**可用性。revision 为 010 已核实结果版本或 null，Unknown 必为 null。Committed、NoChange 必有已确认版本。Conflict 固定 Rejected、无版本、Admission/IdConflict。清理失败保留已确定结果并带 Cleanup 与 ReadOnly。Rejected、Cancelled、RolledBack、Unknown 均不得确认为已保存。current 仅在取结果时原连接、首次确定成功、未封锁、当前仍 Ready 且发布版本等于结果版本时可真。不得用其替代 Widget 的本地编辑核对。
- issues 每项为紧凑数组 `[phase,file,reason,systemCode,issueStage,issueReason]`。phase 按 010 第 1 节 13 个英文阶段，file 为 Settings、Bindings、Profiles 或 null，systemCode 为实际 u32 或 null。内层 007 问题的最后两项使用 [documents.h](../007-config-compatibility/plan.md) 中 Stage、Reason 的同名字符串，无则二者均 null，有则 file 取该槽或 null。reason 限 Busy、Capacity、Access、Identity、Stale、Format、Invalid、Io、Cancelled、Timeout、Unconfirmed、QueryRequired、IdConflict、ReadOnly、SelectionDenied。按 010 原因分类映射，查询缺失、同号异文、只读和选择不获许可保留专名。不可分类只用 Unconfirmed，不透传系统文本。固定字段对照须在联动复审列全，新增值不得静默降为成功。
- 上传未提交与已接纳事务严格区分。传输空闲 15 秒到期，首个 Open 起算，只有确认新片推进或从编码、解析转成就绪才刷新，Pending 和无关查询不延长。实际编码、解析从开始各限 30 秒，期间使用该工作期限，保留位置至后台停止。双方本地单调时钟在受理及定时唤醒时复核，等于截止先到期。工作按块检查取消。Widget 对 Pending 用一次性定时器在 100 毫秒后发新号查询，不重发原帧，每类只留一个在途查询。ConfigApply 已获 Queued 后只查结果，自收到票据起最多 30 秒，超时或无确定答复即未知、停发并断开。以上是新增本地保护初值，不改变单帧 006 截止、010 的发布权限或清理责任。不得用 30 秒杀线程、放弃已发布事务或推断回滚。

## 6. D · Widget 接口和运行时 · AC-03 至 AC-11

**流程。** `WidgetSettings::read(purpose, ownerEpoch)`、`submit(immutableBatch, localEdit)`、`cancelReadOrUpload()`、`detach()` 和具名 `onReadFinished`、`onSubmitFinished`。只在 009 角色队列受理，GUI 以固定意图槽提交。每种意图最多一个，普通 Widget 同时只推进一个配置操作，忙时立即 Busy，无完成承诺。状态查询继续使用原独立意图。已接纳操作保留一次完成槽，已提交后取消只能停止继续编辑并等结果。无权限、过期、无法构造请求及编码超限明确失败。测试使用同一客户实现的独立对端控制器额外构造显式重复请求，不在 UI 增加“重发”按钮。

1. 从 009 已确认的本轮 Management、Settings 端点开始。新建本地递增不回绕轮次，捕获 ownerEpoch、两端代次和 Settings peer。读按 Begin → Read 至完整解码 → ReadEnd，最终匹配 Granted 才发布可编辑 Full。Viewed 仅给只读结果。与别页并用时须同档案、原实体、版本及兼容状态，不同时使旧值不可写并重新取所需页。None、Preview、拒绝或过期不得用旧数据冒充本轮。无活跃实体仍可按 007 的限制改桌面或首次选择。
2. 提交前在本地冻结本轮、原实体、基准、草稿编号、编辑序号和本次涉及的用途，不传页面、草稿或当前编辑事实。按 Begin/Edit → Write 至末片 → Check 至 Prepared → Apply 一次 → Result 至 Final。每步保存本次 006 句柄、所期消息和关联。仅匹配原柄、轮次和连接的 Replied 才推进，不从发出、Prepared 或 Queued 推断成功。原始提交不会因定时器、窗口关闭意图、下一个编辑、重新打开而自动重试。
3. Apply 以前失败或 Apply 明确 NotSent 为本次未提交。Apply 立即 Denied 为未受理。Apply 已交系统写但无匹配答复、Result 途中任何失联、NoTicket、超时、异常终态或错配均报告未确认。Result 请求自身 NotSent 不能反推 Apply 未发。已经取得的确定业务结果与后续快照刷新失败分别保留。已确定的提交伴随只读时明确区分，不能提示按原版本重新应用。对结果未知先停写、使旧关联失效、保留本地编辑。按原所有者的重连决策重新确认 Service、读取当前版本、实体及对应格，提供比对结果。即使值相等也不补报旧请求成功、不自动合并或重发。
4. 本地保存关联时按 010 的 EditReceipt 判据将原本地 Apply 柄、首次票据、原编辑事实与 First 结果绑定，领取一次。对仍可确认的成功，按原用途重读，核对结果版本和当前选择。普通写应为原实体，选择或移除按明确目标核对新实体。多用途批次分别重读，要求版本一致。角色和 GUI 最终消费前各核对原代次、窗口生命周期、草稿编号、原实体、原基准和最新编辑序号。须全部相符、当前仍为 Ready、current 为真且未消费才给一次 `mayConfirm`。没有本地编辑时只给业务结果。010 的 Service 内部判定不信任 Widget 自报编辑，本次不下发删除指令。T04f 真正清稿前还须在同一所有者再次核对。回读失败、Replay、Conflict 或编辑已变时即使已确认提交也保稿，不要求重复保存。
5. 接纳后任一失效路径在角色层一次结算，再消费剩余底层完成，不二次回调。接收者销毁后仅结算本地槽，禁止持有窗口指针。Management 代次失效撤下可用前提，按原规则清除状态并使本次配置对话失效，单独关 Settings 只清其相关状态。不得由此自行拉起或关闭 Service、操作现有接收或触发自动连接。

**后台和退出。** 两端各用一个仅在启用时建立的编解码工作线程和一组固定任务、完成、取消、回收位置。调用方按拥有者指针及本轮号比对，旧任务完成前不重新借位。线程只做内存处理，使用类型化只读引用。Service 文件操作继续仅在 010 配置线程，协议线程不调用存储。向 GUI 只投递有版本的不可变结果，过期及最后一个大引用交后台回收。停止位、取消位、退出唤醒独立于普通槽。先锁定停止、禁新任务、撤下当前编辑确认，停止或取消未提交传输。010 与 006 在各自原边界结算，角色持续处理完成、失效、清理及必要的其他通道。编解码线程撤销未开始任务并交还所有引用，管理线程每次最多等 5 秒，超时报告仍等待，保留所有者直至同一轮线程、通知、唤醒、文件租约、连接和作业彻底回收。最后按 009 停调度、解绑日志、销毁 Qt。通信、配置和编解码三方不能互等对方的线程退出。异常进入同一路径，禁止从回调阻塞等待 GUI、磁盘、队列或 join。

## 7. 诊断、构建和验证 · AC-10 至 AC-12

1. 006 对每次短请求沿用原校验和因果次序。009 仅把合法非零关联及本端 span 映为 [005](../005-process-logging/plan.md) 的五字段 RequestRef。正常有号按两端四条记录核对，缺失、重连同号冲突、轮转或限流导致证据不全时仅报未确认。全零按原样回显，各端各一次无号诊断、无关联组，不影响业务。010 只有首次 `config.commit` 可使用本次 Apply 的真实完整关联，不能拿 Write、Result 或重复请求补号。协议拒绝和无号不构造引用。详细开关仍仅由已确认配置驱动本地 Service。
2. 不增加日志类型或正文。使用已有队列、限流、轮转和故障保留，不为片段补记或落盘。日志、异常、调试、测试和导出均禁止任何原始头、独立请求号、peer、flow、票据、连接、代次、版本、实体、文件、备注、路径、动作、凭据、音频、识别文本或其编码及摘要。唯一允许的协议关联为 005 已验证的完整组。测试用受限枚举和计数断言，禁止对象打印和失败展开。按 [009 第 6 节](../009-process-integration/plan.md) 观察 stdout、stderr、调试尝试、Qt 保护与 ZIP 解包，保留阳性探针和 EOF。无降级尝试单列，不能据此声称实际调试器已收到。
3. C++17、VS 2022 v143 x64、Qt 5.13.2、CMake 3.24.2、GoogleTest v1.14.0。A 增量列源到 `src/ipc/CMakeLists.txt` 与已有 core 测试目标，保持 `motedeck_ipc` 无 Qt、配置或角色依赖。B 在 `src/CMakeLists.txt` 用 004 辅助函数新增 `motedeck_settings_protocol` STATIC，只依赖 core、IPC 公共类型、必要的普通键 ID 和 007 纯值头。不得链接 motedeck_config、Unicode 表、文件实现或 Widgets。C 新增 `motedeck_service_settings` STATIC，仅由 Service 入口及隔离版本装配，私有链接协议、009 和 010。D 新增 `motedeck_widget_settings` STATIC，仅由 Widget 入口及隔离版本装配，私有链接协议及 009 必需类型。按需使用现有 Qt Core，原公共 process 库不反向依赖任何角色实现。保护观察工厂保留 Idle。正式程序不提供参数、任意根、测试端点或替身开关。
4. 在 `tests/CMakeLists.txt` 中 A 复用 `motedeck_core_tests` 安全入口与 `core.SettingsWire`。B 起新增 `motedeck_settings_tests`，使用独立受限 GoogleTest 入口、`GTest::gtest`、输出 `tests/$<CONFIG>/`、PRE_TEST、发现 30 秒、单例 60 秒、前缀 `settings.`。按 006 的安全输出要求实现，不链接其含独立进程对照的专用 main。C、D 在同一目标按需追加。D 真实进程加入 009 的 `motedeck_process_tests`，前缀 `process.Settings`。沿用 009 正常测试映像、启动描述及继承清单、受限作业、临时日志与只读启动材料。若启动链必须经 Watchdog 传递 010 的合成目录句柄，仅允许验证并转交不可写的继承副本，随后立即关闭。只有 Service 可据此取得测试根和写权。发现不打开连接或文件。真实进程用例各 40 秒加 10 秒回收，分例运行，禁止靠扩大预算掩盖失败。
5. 复用有界 C++ 编解码，避免通用 JSON 对重复键、数字精度、无效编码和体积的影响。沿用系统线程、时钟、现有 Qt 与 006 管道，零新增第三方运行库、Qt 模块或授权材料。静态代码有增量，A 还影响公共 Message 的对象大小。各次测字节、导入和链接归属，检查最大队列、栈使用、临时内存及接入后四程序 Release 变化。按[任务清单](tasks.md)逐项执行单元、替身、真实管道和隔离进程验证，实机、真实 UI 与整包留对应上层验收。
