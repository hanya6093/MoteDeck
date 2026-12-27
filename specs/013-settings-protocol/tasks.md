# 013 · Settings 配置通信任务与验收记录

依据[需求](spec.md)、[方案](plan.md)和 [002 第一阶段](../002-client-architecture/tasks.md)。以下 T、AC 均属本目录。第 1 版仅交付设计，尚未联动修改其他规格、编写实现或执行测试。验收栏保留实际结果位置。

## 起草依据和审查顺序

起草基准为 `feature/client-architecture` 的 `00570d5`。以下是读取时的文件摘要，按 spec、plan、tasks 顺序列出 SHA-256 前 12 位。链接指整合后的目录。实施前必须核对实际整合版本和独立验收记录，不能把未合入的独立工作树、审查消息或旧版清单当作当前运行结果。

| 版本 | 对照范围 |
| --- | --- |
| [002](../002-client-architecture/tasks.md) · 368C9A6DE065 / E6959DC69CDA / 4B88A3F8C202 | 第一阶段、T04c 至 T04f、设置与草稿、T11 及分阶段 AC。 |
| [005](../005-process-logging/tasks.md) · C7A48F76832D / DD0102DEF077 / 5711B345A2A6 | T08 已有库级独立验收，核对单条受限引用、配对和禁入字段。 |
| [006](../006-local-ipc/tasks.md) · 4B35748D88E7 / E097226E5FF6 / 5DDE7D5F553D | 主树 v2，含实际 `channel_session.h`、分派和测试。T07f 测量与 T07 最终结论以提供方独立验收为准。 |
| [007](../007-config-compatibility/tasks.md) · 0A809F9FAC7C / AAC2821E98DC / 8E4BE5BF46C5 | `.build/work-007/specs/007-config-compatibility/` 与该树公开头文件。核对 SnapshotView、Preview、MappingView、ActionData 和 ChangeSet 的真实形态。 |
| [008](../008-ui-resources/tasks.md) · 08E3985841AF / 896FF04EA586 / 36CF8C001AD4 | `.build/work-008a/specs/008-ui-resources/`。只核对资源、主题与业务配置边界，无运行依赖。 |
| [009](../009-process-integration/tasks.md) · 59BE57A82E91 / 778AE68A2485 / D8F566EA308C | 双向身份、查询顺序、角色队列、诊断桥和隔离入口。 |
| [010](../010-config-transactions/tasks.md) · 48DF2D048A2A / 6EB5B3F1ACAD / 7DD5CCF47FBE | 本轮协调记录为第二版独立方案复审通过。第 5、6 节及清单 D 明确留出真实协议，T11 对本地替身的验收另核。 |

交接前复核主树已到 `d3df302`。新增 `6f491aa` 和 `d3df302` 后，002、006 的 spec 与 plan 摘要未变，tasks 分别为 `1C28C629656E`、`9A5C969146E4`。[006 T07f4 和最终 T07](../006-local-ipc/tasks.md#t07f4-与最终-t07-独立验收) 已记录独立 PASS，适用原 v2。主树待整合的 007 spec、plan 摘要与上表一致。013 的新增消息与两端实现尚未验收。

每个独立范围按 [002 岗位顺序](../002-client-architecture/plan.md) 指派五位不同代理。主代理仅调度管理。原设计和独立方案审查为两位不同的 `gpt-6.3-astra xhigh`。实施、全新独立代码审查、再次独立的验证分别由三位不同的 `gpt-6.2-sol xhigh` 承接。均用默认速度，不开 1.5 倍速。验证者不参与该项设计、实施或审查。各项当前方案 PASS 才实施，当前代码 PASS 后才独立验证。结论限 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`。修订从最早受影响阶段开始，先补对应三份文档、最小反例及复核方法。新增独立功能、模块、修复或构建变更按各自规格另审。文档与实现分开提交，各功能分开验收和提交，不借共享文件覆盖其他工作。

## 第一阶段任务

每项均给出直接前置、AC、修改范围、交付、核验方法和完成条件。下文 P、M、A1–D6 是具体核验步骤。源和测试路径相对 `apps/windows/motedeck-cpp/`。本轮起草不代办 T01 的其他文件。

- [ ] T01 · AC-01 至 AC-12 · 前置为本目录三份初稿和上表已审契约。由主代理协调原责任方按方案第 1 节在 002、005、006、009、010 的受影响范围各自同步需求、方案、清单。交付可定位的增量和审查清单。按 P1–P4 确认每个提供方和调用方仅新增本次约定、旧范围可独立验收，才提请联动复审。此任务不以对应实现或本项通过为前置。
- [ ] T02 · AC-01 至 AC-12 · 依赖 T01。独立 Astra 在本页按 A–D 分别登记方案审查，逐条复核 P、M、A1–D6 和第 2 至 7 节。交付每项版本、AC 覆盖、接口一致性、拒绝分支及结论。只允许已同步且当版 PASS 的范围进入实施前核对。起草意见不代替联动结论。

### A · 传输与入站凭据

- [ ] T03 · AC-01、AC-02、AC-05、AC-07、AC-10 至 AC-12 · 依赖 T02 对 A 的 PASS、[006 T07](../006-local-ipc/tasks.md) 第一阶段独立验收通过。按 P1、方案第 2、3、7 节在 `src/ipc/`、`tests/ipc/` 和两处相应 CMake 源清单实现 16 种类型、闭合编解码、SettingsPeer、claim 和失效。交付用例及修改清单。M、A1–A4 自查达标，无配置实现依赖才交审。
- [ ] T04 · AC-01、AC-02、AC-05、AC-07、AC-10 至 AC-12 · 依赖 T03。全新 Sol 仅在本页登记 A 代码审查。按 M、A1–A4 对照真实调用路径、堆栈、容量、旧消息、锁序及早到答复，跟踪所有离开 Ready 路径。交付逐项结论及版本，当前代码 PASS 才启动 T05。
- [ ] T05 · AC-01、AC-02、AC-05、AC-07、AC-10 至 AC-12 · 依赖 T04 的 PASS。另一位 Sol 在新目录执行 M、A1–A4 及同版 006 真实管道回归。在本页分列线格式、凭据和回收证据。原组和扩展两配置全部通过才验收 A。

### B · 裁剪值与分片

- [ ] T06 · AC-03 至 AC-05、AC-11、AC-12 · 依赖 T02 对 B 的 PASS、T05 通过和 [007 T08](../007-config-compatibility/tasks.md) 第一阶段独立验收通过。按 P2、方案第 4、7 节在 `src/app/settings_protocol/`、`tests/settings/`、`src` 和 `tests` 的 CMake 清单交付 DTO、严格编解码、计费、传输缓冲及测试目标。M、B1–B5 自查双向一致且无文件依赖才交审。
- [ ] T07 · AC-03 至 AC-05、AC-11、AC-12 · 依赖 T06。全新 Sol 仅在本页登记 B 代码审查。按 M、B1–B5 比对公开头、旧数据及新输入差异、语音保护、数字词法、切片和溢出路径，交付受审版本、缺口及结论。当前代码 PASS 才启动 T08。
- [ ] T08 · AC-03 至 AC-05、AC-11、AC-12 · 依赖 T07 的 PASS。另一位 Sol 执行 M、A、B，逐项在本页记录独立样本、最大计费、截断和隐私证据。A 回归和 B 两配置全部通过才验收 B。

### C · Service 配置受理

- [ ] T09 · AC-02 至 AC-08、AC-10 至 AC-12 · 依赖 T02 对 C 的 PASS、T08 通过、[009 T11](../009-process-integration/tasks.md) 和 [010 T11](../010-config-transactions/tasks.md) 原范围第一阶段独立验收通过。按 P3、P4 和方案第 3、5 至 7 节在 `src/app/service_settings/`、`src/app/service_config/`、Service 角色装配、`tests/settings/`、相应目标清单交付读取确认、入站适配、票据、失效及受控对端。按 M、C1–C6 自查真实 010 文件所有权、提交与清理边界。无 Widget 前置且受控使用实际 006 回调才交审。
- [ ] T10 · AC-02 至 AC-08、AC-10 至 AC-12 · 依赖 T09。全新 Sol 仅在本页登记 C 代码审查。按 M、C1–C6 逐一跟踪权限冻结、队列和缓存、入站号、重复、授权、事务和关闭的先后。确认正式工厂 Idle、无背景接收副作用。交付受审版本及结论，当前代码 PASS 才启动 T11。
- [ ] T11 · AC-02 至 AC-08、AC-10 至 AC-12 · 依赖 T10 的 PASS。另一位 Sol 以新目录和独立合成副本执行 M、A–C，核对文件与内部受限计数，分开记录真实事务、模拟对端和未接线项。原范围回归、C 全部要求通过才验收 C。

### D · Widget 与双端联调

- [ ] T12 · AC-01 至 AC-12 · 依赖 T02 对 D 的 PASS、T11 通过。按 P3、P4 和方案第 5 至 7 节在 `src/app/widget_settings/`、双方角色装配、`tests/settings/`、`tests/process/` 及对应目标清单交付客户接口、确认资格、模拟编辑事实、同入口真实管道与隔离重开。按 M、D1–D6 自查。既有查询、原工厂和测试隔离不退化才交审。无需 T04c–T04f、T05 或 T11 总联调。
- [ ] T13 · AC-01 至 AC-12 · 依赖 T12。全新 Sol 仅在本页登记 D 代码审查。按 M、A1–D6 核对双端真实消息、作用域、回读确认、断线后不重发、测试工厂可达性、日志和关闭清单。交付逐项证据及受审版本，整体当版 PASS 才启动 T14。
- [ ] T14 · AC-01 至 AC-12 · 依赖 T13 的 PASS。另一位 Sol 在独立目录执行 M、A–D，按本页 AC 表逐项记录两配置实际结果、证据种类、缺口与结论。所有当前阶段必需检查通过方可验收 D 和本项第一阶段。只将对应能力交给 002 T04 首次实际读写，保留其他专项与后续阶段未验状态。

## P · 联动设计与实施前复核

1. **P1**　核对 006 的 `MessageRule`、`Message`、`channel_state.h`、`channel_session.cpp`、`channel_worker.cpp`、`channel_messages.cpp`、`codec.cpp`。列明线类型未冲突、旧号过滤、领取时点、失效路径、单向诊断和独立资源测量接口。方案审查核对设计，实施前再核交付文件及 T07 结果。
2. **P2**　按 007 的 `documents.h`、`entity_key.h`、`snapshot.h`、`mapping_view.h`、`changes.h` 对照字段、空值、预览、合法种类和上限。确认只能用公开值，Widget 不链接配置解析和写入。核对 [008](../008-ui-resources/plan.md) 的外观与业务隔离。
3. **P3**　逐列对齐 010 的状态、Issue、Problem、Outcome、ReadGrant、投影、EditReceipt、计费、选择裁决和排空。对每个原失败原因给出线上受限值，缺项或额外状态须补规范后复审。确认原本地 query 和 010 独立替身仍可用。任何接口偏差须先交回双方规格。
4. **P4**　核对 005 的 RequestRef、事件允许表和受限导出，009 的两种身份来源、EntryHost、角色消息分派、一次唤醒、两类状态查询、默认 Idle、同一入口对象、授权测试目录、继承清单及观察工厂。真实映像和工厂尚未就绪不进入 C、D，不以此阻塞 A、B 的原范围。

## M · 每项双配置构建与检查

1. 验证前后分别核对当前分支、基准、受审文件列表和每个文件的 SHA-256。未跟踪源、头、构建清单和测试也须列入。记录 MSVC、SDK、Qt、CMake、GoogleTest 来源与版本。按 [004 验证 A](../004-build-skeleton/tasks.md) 在根目录执行 PowerShell 准备及配置，用 `settings-a-`、`settings-b-`、`settings-c-` 或 `settings-d-` 替换 `t01-`，每次全新 GUID 目录。保留 Qt 插件、x64、v143、测试和固定归档检查。随后同一会话执行下列命令。A 的过滤器只匹配 core 扩展。B、C、D 分别还必须发现当期组。

```powershell
$filter = '^(core[.]SettingsWire[.]|settings[.]|process[.]Settings)'
foreach ($mode in 'Debug', 'Release') {
    cmake --build $build --config $mode --parallel --verbose
    if ($LASTEXITCODE -ne 0) { throw "$mode build failed" }
    ctest --test-dir $build -C $mode -N -R $filter
    if ($LASTEXITCODE -ne 0) { throw "$mode discovery failed" }
    ctest --test-dir $build -C $mode -R $filter --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode settings tests failed" }
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode regression failed" }
}
git diff --check
if ($LASTEXITCODE -ne 0) { throw 'diff check failed' }
git status --short --branch
git branch -vv
```

2. 每次核对实际发现名、运行数、失败、跳过、超时和退出码，保留上游旧组。下表名为拟定 GoogleTest 的套件与用例，按实际一对多拆例列出映射。缺预期、漏发现、超时、缺阳性对照或只跑了先前组均不能通过。使用显式事件、可控时钟和独立期望，不用睡眠或生产编码器生成唯一判据。仅布尔、计数和受限阶段输出。另做本项测试入口的受控故意失败检查，要求正确返回失败、保留定位、零原文，不能混进正常 CTest。
3. 核对编译和链接行、目标工程、`dumpbin /linkermember:2 <lib>`、`dumpbin /dependents <exe>` 与 `bin/Release` 四程序及 `symbols/Release` 匹配 PDB。按同工具链、配置、语言的前一已验版本，分别列出四 EXE、增量库、运行文件字节与增减原因。对比上轮及本轮 Message 大小、最坏在途占用和缓存上限。查工厂、角色依赖、旧源码及测试、许可、英文标识和具名回调。无可比基线须注明待补，完整包与干净机另验。
4. B–D 测试输入局限合成内存及本轮隔离目录。C、D 的真实三槽写入只由受控 Service 所有者执行。复用 010 工厂验证路径、权限及根，禁用真实用户目录、设备、外部动作和语音。前后逐槽对比存在性、原字节、未改项归属和版本。不得在清单中保存原始数据、目录路径、请求明细或配置摘要。只清理自身已核实的临时资料。

## A · 传输验收

| 用例 | 操作和判定 |
| --- | --- |
| A1 · SettingsWire.FixedVectors | 按表手写 8 对最大、最小和否定帧，独立核对偏移、头长、UTF-8、转义、回显、各型上限和总长。对照原 GetStatus、Status 和其余 006 标准向量逐字节不变。分别错方向、错身份、错通道、未就绪、错 v2、错子版本、错票据 id、额外或重名字段、未知类型和超长，检查无误投递或写入。 |
| A2 · SettingsWire.ClaimOnce | 用 006 测试源令原柄序号与 wireId 不等，交错 GetStatus、Apply 和对应答复。用真实回调检查前后、其他角色、旧柄、同号原帧、已答、重复领取均失败。时钟到期前一 tick、恰到、后一 tick 仅前者可受理。零 trace 时同样能取真实号且无关联组。原柄仍只可答一次。 |
| A3 · SettingsWire.PeerLifetime | 持有 peer 不释放，分别在 Ready 待分派、在途、回调后主动关闭或由替身报告失效。压住 onClosed 先核对已失效。重开取得新对象，旧视图仍无效。按 006 的原始基线、独立随机源对照、两轮采样和所有权规则回归真实五通道退出，保留旧视图与场景销毁后两种读数。 |
| A4 · SettingsWire.LimitsAndTrace | 缩小测试额度并分别用生产上限核对请求槽、按型预留、归还和过期。验证连续序号、同号抑制、非零及全零回显、错误回显不结算、合法否定仍关联。早到答复仍先请求后回复，正式端点及控制专留不变。用仅认识原 v2 的对端替身拒绝 Begin，不出现 Apply。 |

## B · 值和边界验收

| 用例 | 操作和判定 |
| --- | --- |
| B1 · SettingsValues.Views | 以独立内层文本和手工对象双向验 Device、Buttons。覆盖 128 个登记键、100 行、同名不同实体、五字段两种来源、无选择模板、实体 14 × 3 格和应用缺项。指定单击默认禁用、实存禁用、缺失、非法、legacyOnly、语音占位和独立备注。只读预览不带模板、继承、语音、无效数据。混入多余实体、重复行、错顺序、mic、预览版本或原始配置时整份拒绝。 |
| B2 · SettingsValues.Edits | 分别构造空批、首次选择、切换、移除、五桌面字段、SetAction、ClearAction、SetNote、ClearNote 及跨行操作。逐字段比较省略与空值、后端未改与显式更换、补充字符、精确坐标及步骤顺序。检查 20 与 21 步、嵌套步骤、语音别名、非法后端、重复键、缺原实体及多余字段。8489 和 8490 用同一生产计数入口核界，业务重复目标另由 C 判。 |
| B3 · SettingsValues.FragmentBoundaries | 独立制作 397–401 字节切点，跨片出现四字节标量、转义、反斜杠、引号、U+FEFF 及转义控制符。检查文本完整和外层预算。截断、非法 UTF-8、代理项、非最长切分、错总长、空片、跳片、重复、尾随均无半成品。两种方向均覆盖。 |
| B4 · SettingsValues.Budgets | 生产计数器逐项输入文本 128 MiB、缓冲 129 MiB、值 192 MiB 的前、等、后边界及加乘溢出。构造实际多块跨界样本，首包声称最大而只收到一片时分配仍受控。复核极深数组、长度造假、超量词元和容量拒绝后引用归零。计数边界与第二阶段全尺寸传输分别记。 |
| B5 · SettingsValues.Results | 对照固定预期核对每种业务结果和可用性，含已提交伴随 Cleanup、Unknown 无版本、Conflict 以及两项独立问题。非法组合、超五项、未知错误枚举或夹带原文均拒绝。用各字段最大合法值验证实际载荷上界。 |

## C · Service 独立验收

受控客户端用 006 的隔离传输和实际 ChannelSession 发帧，服务端走真实回调、010 和隔离三槽。仅选择授权、时钟、可暂停阶段及事实用替身。不得人工构造已领取凭据或仿写去重器。

| 用例 | 操作和判定 |
| --- | --- |
| C1 · SettingsService.ReadGrant | 未查询先提交，冻结入队后才完成一次 Ready 查询，首次仍 QueryRequired。再从 Begin 至末片但不确认，取消后新号仍无授权。读中换基准或状态去而复返，ReadEnd 拒绝。完整 Granted 后新号成功。Saving 在发布前读旧值、发布后读新值，非 Ready 均无新写权。只读预览与事务不明分开。 |
| C2 · SettingsService.Upload | 先发相同 flow、另一轮 Begin、其他 flow 的片、当前轮错序、终止后续传、未解析先 Apply、解析失败及超量。核实没有写入或授权，其他合法轮不被串改。假时钟覆盖 15 秒和 30 秒的前、等、后，Pending 不刷新。成功上传长文本和混合批次，复核三槽只改指定项。含未知行、重复操作、锁定或越权项时整批零写。 |
| C3 · SettingsService.Duplicate | 固定首笔在途，以独立新 Apply 交同文、异文，再在完成未取和已取后重复。分别改变操作顺序、备注、后端存在性或坐标词法。仅一次 prepare、授权、发布和推进。重复回复 Replay 或 Conflict，重复自身不可作首次索引。无 trace 再做一次。旧连接同数值 id、未知票据均 NoTicket。 |
| C4 · SettingsService.Capacity | 暂停领取占满 8 槽，第 9 笔 Busy，已受理仍能查。消费后复用，无错误释放。用 256 笔可接纳的首次拒绝填满缓存，满前、满时、满后核对首次接纳、新号冻结和旧号可取。按 010 受控计费入口区分队列容量与缓存容量，核实即拒不占首次号，已排队结果不被覆盖。 |
| C5 · SettingsService.SelectionAndDisconnect | 从空选择到 A、B、A，模拟授权与拒绝、移除非活动项、旧版本及同名错实体。检查目标、原选择、停收不自启、无许可不写。分别在发布权前及已取得后作废 peer，延后关闭回调。前者无正式替换，后者结算并由重开验证一致结果。已接纳重复仍结算原槽。 |
| C6 · SettingsService.Completion | 以可控状态让事务跨 5 秒，Apply 及时回 Queued，每次 Result 在自身预算内返回 Pending 或唯一 Final，再取 NoTicket。覆盖 NoChange、拒绝、取消、已回滚、只读、确认提交伴随清理故障、未确认的受限结果。测试停调度、关闭及失效后只结算旧槽。角色仍可响应 GetStatus，配置线程与通信关闭分别排空。 |

## D · Widget 及真实管道验收

D1、D2 为客户替身测试。D3–D6 使用 009 的正常隔离入口，父程序按约定先启动 Watchdog、由其启动 Service，核实 ServiceHealth 再启动离屏 Widget。选择、状态和编辑取固定合成事实，绝不通过测试结果块输送配置正文或模拟应答。只有专用用例可在测试依赖工厂注入时钟、编号源、事件门和受限观察器。每例在预算内按 Widget → Service → Watchdog 次序关闭，确认作业无残留、端点和锁可再取得。接收未启动无需 Receiver，原五通道仍走 009 全量回归。

| 用例 | 操作和判定 |
| --- | --- |
| D1 · WidgetSettings.Receipt | 对同次 First 确认 Committed 与 NoChange，重读版本正确且原编辑未变仅交一次资格。单独改变原实体、基准、草稿、序号、窗口、票据、接收者、当前状态或重读版本均保稿。跨用途不同版本不得合并。Replay、冲突、失败和旧界面队列迟到均无资格。无编辑上下文仅给业务结果。 |
| D2 · WidgetSettings.Uncertain | 区分 Apply 前失败、Apply 的 NotSent、已系统写后丢答、排队后查询 NotSent、超时、旧回复和重复完成。核对每轮一结算、无自动新提交、未知重取不补认、超时不关后台服务。暂停编解码，GUI 与原状态查询可推进。撤销半轮和关闭后完成不进入新接收者。 |
| D3 · SettingsProcess.RoundTrip | 核实 Management → GetStatus → Device → Buttons 顺序。读取长中文、不同应用、保留旧语音及未知项的合成数据。明确一批改设备字段、实体备注和已有行普通动作，回读两页，再选择另一合成实体并重开。Service 退出后父进程独立核三槽与未编辑项，Widget、Watchdog 无配置写入。无 Service、Idle 和无切换许可分别负验。 |
| D4 · SettingsProcess.RealReplay | 通过测试所有者在同一端点执行两次独立上传，第二次引用已接纳的首次票据。用事件固定在途同文、完成后异文，观察实际新请求号、业务唯一提交和 Replay、Conflict。再让 006 测试源仅在生成 trace 时不可用，真实管道仍能判重及保存，日志无伪关联。 |
| D5 · SettingsProcess.LostConfirmation | 首次已发布且结果未交付时由受控所有者关闭本轮 Settings，Widget 只得未确认。排空后重建真实连接，先查询当前选择、版本和对应格，不重发，旧票据拒绝。分别复测原 Service 重连与新 Service 重开，以独立文件验证只有一次变更。用事件门控制时序，不杀生产进程或伪造写入证据。 |
| D6 · SettingsProcess.PrivacyAndDrain | 正常和无号两轮分别观察短请求的两端收发、配对及限流记录，单列证据不全。首次 commit 仅可带对应 Apply 的完整组。将合成备注、路径、设备、凭据、动作、音频、识别文本放入适用的配置或拒绝样本。先验证探针能命中，再检查日志、备份、故障、标准流、调试尝试、测试输出及受控 ZIP 解包零泄漏。对照空日志接收器不改变结果。会话关闭时保留旧视图，复核角色、工作线程、通知和各自持有的句柄已回收。 |

## 阶段交接及逐项验收记录

第二阶段由 002 T13、T14、T17、T18 在本项第一阶段通过后分别细化全容量持续传输、过载限流、乱序断开、替换中断、长时竞态与回归，先审专项方案再实施。真实 T04c 启动与托盘、T04d/e 界面、T04f 隐藏和退出、T05 切换、T11 端到端及 001 T08 发布未在此验收。未执行的设备及桌面联调保持待实测。

| 范围 | 方案及版本 | 实施和独立代码审查 | 独立验证 |
| --- | --- | --- | --- |
| A | 第 1 版，待联动复审 | 待 T03、T04 | 待 T05 |
| B | 第 1 版，待联动复审 | 待 T06、T07 | 待 T08 |
| C | 第 1 版，待联动复审 | 待 T09、T10 | 待 T11 |
| D | 第 1 版，待联动复审 | 待 T12、T13 | 待 T14 |

每轮追加日期、代理与岗位、受审版本、完整文件与摘要清单、结论、问题、修订或解除阻塞条件、实际命令和退出码。逐 AC 分列两种构建的用例和实际结果，失败说明原因和复验，不删除早期证据。文件摘要在追加记录前固定。

| AC | 任务与证据索引 | Debug | Release | 缺口 |
| --- | --- | --- | --- | --- |
| AC-01 | T03–T05、T12–T14，A1、A4、D3 | 待验 | 待验 | 未实施 |
| AC-02 | T03–T05、T09–T14，A2、A3、C3、C5、D4 | 待验 | 待验 | 未实施 |
| AC-03 | T06–T14，B1、C1、D3 | 待验 | 待验 | 未实施 |
| AC-04 | T06–T14，B2、C2、D3 | 待验 | 待验 | 未实施 |
| AC-05 | T03–T14，A1、A4、B3、B4、C2、D2、D3 | 待验 | 待验 | 未实施 |
| AC-06 | T09–T14，C1、C5、D3、D5 | 待验 | 待验 | 未实施 |
| AC-07 | T03–T05、T09–T14，A2、C3、C4、D4 | 待验 | 待验 | 未实施 |
| AC-08 | T09–T14，C6、D1、D2、D5 | 待验 | 待验 | 未实施 |
| AC-09 | T12–T14，D1、D2、D5 | 待验 | 待验 | 未实施 |
| AC-10 | T03–T05、T09–T14，A3、C5、C6、D3–D6 | 待验 | 待验 | 未实施 |
| AC-11 | T03–T14，M、A4、B5、C3、D4、D6 | 待验 | 待验 | 未实施 |
| AC-12 | T03–T14，M 全部 | 待验 | 待验 | 未实施 |
