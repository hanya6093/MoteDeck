# 012 · 设备发现任务与验收记录

对应[需求](spec.md)、[实施方案](plan.md)和 [002 T05a](../002-client-architecture/tasks.md)。以下 T、AC 为 012 局部编号。第 1 版方案初审要求修改。第 2 版已修订，待独立复审。没有实施、测试或实机查询。

## 版本与准入

本轮起点 `feature/client-architecture`，HEAD `00570d50a8fcac3d2e4b5eef072a47ad39030772`。以下读取版本为 `spec.md`、`plan.md` 的 SHA-256 前 12 位。独立工作树仅作对照，链接为整合位置，未交付部分不从中引用头文件构建。

| 提供方 | 起草时的依据 |
| --- | --- |
| [001](../001-client-conventions/spec.md)、[002](../002-client-architecture/plan.md)、[003](../003-native-input-validation/tasks.md) | 001 `B78B4C6FF770 / E6D60DB6BE80`，002 `368C9A6DE065 / E6959DC69CDA`，003 `C99BB19D86EB / 8001B479EE42`。另核对 002 普通按键方案、任务和旧客户端。003 AC-01 只作探针对照。 |
| [004](../004-build-skeleton/tasks.md)、[005](../005-process-logging/tasks.md) | `6870B2383E6F / F8E02EF42CF3`、`C7A48F76832D / DD0102DEF077`。目标增量及受限诊断的边界。 |
| [006](../006-local-ipc/plan.md) | `.build/work-006/specs/006-local-ipc/` 的 `20D99D60FB12 / FFC73ACFDDBF`。对照主工作区相同的绑定身份边界。012 不增加消息或依赖 IPC 实现。 |
| [007](../007-config-compatibility/tasks.md) | `.build/work-007/specs/007-config-compatibility/` 的 `0A809F9FAC7C / AAC2821E98DC` 和同树公开头。T08 独立隔离预验不替代主仓交付。本项直接依赖 T03a，主工作区同名旧稿不能放行。 |
| [010](../010-config-transactions/plan.md) | `48DF2D048A2A / 6EB5B3F1ACAD`。只核对 Select、Remove 的交接和超时职责。T03b、T04、T05b/c 的真实接线不作为 012 的实施前置。 |

按 [002 的独立审查顺序](../002-client-architecture/plan.md)，主代理只调度。A、B、C 分别记录五个不同岗位。原设计与独立方案审查分别由两位不同的 `gpt-6.3-astra xhigh` 承担。实施、全新独立代码审查、审查通过后由第三位独立验证，分别由三位不同的 `gpt-6.2-sol xhigh` 承担。均用默认速度，禁用 1.5 倍速。禁止自批，验证者未参与同项设计、实施或审查。每项只以当前版本的方案 `PASS` 放行实施、代码 `PASS` 放行独立验证。其他结论仅 `CHANGES_REQUIRED`、`BLOCKED`。

每个独立范围各自审查、验证、提交。三份文档的提交与实现提交分开，实施随附对应测试、必要目标登记和验收记录。其他独立功能、模块、修复及构建变更均先依次更新对应的 spec、plan、tasks，再重新审查。修复先补最小反例和预期，复验反例和原正常路径。改公共接口时先同步双方文档。版本变化从最早受影响步骤复审，不借用旧结论。

## 第一阶段任务

每项按编号、AC、直接前置、范围和交付、验证方法及完成条件列出。路径相对 `apps/windows/motedeck-cpp/`。M 为共用检查，A、B、C 为合成矩阵，H 为单列实机。共同 AC 在对应范围各自核实，不要求前一范围提前实现后续代码。

- [ ] T01 · AC-01 至 AC-11 · 前置为 012 三份文件和上表提供方契约齐备。独立 Astra 分 A、B、C 在本页列版本、问题和审查结论。第 2 版须复核文末 R1–R5 和相应正反例。对照旧版、分期、身份规则、资源寿命、任务及预期实际可执行性，逐项复核 H 与 M 的隔离。每项独立结论可先于 T02。
- [ ] T02 · AC-01 至 AC-11 · 前置为相应 T01 方案通过及 [002 T03a](../002-client-architecture/tasks.md) 在主工作区实际交付。仅在本页核对主仓 007 T08 通过记录、代码版本和全量回归，目标 `motedeck_config`、`entity_key.h`、`parseEntityKey`、`entityKeyFromContainer`、`Issue` 容量和无效值、B2 向量与选择冲突规则。记录 M 的基准。签名或语义有差异先同步复审，全部匹配后才允许改代码。

### A · 设备候选

- [ ] T03 · AC-01 至 AC-04、AC-06、AC-09、AC-10 · 依赖 A 的 T01 和 T02。仅在 `src/device/discovery/`、`tests/device/discovery/` 和两处 CMake 清单交付配对表、已选复核、请求槽、可注入时钟及工作线程、合成源和测试。按 M、A1–A7 对照新旧语义和失效路径。交付可单独构建的 A 待审版本和文件清单。
- [ ] T04 · AC 同 T03 · 依赖 T03。全新 Sol 只在本页记录 A 的代码、测试、目标和依赖审查。按 M、A1–A7 复核完整实体键、未配对及冲突处理、当前轮次、取消后迟到和线程所有权。A 当前版本 `PASS` 方可验证。
- [ ] T05 · AC 同 T03 · 依赖 T04 的 `PASS`。另一位 Sol 按 M、A1–A7 独立运行并逐 AC 记录版本、命令、样本数、结果和偏差。两配置通过、未查询硬件且无隐私差异，才验收 A。

### B · Windows 配对源

- [ ] T06 · AC-01 至 AC-06、AC-09 至 AC-11 · 依赖 B 的 T01、T02、T05。仅在 `src/platform/windows/device/paired/`、`tests/device/paired/`、`tests/device/manual/` 和两处 CMake 清单交付 WinRT 工厂、SDK 替身、配对复核、只读手工入口。按 M、B1–B5、H0–H1 静态核对调用和隔离，不在自动测试触发设备。交付独立 B 待审版本。
- [ ] T07 · AC 同 T06 · 依赖 T06。全新 Sol 在本页记录 B 代码和变更清单审查。按 M、B1–B5 和 H0–H1 跟踪实际工厂和替身共用的验证路径、配对限定、及时撤销、MTA 生命周期及探针授权，B 当前版本 `PASS` 方可验证。
- [ ] T08a · AC 同 T06 的离线部分 · 依赖 T07 的 `PASS`。另一位 Sol 按 M、B1–B5 做双配置离线验证和 H0 构建。记录本轮源、生成配置、B 的独立目录、B 宿主与加载依赖的文件清单及摘要，封存完整的可复现实机检查版本。离线通过且能独立重取 B 版本才可勾选，仅放行 C 的离线开发。
- [ ] T08b · AC-09、AC-11 · 依赖 T08a。由 T08a 验证者核对 B 的受审版本及摘要，在 B 隔离目录按 H0–H1 实测。两轮首台必需条件均满足、无副作用才验收 B。不得用 C 版宿主、C 的观测或未复审的文件代签。B 快照丢失时按受审源和同配置重建并重新核验 T08a。任何实际改动重走受影响的 T06–T08a。

### C · 当前实体的 HID 归属

- [ ] T09 · AC-06 至 AC-11 · 依赖 C 的 T01、T02、T05 及 T08a。仅在 `src/platform/windows/device/hid/`、`tests/device/hid/`、原手工宿主和两处 CMake 清单交付枚举、属性与状态核验、本地接口集合、合成测试和宿主复核模式。按 M、C1–C7、H0–H2 核对用同一请求重查配对及节点，无打开输入操作。交付 C 待审版本。B 实机记录未完成时保留该阻塞，不能代签。
- [ ] T10 · AC 同 T09 · 依赖 T09。全新 Sol 在本页记录 C 独立代码审查。按 M、C1–C7、H0–H2 复核路径不透明、所有权、错误传播、节点三元组与集合边界、宿主无业务副作用和构建隔离。C 当前版本 `PASS` 方可验证。
- [ ] T11 · AC 同 T09 · 依赖 T10 的 `PASS`。另一位 Sol 按 M、C1–C7 及 A、B 回归进行双配置离线验证，按 H0、H2 重查首台样机，逐 AC 记录实际证据。宿主本轮后查不能复用 B 的旧结果。两类必需项都通过才验收 C。
- [ ] T12 · AC-01 至 AC-11 · 依赖 T05、T08a、T08b、T11。汇总本页已独立核实的版本、逐条 AC 和 H 各机型记录，向 002 T05a 交付对照。缺少首台实测或任何必需项不勾选。T05b 的输入源与描述、T05c 的切换和重连、T11 联调、第二阶段补测保持各自状态。

## M · 每项共用的构建及隔离检查

M1. 保留原改动，先列 `git status --short --branch`、`git branch -vv` 和受审文件摘要。使用与已交付 007 相同的本机 Qt 前缀和固定归档。下例在根目录执行，范围参数依次为 A、B、C。选择全新、未被共享的目录。若本机没有提供 `MOTEDECK_GTEST_ARCHIVE`，沿用 004 的固定来源和摘要校验。

```powershell
$scope = 'A'
$build = ".build/verify-012-$scope"
if (Test-Path -LiteralPath $build) { throw 'Choose a fresh verification directory' }
if (-not $env:QT5_ROOT) { throw 'Provide the MSVC x64 Qt 5.13.2 prefix' }
$env:Path = (Join-Path $env:QT5_ROOT 'bin') + ';' + $env:Path
$options = @('-S', '.', '-B', $build, '-G', 'Visual Studio 17 2022', '-A', 'x64',
    "-DCMAKE_PREFIX_PATH=$env:QT5_ROOT", '-DBUILD_TESTING=ON')
if ($env:MOTEDECK_GTEST_ARCHIVE) { $options += "-DMOTEDECK_GTEST_ARCHIVE=$env:MOTEDECK_GTEST_ARCHIVE" }
cmake @options
if ($LASTEXITCODE -ne 0) { throw 'Configure failed' }
$groups = @('discovery')
if ($scope -in 'B','C') { $groups += 'paired' }
if ($scope -eq 'C') { $groups += 'inventory' }
foreach ($mode in 'Debug','Release') {
    cmake --build $build --config $mode --parallel
    if ($LASTEXITCODE -ne 0) { throw "$mode build failed" }
    ctest --test-dir $build -C $mode -N
    if ($LASTEXITCODE -ne 0) { throw "$mode discovery failed" }
    foreach ($group in $groups) {
        ctest --test-dir $build -C $mode -R "^$group\." --output-on-failure --no-tests=error
        if ($LASTEXITCODE -ne 0) { throw "$mode $group failed" }
    }
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode regression failed" }
}
```

M2. 登记每组实际测试名和参数组数，核对原组无缺失，单独新组与全量均无漏项、跳过、超时或失败。核查每个替身调用历史，实际 SDK 工厂创建和业务目录访问均为零。比较受审配置的实际目标图、链接命令、`dumpbin /dependents` 和 Release 交付文件名及字节数。对照该范围接入前同工具链基准，单列新增库、测试及手工目标大小、增量与原因。手工程序不在默认输出和发现列表。B、C 在另一干净目录追加 `-DBUILD_TESTING=OFF` 配置，确认无测试和手工目标，构建无 GoogleTest、无 SDK 外依赖。不得为本项关闭原组或更改共享选项。

M3. 各范围交付本组 `OutputPrivacy.SyntheticFailure`。先验正常样例和第 6 节可观察的失败字段。另启动自身同名单测子进程，严格限定为本组测试程序，使用独立的临时目录及只传给该子进程的环境标志防止递归。禁用失败即中断和交互崩溃框。不要收集其他进程或桌面的输出。

1. 子进程依次走真实验证分支。A 以同一非零端点跨容器制造 IdentityConflict，B 在读最后一个属性时抛有标记的模拟 SDK 错误，C 以节点跨容器制造 IdentityConflict。调用同一生产判定代码后，先断言确实到达相应失败和清理状态，再用正常检查用的安全布尔断言故意要求成功，附固定场景标记。原输入包含合成地址、端点、短标签、实体键、路径及错误正文。禁止直接比较会展开这些原值的对象。
2. 父进程用各自独立的管道并发排空 stdout 和 stderr，指定临时 `--gtest_output=xml:...`。只对自身创建的合成测试子进程使用 `DEBUG_ONLY_THIS_PROCESS`，创建线程用 [WaitForDebugEventEx](https://learn.microsoft.com/en-us/windows/win32/api/debugapi/nf-debugapi-waitfordebugeventex) 逐个接收该子进程的调试事件，按事件提供的字符串范围及编码有界核对 OutputDebugStringA/W，逐事件继续并按 API 释放文件句柄。不得系统级监听或接入用户进程。每路上限 1 MiB，截断、无法读取、事件未处理或解析失败均判验证失败。
3. 每路放置独立的非敏感阳性标记。必须读到 stdout、stderr、调试 A 和 W、XML 各自标记，stdout 和 XML 还须有指定用例唯一预期断言、相同的失败场景编号。检查子进程退出 1 且仅该断言失败，异常退出或其他失败不能通过。先用独立内存副本插入每种敏感标记验证检测器能命中，实际捕获按 UTF-8、UTF-16、大小写和 XML 转义核对真实合成标记及短标签片段零命中。只报告通道、场景和数量，不回显捕获内容。
4. 子进程在受控作业内运行，10 秒单调期限内须收到退出、读到两路 EOF 并完成回收。失败或超时只终止本用例的自建子进程，继续排空其调试事件并回收线程、句柄及临时文件，清理预算 5 秒。任一步未确认均失败。专用根除预期报告外不应有日志、设备表或配置，清理后不残留。实际角色日志与 ZIP 的合成标记复验留 T05b/c 及 002 T11。

## 离线矩阵

下列为拟用 GoogleTest 名。用 [007 B2](../007-config-compatibility/tasks.md) 人工固定的 A、B 和字节序向量作独立期待，不以被测转换生成期望值。所有样例只用合成数据。逐次检查完整行集、顺序、身份、状态、错误步骤和原因、外部调用次序及次数。不能只比较数量。旧版行为对照[选择](../../apps/windows/motedeck/tests/test_remote_selection.py)和[硬件系列及多端点](../../apps/windows/motedeck/tests/test_chromecast_recovery.py)用例。

| A 组 | 操作与预期 |
| --- | --- |
| A1 · `PairedCatalog.NamesAndEligibility` | 两种名称分别构造原样、混合大小写、29 种首尾空白。连接真、假、未知，端点 ID 为空或非空，均只给对应目标行。空白、长 s、全角、中缝双空格、控制字符、嵌入零、近似后缀、未配对、容器缺失、非法 UUID、整数 0 和 1 均无候选。错误档案为 Request/InvalidProfile，不发起扫描。分别把 Chromecast 中的 s 换为 U+017F 或 st 换为 U+FB05、U+FB06，三项均不得进入候选。 |
| A2 · `PairedCatalog.DeduplicateAndLimit` | A 同一名重复、不同端点和两个别名，B 同名，倒序后仍只出 A、B，连接矛盾为 Unknown。混入独立不支持项不显示，同容器不同 ID 的合法名加空名或错误名为 Match/ProfileConflict。同一 ID 的双别名合并名称位，不同 ID 同名不同容器仍分离。两个缺 ID 不算同端点。两个有效容器同名同 ID，或同 ID 同容器却一支持一 Blank、BLE 标志矛盾，正逆序均 Match/IdentityConflict。127 个其他容器加一目标及重复行成功，再加第 129 个不同容器为 Capacity，零部分行。全部跳过与系统错误分别为 Ready 空表和 Failed。 |
| A3 · `Choice.CurrentRoundOnly` | 首轮核对 A、B 当前成员，旧键、不在表的合法键、短前缀、大写、旧模拟键及档案别名均拒绝。相同键不允许使用另一个所有者的 Round。成功后以 A2 的跨容器同 ID 批次正逆序刷新，各次 Failed，旧 Round 与旧行都不得 Eligible。另建 007 当前档案正确、expectedActive 匹配但目标键已登记其他型号的合成快照，available 不含该键，单独 Select 调用 `prepare` 返回 Settings/Merge/ProfileMismatch，无候选，原快照不变。 |
| A4 · `Choice.RefreshAndRetry` | 首轮 A、B。第二轮开始后 A 立即不可确认，失败保留展示行，旧 Round 永久失效。第三轮仅 A，B 不可用。空表清除候选。再次加入 B 只接受新 Round。旧轮取消、被关闭及迟到完成不改变新所有者或登记。 |
| A5 · `SelectedRecords.OnlyWithinBoundEntity` | 只匹配 A。A 两端点及重复 ID 去重，B 同名不能补位。A 中经典和 BLE 共存优先 BLE，BLE 错名加空名仅保留空名，全部错名拒绝，不回退经典。无 BLE 时保留可用记录。A 仅空名可复核已选但不能新选。同端点双别名合并、两个名称位均在，计一次。A1 三种折叠名在已选路径均为 Chromecast。端点全缺、目标消失、同 ID 跨容器、同 ID 矛盾大类分别为 Match 的 Unconfirmed、NotFound、IdentityConflict、IdentityConflict。 |
| A6 · `Queries.SettleOnceAndDrain` | 对照第 3 节逐格断言四个操作和清理快照。默认期限前一拍成功，等于及后一拍均 Request/Timeout，更短期限优先。先成功后迟 poll 仍 Success，改为先 cancel 则 Retired(Success) 且不发布。先失败后 cancel 为 Retired(原错) 和 Failed。Pending 时 cancel 为 Retired(Cancelled)，同拍到期为 Retired(Timeout)。每次用 close 替换 cancel 再核对 Closing 及清空。 |
| A6 · `Queries.LateCleanup` | 阻塞替身。未消费的 Done 拒绝新工作。先结算超时，在 poll 前释放并注入清理失败，poll 只给 Timeout 一次，同时有 cleanupFailed。另在消费后再失败，先见 Draining、AlreadyConsumed 和 Busy，释放后为 Sealed，重启返回 CleanupFailed，waitClosed 两次均 ClosedUnconfirmed。成功清理对照重新可用，Idle 再取消为 NoRequest。 |
| A7 · `Queries.StartFailureAndOwnership` | 到期、启动失败、启动时分配失败直接 Request/Timeout、StartFailed、Capacity，无 poll 结果。007 目标解析分配失败为 Request/Capacity，容器转换、发布前行表分配失败为 Match/Capacity，前次行仅展示。源抛带标记的普通异常为 ReadPaired/Unexpected。实际 Worker 加闩锁确认工作在另一线程，close 前 waitClosed 为 NotClosing，关闭中和关闭后 start 均 Closed。重复 close 为 AlreadyClosing 或 AlreadyClosed，清理成功后 waitClosed 两次均 ClosedConfirmed。 |

| B 组 | 操作与预期 |
| --- | --- |
| B1 · `BleEnumeration.RequestAndGuid` | SDK 替身断言配对选择器参数为真，实际请求恰含两项 AEP 属性。构造 Data1 至 Data4 不对称 GUID 对照 007 字节序向量，另测带括号大写、32 位文本事实一致。错型、保留及缺容器跳过，38 位合法值通过，39 位及超长声明只查长度，不复制该文本。伪未配对不入表。不得发起其他设备操作。 |
| B2 · `BleEnumeration.RecordProjection` | 重复和大小写不同的 ID 分组，BLE 前缀大小写不敏感，空或嵌零 ID 不参与已选复核。布尔、缺项、异型和相反状态分别检查。A、B 混排先在 A 的 Catalog 列出，再以新脚本只复核已选实体。第二次读取次数增加，故意移除目标后不返回旧结果。同一非空 ID 在 A、B 容器各出现一次，正逆序均 Match/IdentityConflict，旧资格失效。不同 ID 及两个缺 ID 的同名容器依然分离，双别名同 ID 合并。 |
| B3 · `BleEnumeration.ErrorsAndLifetime` | MTA、选择器、创建操作、配对及最后一项属性读取分别注入拒绝。按 Apartment、EnumeratePaired、ReadPaired 核对 Access 和 HRESULT 原码。配对对象缺失为 ReadPaired/Malformed。操作自行 Canceled 为 EnumeratePaired/Interrupted。ErrorCode、GetResults 分别抛 E_FAIL 为 EnumeratePaired/System。终态已知逐项检查释放属性和集合、Close 一次、释放操作、反初始化一次。未取得操作不 Close，初始化失败不反初始化。清理成功后可重试。 |
| B3 · `BleEnumeration.UnconfirmedClose` | Status 抛 E_FAIL，EnumeratePaired/System，尝试取消一次、不 Close、不取结果，清理未确认。另测已知终态 Close 抛错，无前错为 Cleanup/CleanupFailed，有前错保持原错。均保留首清理 HRESULT、释放本地引用和 MTA，禁止复用，waitClosed 为 ClosedUnconfirmed。 |
| B4 · `BleEnumeration.TimeoutAndBounds` | Started 挂起后主动撤销或到期，分别为 Request/Cancelled、Timeout。Cancel 只一次，每 25 ms 复查，假钟推进验证不空转。迟到 Completed、Error、Canceled 均不取结果，Close 一次后可复用。Cancel 抛错后仍等待至终态才 Close，或下一次 Status 抛错则不 Close。两者均不重试取消，保留首错和清理错，最终封锁。持续 Started 时仅 Pending 清理，不报告关闭，最后由夹具放行。 |
| B4 · `BleEnumeration.StorageLimits` | 4096 行含重复、单字段 32768 码元、不同 ID 合计 4194304 码元分别在上限成功，增加一单位为 ReadPaired/Capacity，无半表。以重复容器避免触发候选数限制。 |
| B5 · `ProbeControl.Paired` | 执行下文 P 的全部适用分支，B 不支持 interfaces 模式。 |

| C 组 | 操作与预期 |
| --- | --- |
| C1 · `InterfaceJoin.SelectedContainer` | 先列同名 B 的相同 PID，再列目标 A。仅返回 A，交换顺序、接口名改为无含义标记、路径内伪装目标型号均不影响归属。无效档案或键时 BLE、HID 调用为零。B 有接口而 A 无接口报 NoInterface，A 配对消失则 HID 调用为零。 |
| C2 · `InterfaceJoin.FamilyAndRevision` | 用下方两个完整形式及混合大小写、可选后缀、同型号简写加完整形式和纯类别作对照。分别核对 9450 的 0110、011B，9451 的 0105。其他 VID、9452 单独出现时排除。目标简写独存、类别独存、无前缀、五位字段、拼接、未知前后缀、错构与有效共存为 Hardware/Unconfirmed。简写与完整型号冲突、不同修订或跨节点入选三元组矛盾为 Hardware/IdentityConflict。 |
| C3 · `InterfaceJoin.DuplicatesAndCollections` | 同一路径大小写变体、同节点合并，另一路径同节点保留，硬件与状态只查一次。相同路径不同节点为 Interface/IdentityConflict。不同路径同节点不同容器和同路径同节点不同容器均为 Container/IdentityConflict。A、B、Root 两两替换及倒序均查，其他容器不查型号。CompareStringOrdinal 返回 0 加错误 87，断言 Interface/System、Win32 原码 87、整组拒绝且不继续比较。 |
| C4 · `HidInventory.PropertyFailures` | 信息集创建或枚举中断为 EnumerateHid/System，cbSize 错误为 Interface/System，均保留注入 Win32 原码。探长后变长一次可重试，始终增长为原步骤 System 加 122。路径截断、容器错型错长、硬件列表奇数字节或无双零分别为 Interface、Container、Hardware 的 Malformed。属性不存在为原步骤 Unconfirmed 加 ERROR_NOT_FOUND。NULL 为 Container/Unconfirmed，Root 单独排除。节点未启动或有问题为 Node/Unconfirmed，配置管理器一般失败为 Node/System 加 CONFIGRET。 |
| C4 · `HidInventory.Capacity` | 枚举成功 4096 项，第 4097 次分别正常结束、成功和操作失败，期望继续核对、EnumerateHid/Capacity、EnumerateHid/System。对详情及硬件列表构造总缓冲 1048576 字节和加一，对含重复的活动项路径构造累计 4194304 码元和加一。上限内合法成功，超限分别为 Interface 或 Hardware 的 Capacity。 |
| C5 · `HidInventory.CancellationAndCleanup` | 枚举前、中、发布前撤销及共享预算到期，首错为 Request/Cancelled 或 Timeout。仅销毁失败为 Cleanup/CleanupFailed，先有读取错误保留读取步骤及原码。分别在撤销后和超时未消费时令销毁失败，核对清理快照、首次清理 Win32 码、封锁和 ClosedUnconfirmed。成功创建和销毁尝试一一对应，未创建不销毁。正常关闭全部记账归零。 |
| C6 · `HidInventory.FreshObservation` | 先有有效选择，后取新配对快照和接口快照，分别改变连接状态、容器、节点或修订。核对每次读取和顺序、当前结果、同一查询只消费一次，汇总无 ID 和路径。只有同一次请求的有效事实参与关联。不得调用打开、注册、解码或动作接口。 |
| C7 · `ProbeControl.Interfaces` | 执行 P 的全部适用分支，并在 C 版本重跑 paired 控制回归。不能替代 B 的 H1。 |

C2 对照的合成硬件 ID 为 `HID\VID_18D1&PID_9450&REV_0110&MI_00&Col01` 与 `BTHLEDEVICE\{00001812-0000-1000-8000-00805f9b34fb}_DEV_VID&0118D1_PID&9451_REV&0105_C00000000`。只用于属性解析，禁止从路径中寻找这些片段。C3 另按先后两轮把 A 的同名路径改给 B，第二轮应为 EnumerateHid/NoInterface，无前次遗留。

### P · 宿主控制的离线反例

B5、C7 将合成控制台、权限、目标确认、输出和源注入与宿主共用的 `runProbe`，不打开系统设备。每项独立断言配对和 HID 枚举次数、返回码、先后、调用目标与唯一消费、关闭和输出白名单。确认输入中嵌入伪身份时不得回显。真实工厂调用均为零。

| 输入与控制步骤 | 配对 / HID 次数 | 退出码及其他要求 |
| --- | --- | --- |
| 参数错误，B 使用 C 模式，非普通权限、权限未知、非交互、任一标准流重定向 | 0 / 0 | 2，不创建源 |
| 首次不同意、EOF、分类无效 | 0 / 0 | 3，不创建源 |
| 首次同意后无匹配、同名多台、第二次拒绝或 EOF | 1 / 0 | 3，未复核 |
| 第二次交互条件丢失、Round 失效、首轮查询失败 | 1 / 0 | 分别 2、4、4 |
| 已确认，目标消失、容器替换、改名为另一别名、另一台新增同名、仅 Blank、重查失败 | 2 / 0 | 4，不能以新实体替换 |
| 两轮目标一致，连接为真、假或未知 | 2 / paired 为 0，interfaces 为 1 | 0，三态不互换，H 的实机通过另判 |
| HID 失败、销毁未确认 | 2 / 1 | 分别 4、5。B 另以配对清理失败核对 5 优先于 4 |

## H · 真实硬件单独验收

**H0 · 前提和入口。** 以下构建不需要硬件。构建及封存不启动程序。仅 H1、H2 由当前范围独立验证者在允许只读验收的 Windows 交互桌面、普通权限和明确的测试设备上执行。确认旧程序、其他输入测试和接收均未参与本轮，不能擅自关闭用户程序。使用 M 的已审目录，双配置显式构建手工目标，真实测量使用 Release。若没有可用样机、无法确定所选实体或无确认条件，停止实测，注明原因，不影响离线记录。不能通过新增配对、修改系统、读取用户配置、抓包、保存原始输出或使用提权绕过。

```powershell
foreach ($mode in 'Debug','Release') {
    cmake --build $build --config $mode --target motedeck_device_probe
    if ($LASTEXITCODE -ne 0) { throw "$mode probe build failed" }
}
$probe = Join-Path $build 'tests/Release/motedeck_device_probe.exe'
```

**H1 · B。** 先查 T08a 的 B5 负面对照，明确首次同意前零查询，第二次拒绝已发生一次配对枚举。用封存的 B 版本手工执行 `& $probe --paired`，确认读取、点明固定名称分类、核对该类唯一候选并确认目标。分别记录首次表和重查均为已配对、该名称仍出现、连接为真、同一完整实体核对成功、无身份冲突及正常退出。关闭后重新运行一次，宿主不能携带前次选择。连接未知或断开时只认可当次观察，不把本轮计为首台已连接基线通过。B 不读取 PID 或修订，待 C 单独确认。

**H2 · C。** 在同一受审 C 版本运行 `& $probe --interfaces`，重新完成 H1 的显式确认。现场核实当前配对、连接、同一容器、有效活动 HID 接口至少一项、所有入选节点正常、VID/PID/REV 与当台名义记录相符。再独立执行一次，比较去重前后数量及结论，不持有上次接口。无按键读取或拦截、配对或配置变化。首台必须实得 `18D1:9450 / 0110`，其他结果单列，不推断输入可用性。多台同名无法唯一定位时记录安全退出。双实体真实选择和切换另随 T05c、T15 实测。

宿主退出码约定为 0 表示上述模式取得完整观察且清理成功，2 表示参数或权限、交互条件不符，3 表示取消或无法唯一确认，4 表示查询失败或超时，5 表示清理未确认。0 仍须逐项核对 H 的连接和型号条件。记录仅含日期、版本、系统版本、权限、模式、运行次数、[方案第 7 节](plan.md)的允许字段、退出码及结论，不保留其他设备详情、真实容器、实体键、接口或屏幕原图。

| 实机对象 | H1 配对和重查 | H2 容器、节点、型号与修订 | 范围 |
| --- | --- | --- | --- |
| Chromecast Remote · 9450 · 0110 | 待实测 | 待实测 | 首台必需，不以 003、旧结果或合成回放替代 |
| Google TV Remote 名称 | 待实测 | 待实测 | 按实际 PID 和修订单列 |
| 9451 | 待实测 | 待实测 | 每种名称与修订分别核查 |
| 9450 其他修订 | 待实测 | 待实测 | 每种修订另列，002 T18 补测 |
| 两台同名真机 | 待实测 | 待实测 | 本宿主只验歧义停止，切换及输入另验 |

## 逐项验收与独立记录

以下每行后续追加实际日期、代理、受审提交号、未提交相对文件清单及逐文件 SHA-256、环境、命令、测试名和数量、实际结果、失败原因与证据位置。不同轮次、运行模式和实机分开。仅记录测试名或已有实验不足以勾选。

| AC | 任务及验证 | 当前结果 |
| --- | --- | --- |
| AC-01 | T03–T08a · A1、B1、B2 | 待实施 |
| AC-02 | T03–T08a · A2、B2 | 待实施 |
| AC-03 | T03–T08a · A3、A4、B2、B5 | 待实施 |
| AC-04 | T03–T08a · A5、B2 | 待实施 |
| AC-05 | T06–T08a · B1–B4 | 待实施 |
| AC-06 | T03–T11 · A6、A7、B3、B4、C5、C6 | 待实施 |
| AC-07 | T09–T11 · C1–C3、C6 | 待实施 |
| AC-08 | T09–T11 · C3–C6 | 待实施 |
| AC-09 | T03–T11 · M3、A7、B3、B5、C5、C6、C7、H0 | 待实施 |
| AC-10 | T02–T11 · M1、M2、H0 | 待实施 |
| AC-11 | T06–T12 · P、H0–H2 | 待实测 |

| 范围 | 原设计 | 独立方案审查 | 实施 | 独立代码审查 | 独立验证 |
| --- | --- | --- | --- | --- | --- |
| A | 第 2 版 | 第 2 版 `PASS` | T03 离线自查，A7 受 007 容量故障阻塞 | 待提供方修复后交审 | 待审后验证 |
| B | 第 2 版 | 首轮要求修改，待复审 | 待 A | 待实施 | 离线待验证，实机待实测 |
| C | 第 2 版 | 首轮要求修改，待复审 | 待 B 离线验证 | 待实施 | 离线待验证，实机待实测 |

2026-12-27 · 原设计 `/root/t05a_design`。第 1 版交审范围为 `specs/012-device-discovery/spec.md`、`specs/012-device-discovery/plan.md`、`specs/012-device-discovery/tasks.md`。逐文件摘要随本轮交付给调度方，由独立审查人在本页追加审前版本，避免自引用。未改代码、未执行测试、未读取实机或用户数据。实施前须完成 T01、T02。

### 第 1 版独立方案审查与第 2 版处置

2026-12-27 · 独立方案审查 `/root/review_012`，HEAD `00570d50a8fcac3d2e4b5eef072a47ad39030772`。A、B、C 均为 `CHANGES_REQUIRED`。此处按审查者发回的首轮记录登记。未提交的 012 原稿逐文件 SHA-256 如下。

| 相对路径 | 首轮审前内容 |
| --- | --- |
| `specs/012-device-discovery/spec.md` | `E8C69708A5A2FD1772E668FAAFBD0A54822919D783C8CE7DA7504E96FD3DB1D5` |
| `specs/012-device-discovery/plan.md` | `7B6936009CA8C67274C07FCB720101604B2F5E1B5DFD5F33D11F446835C330CF` |
| `specs/012-device-discovery/tasks.md` | `7890982ADEBFCC665F02CA1AED0BD0AD8309A687C7EF6ACE3A1D153EC2A2C06B` |

2026-12-27 · 原设计 `/root/t05a_design` 第 2 版，范围同上，待另一位 Astra 复审。下表仅为设计处置，均未实施或验证。

| 问题 | 处置和复审依据 |
| --- | --- |
| R1 · 端点跨容器、双别名和名称比较差异、登记冲突 | AC-01 至 AC-04，方案第 2 节。发布前按非零端点检查，区分两类旧比较和 007 预检。A1–A5、B2 正反例。 |
| R2 · 结算、撤回、发布和清理错误不明确 | AC-03、AC-06、AC-09，方案第 3、6 节。状态表、清理快照、无抛发布和错误域。A6–A7、B3–B4、C4–C5。 |
| R3 · WinRT 撤销及寿命、容器长度 | AC-05、AC-06，方案第 4 节。一次取消、独立等待、终态 Close 和封锁，容器先查长度。B1、B3、B4。 |
| R4 · 路径与节点的歧义、标识判据、枚举上限 | AC-07、AC-08，方案第 5、6 节。比较错误整轮拒绝，归属双向一致，整串识别，边界与加一。C1–C6。 |
| R5 · 宿主分步授权、输出可验性及交审版本隔离 | AC-09 至 AC-11，方案第 7 节及 T08a、T08b、T09。M3、B5、C7、P、H0–H2 分离离线和实机，保留 B 受审快照。 |

### A · T01 第 2 版复审及 T02 前置核对

- T01（A）· 2026-12-27，转录调度方提供的独立方案复审记录。`/root/review_012` 在 `00570d50a8fcac3d2e4b5eef072a47ad39030772` 核对第 2 版，A 的结论为 `PASS`，R1–R5 已关闭。复审基准的 `spec.md`、`plan.md`、`tasks.md` SHA-256 前 12 位依次为 `2A36FA54C6AC / E5AAD2E879B4 / 1D0C829DD67E`。实施副本照录原稿后核对摘要一致。此为原审查结论的转录。
- T02（A）· 2026-12-27，`/root/implement_012a`。在隔离副本 `3329a94f63f72ef2808220a9fe0d7aeffa10fa14` 核对 [007 T08](../007-config-compatibility/tasks.md#t08--主工作区正式验收) 和 [002 T03a](../002-client-architecture/tasks.md)。主仓文档 `a986709`、代码 `710c92a` 已交付，Debug、Release 各配置 46/46、全量 93/93。两提交均在实施基准历史内，007 配置源树与 `710c92a` 一致。核对 `motedeck_config` 公开实体头、`EntityKeyResult`、`parseEntityKey` 和 `entityKeyFromContainer` 的签名与正常、非法输入路径。公开容量错误为 `Issue` 的 `Reason::Capacity`，非法键、容器分别为 `InvalidSelection`、`InvalidContainer`。B2 的三个固定向量与旧模拟键以 007 文档为准，旧模拟键在语法解析后由 012 单独拒绝。007 已公开 `SnapshotView.available` 和 `prepare`，活动键匹配的单独 Select 仍拒绝异档案登记并返回 Settings/Merge/ProfileMismatch。分配故障实测见下。
- M 自查工具链沿用 007 已交付配置。Qt 5.13.2 MSVC x64 安装前缀可用，GoogleTest v1.14.0 本地归档 SHA-256 匹配 `8AD598C73AD796E0D8280B082CEBD82A630D73E73CD3C70057938A6501BBA5D7`，对比基准为 `3329a94`。自查与基准分别使用独立构建目录。

### A · T03 实施自查与提供方阻塞

2026-12-27 · `/root/implement_012a` · 实施基准 `3329a94f63f72ef2808220a9fe0d7aeffa10fa14`。在 `src/device/discovery/` 交付配对候选、已选记录核对、轮次、请求槽、默认工作线程及可注入时钟，在 `tests/device/discovery/` 交付合成源和离线测试。两处 CMake 分别登记静态库及 GoogleTest 目标。源、测试、两处 CMake 及规格文件清单和 SHA-256 存放在隔离副本的 `.build/check-a/implementation-sha256.tsv`。

- A1–A6 的七项状态和匹配用例随 `discovery.` 组执行。A7 已自查期限与溢出、工作线程启动和分配失败、目标解析早期分配失败、发布前结果分配、无分配发布、源异常和实际线程关闭。A7 的 007 库内分配反例仍阻塞后续审查与独立验证。
- M3 的 `OutputPrivacy.SyntheticFailure` 两配置通过。仅运行自建的单一合成子进程，stdout、stderr、调试 ANSI、调试 UTF-16、XML 的阳性标记均捕获。标准输出与 XML 确认指定用例唯一预期失败，合成敏感标记命中为 0，子进程、输出和临时目录完成回收。XML 核对复用 Qt Core。所有设备输入均由合成源生成。
- M1–M2 用本页命令构建隔离副本 `.build/check-a`，Debug 和 Release 各发现 104 项，`discovery.` 各通过 9/9，全量各通过 104/104。用 `git archive 3329a94` 构建 `.build/baseline-a/build`，两配置基准各通过 95/95。CTest JSON 列表的差异为新增的九项且各发现一次。目标图、详细链接命令、`dumpbin /dependents`、发布对照、两配置发现与运行结果见 `.build/check-a/`。两个 Release 构建各有 Qt 启动库缺少 `qtmain.pdb` 的既有 `LNK4099`。四个入口 DLL 导入列表相同，入口与翻译文件共六份，文件数和总字节差均为 0。新增 Release 静态库和测试程序单独计量。

**A7 阻塞。** `.build/provider-007/` 的独立探针使用从 `3329a94` 导出的 `motedeck_config` 和 Qt Core，并用系统 DbgHelp 记录调用栈符号。以 007 B2 的合成 A 值调用原入口，运行结果和符号栈分别在 `result-Debug.txt`、`result-Release.txt`、`stack-Debug.txt`。注入索引从 0 起，仅计探针可拦截的分配。

| 007 入口 | Debug 最小反例 | 对照 |
| --- | --- | --- |
| `parseEntityKey` | 第 2 次分配进入 `std::terminate`，探针退出 14。调用栈经转换构造 `EntityKeyResult`、移动 `EntityKey` 和 MSVC 字符串迭代器代理分配。 | 第 0、1 次注入返回 Capacity，退出 10。无注入成功，退出 11。 |
| `entityKeyFromContainer` | 第 0 次分配进入 `std::terminate`，探针退出 14。调用栈经同一结果转换构造及字符串移动。 | 无注入成功，退出 11。 |

Release 的同一探针没有触发上述 Debug 字符串代理终止。结果直接绑定常量引用，已排除探针调用方附加的结果移动。012 自身以预置的所有权指针交接批次、候选和结果，容量失败对照通过。待 007 修复并独立验收后，用保留的探针重跑提供方反例，再补 A7 的完整集成注入，核对 Request/Capacity、Match/Capacity、上次行仅展示、当前轮次失效和收尾确认。A 的 T03 仍待完成，T04 和 T05 待启动。
